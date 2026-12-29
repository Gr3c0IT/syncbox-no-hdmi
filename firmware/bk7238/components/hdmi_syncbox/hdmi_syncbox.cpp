#include "hdmi_syncbox.h"
#include "map_server.h"
#include "update_server.h"
#include "strip_dither.h"

#ifdef USE_BK72XX

#include <Arduino.h>
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstring>
#include <new>

#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "esphome/components/network/util.h"

extern "C" {
#include "rtos_pub.h"
#include "arm_arch.h"
#if defined(USE_LIBRETINY_VARIANT_BK7238) && CFG_GENERAL_DMA
#include "general_dma.h"
#include "general_dma_pub.h"
#include "semphr.h"
#endif
#if defined(USE_LIBRETINY_VARIANT_BK7238) && !CFG_SUPPORT_BLE
#include "bk_timer.h"
#include "bk_timer_pub.h"
#endif
#ifdef HDMI_SYNCBOX_VIDEO
#include "spi_pub.h"
// The SDK header guards these prototypes with CFG_USE_SPI_DMA_SLAVE.
int bk_spi_slave_dma_init(UINT32 rate, UINT32 mode);
int bk_spi_slave_dma_xfer(struct spi_message *msg);
#endif
}

namespace esphome::hdmi_syncbox {

#ifdef ESPHOME_LOG_TAG
ESPHOME_LOG_TAG(TAG, "hdmi_syncbox");
#else
static const char *const TAG = "hdmi_syncbox";
#endif

// UART2 uses one 6N1 symbol per strip bit. The board inverts P0.

static const uint8_t UART_BIT1 = 0x20;  // Inverted output high for six bit times.
static const uint8_t UART_BIT0 = 0x3E;  // Inverted output high for two bit times.
// SK6812 RGBW needs T1H between 0.45 and 0.75 us: four high and four low bit times (0.615/0.615 us).
static const uint8_t UART_BIT1_SK6812 = 0x38;
static const uint32_t UART_BAUD = 6500000;
static const uint8_t LUM_DARK = 30;
// BK7238 UART2 FIFO status register, bit 17 indicates an empty TX FIFO.
static const uint32_t UART2_FIFO_STATUS_REG = 0x00802208;
static const uint32_t UART_TX_FIFO_EMPTY_BIT = (1u << 17);
#if defined(USE_LIBRETINY_VARIANT_BK7238) && CFG_GENERAL_DMA
// The SDK uses GDMA 0 for memcpy and the SPI slave uses GDMA 1 and 3.
static constexpr uint32_t STRIP_DMA_CHANNEL = GDMA_CHANNEL_4;
static constexpr uint32_t UART2_FIFO_PORT_REG = 0x0080220C;
static StaticSemaphore_t strip_dma_done_storage;
static SemaphoreHandle_t strip_dma_done = nullptr;
static StaticSemaphore_t strip_wire_mutex_storage;
static SemaphoreHandle_t strip_wire_mutex = nullptr;
static TaskHandle_t strip_worker_task = nullptr;

static void strip_dma_finished(UINT32) {
  BaseType_t higher_priority_task_woken = pdFALSE;
  xSemaphoreGiveFromISR(strip_dma_done, &higher_priority_task_woken);
  if (higher_priority_task_woken != pdFALSE)
    ::vTaskSwitchContext();
}
#endif

// Read the RTOS clock without sharing Arduino micros()'s rollover state
// between the strip task and the ESPHome task.
static uint32_t strip_wire_micros() {
#if defined(USE_LIBRETINY_VARIANT_BK7238) && !CFG_SUPPORT_BLE
  const InterruptLock lock;
  const auto read_counter = []() -> uint32_t {
    REG_WRITE(TIMER0_2_READ_CTL, TIMER0_2_READ_OP_BIT);
    for (unsigned attempt = 0; attempt < 1000; ++attempt) {
      if ((REG_READ(TIMER0_2_READ_CTL) & TIMER0_2_READ_OP_BIT) == 0)
        return REG_READ(TIMER0_2_READ_VALUE);
    }
    return 0U;
  };
  uint32_t tick = xTaskGetTickCountFromISR();
  const bool pending = (REG_READ(TIMER0_2_CTL) & TIMERCTL0_INT_BIT) != 0;
  uint32_t ticks = read_counter();
  if (pending) {
    tick++;
  } else if ((REG_READ(TIMER0_2_CTL) & TIMERCTL0_INT_BIT) != 0) {
    tick++;
    ticks = read_counter();
  }
  return tick * (portTICK_PERIOD_MS * 1000U) + ticks / 26U;
#else
  return micros();
#endif
}

static void wait_strip_uart_fifo() {
  while ((REG_READ(UART2_FIFO_STATUS_REG) & UART_TX_FIFO_EMPTY_BIT) == 0) {
  }
}
#if defined(USE_LIBRETINY_VARIANT_BK7238) && !CFG_SUPPORT_BLE
// Timer 0 serves the RTOS clock and timer 2 is reserved for SDK calibration.
// Timer 1 is available on this build with BLE disabled.
static constexpr uint32_t STRIP_TIMER_CHANNEL = BKTIMER1;
static volatile uint32_t strip_timer_ticks = 0;

static void strip_timer_tick(UINT8) {
  strip_timer_ticks = strip_timer_ticks + 1U;
  BaseType_t higher_priority_task_woken = pdFALSE;
#if CFG_GENERAL_DMA
  if (strip_worker_task != nullptr)
    vTaskNotifyGiveFromISR(strip_worker_task, &higher_priority_task_woken);
#endif
  App.wake_loop_isrsafe(&higher_priority_task_woken);
  if (higher_priority_task_woken != pdFALSE)
    ::vTaskSwitchContext();
}
#endif
// A border row or column must be dark across its full width or height.
static const uint8_t LUM_BAR = 12;
static const uint8_t CROP_GROW_FRAMES = 3;  // Restore visible content quickly.
static const uint8_t CROP_SHRINK_FRAMES = 90;  // Require persistent bars before cropping.
static const float MIX_KNEE = 16.0f;  // Minimum center brightness for inner fill.
static const float MIX_TAU_US = 200000.0f;
static const int MIX_MIN_CELLS = 4;
static const uint8_t SPI_THREAD_PRIORITY = 1;

#ifdef HDMI_SYNCBOX_VIDEO
static constexpr uint16_t SBG2_HEADER = 16;
static constexpr uint16_t SBG2_PIXELS = 48 * 27 * 3;
static constexpr uint16_t SBG2_TRANSFER = SBG2_HEADER + SBG2_PIXELS + 512;

static void hdmi_syncbox_spi_task(void *arg) { static_cast<SyncBox *>(arg)->spi_task_(); }
#endif

void SyncBox::setup() {
  if (this->enable_pin_ != nullptr)
    this->enable_pin_->setup();
  // The strip enable pin is active low.
  this->set_enable(true);

  Serial2.begin(UART_BAUD, SERIAL_6N1);
  this->setup_strip_dma_();
  this->uart_ready_ = true;
  this->last_tx_end_us_ = strip_wire_micros();
  this->strip_stats_ms_ = millis();

  this->setup_zone_map_();
  const size_t channels = this->seq_.size() * 3;
  this->raw_rgb_.resize(channels);
  this->raw_packet_.resize(channels + 1);
  this->aux_levels_.resize(channels);
  this->hdmi_levels_.resize(channels);
  this->udp_levels_.resize(channels);
  this->scene_cut_.reserve(channels);
  this->seg_colors_.assign(this->seq_.size(), Color::BLACK);
  this->mix_v_.assign(this->seq_.size(), 0.0f);
  this->mix_d_.assign(this->seq_.size(), 0.0f);
  this->crop_ = Crop{0, 0, (uint8_t) (this->grid_w_ - 1), (uint8_t) (this->grid_h_ - 1)};
  this->pending_crop_ = this->crop_;

  this->rebuild_lut_();

#ifdef HDMI_SYNCBOX_VIDEO
  if (this->video_enabled_) {
    const uint16_t capacity = std::max(this->frame_size_, SBG2_TRANSFER);
    this->rx_buf_ = new (std::nothrow) uint8_t[capacity];
    this->frame_buf_ = new (std::nothrow) uint8_t[std::max(this->frame_size_, SBG2_PIXELS)];
    if (this->rx_buf_ == nullptr || this->frame_buf_ == nullptr) {
      delete[] this->rx_buf_;
      delete[] this->frame_buf_;
      this->rx_buf_ = this->frame_buf_ = nullptr;
      ESP_LOGE(TAG, "Insufficient memory for HDMI capture");
      this->status_set_warning();
      return;
    }

    if (this->console_port_ != 0) {
      this->con_up_.size = 4096;
      this->con_dn_.size = 4096;
      this->con_up_.b = new (std::nothrow) uint8_t[this->con_up_.size];
      this->con_dn_.b = new (std::nothrow) uint8_t[this->con_dn_.size];
      this->dn_buf_ = new (std::nothrow) uint8_t[DN_SEND]();
      if (this->con_up_.b == nullptr || this->con_dn_.b == nullptr || this->dn_buf_ == nullptr) {
        ESP_LOGE(TAG, "Insufficient memory for the ESP32 console; console disabled");
        delete[] this->con_up_.b;
        delete[] this->con_dn_.b;
        delete[] this->dn_buf_;
        this->con_up_.b = this->con_dn_.b = this->dn_buf_ = nullptr;
        this->console_port_ = 0;
        this->status_set_warning();
      }
    }

    UINT32 mode = 0;
    if (this->spi_mode_ & 0x01)
      mode |= SPI_CPHA;
    if (this->spi_mode_ & 0x02)
      mode |= SPI_CPOL;
    int r = bk_spi_slave_dma_init(1000000, mode);
    if (r != 0) {
      ESP_LOGE(TAG, "SPI slave DMA init failed (%d)", r);
      this->status_set_warning();
    } else {
      // Rearm SPI DMA before the next capture, even while Wi-Fi is busy.
      // Beken assigns higher priority to smaller numbers.
      OSStatus st = rtos_create_thread((beken_thread_t *) &this->spi_thread_, SPI_THREAD_PRIORITY, "hdmi_sync_spi",
                                       hdmi_syncbox_spi_task, 4096, this);
      this->spi_started_ = (st == kNoErr);
      if (!this->spi_started_) {
        ESP_LOGE(TAG, "Could not create the SPI thread (%d)", (int) st);
        this->status_set_warning();
      }
    }
  }
#endif
}

void SyncBox::dump_config() {
  ESP_LOGCONFIG(TAG,
                "HDMI Sync Box:\n"
                "  Zones: %u, map %08x (%s)\n"
                "  Strip colour order: %u%u%u, reset %u us\n"
                "  Video: %s, SPI mode %u, stock %u B, grid %ux%u, depth %u\n"
                "  Saturation %.2f, video brightness %.2f, letterbox %s",
                this->total_segments(), (unsigned) this->map_.revision(), this->map_is_default_ ? "default" : "saved",
                this->order_[0], this->order_[1], this->order_[2], (unsigned) this->reset_us_,
                YESNO(this->video_enabled_), this->spi_mode_, this->frame_size_, this->stock_w_, this->stock_h_,
                this->depth_, this->saturation_, this->video_brightness_, YESNO(this->letterbox_));
  ESP_LOGI(TAG, "Strip: %u zones, automatic render clock %u Hz, dithering available: %s, interpolation available: %s",
           this->total_segments(), this->render_rate_hz_, YESNO(this->dithering_available_),
           YESNO(this->interpolation_available_));
  ESP_LOGCONFIG(TAG, "  Smoothing %.0f ms", this->smoothing_ms_);
  ESP_LOGCONFIG(TAG, "  Strip transport: %s", this->strip_dma_ready_ ? "UART2 DMA" : "UART2 CPU");
  ESP_LOGCONFIG(TAG, "  Strip channels: %u", (unsigned) this->wire_channels());
  LOG_PIN("  Enable pin: ", this->enable_pin_);
  ESP_LOGCONFIG(TAG,
                "  Strip refresh every %u ms\n"
                "  Picture calibration: levels %u..%u, white balance R/G/B %.2f/%.2f/%.2f, gamma %.2f\n"
                "  Inner fill: %.0f %%",
                (unsigned) this->refresh_interval_ms_, this->level_black_, this->level_white_, this->wb_[0],
                this->wb_[1], this->wb_[2], this->video_gamma_, this->inner_mix_ * 100.0f);
  ESP_LOGCONFIG(TAG, "  Dim on dark centre: %.0f %%", this->inner_dim_ * 100.0f);
#ifdef HDMI_SYNCBOX_VIDEO
  ESP_LOGCONFIG(TAG, "  SPI thread: %s", this->spi_started_ ? "running" : "NOT running");
#endif
}

void SyncBox::set_enable(bool on) {
  if (this->enable_pin_ != nullptr)
    this->enable_pin_->digital_write(on);
  this->enabled_ = on;
}

void SyncBox::set_mode(SyncBoxMode mode) {
  if (mode == this->mode_)
    return;
  this->mode_ = mode;
  this->raw_activity_.reset();
  this->udp_cadence_ = {};
}

bool SyncBox::uses_animation() const {
  return this->mode_ == MODE_LIGHT && this->light_ != nullptr && this->light_->is_effect_active();
}

bool SyncBox::uses_manual_light() const {
  return this->mode_ == MODE_LIGHT ? !this->uses_animation() : this->source_ == AmbilightSource::MANUAL;
}

bool SyncBox::uses_output_dithering() const {
  return this->dithering_available_ && this->light_->get_dithering() &&
         (!this->uses_manual_light() || this->light_->is_transitioning());
}

const char *SyncBox::get_source() const {
  if (this->light_ == nullptr || !this->light_->is_on())
    return "Off";
  if (this->lamp_.is_idle())
    return "Standby (no source)";
  if (this->mode_ != MODE_VIDEO)
    return this->light_->is_effect_active() ? "Effect" : "Light";
  if (this->source_ == AmbilightSource::UDP)
    return "HyperHDR / UDP";
  if (this->source_ == AmbilightSource::HDMI)
    return "HDMI";
  return "Waiting for a picture";
}

void SyncBox::open_raw_socket_(uint32_t now) {
  if (this->raw_open_attempted_ && now - this->raw_retry_ms_ < 5000)
    return;
  this->raw_open_attempted_ = true;
  this->raw_retry_ms_ = now;
  struct sockaddr_storage address {};
  auto *addr = reinterpret_cast<struct sockaddr *>(&address);
  const auto len = socket::set_sockaddr(addr, sizeof(address), "0.0.0.0", this->raw_port_);
  auto sock = socket::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (!sock || len == 0 || sock->setblocking(false) < 0 || sock->bind(addr, len) < 0) {
    ESP_LOGW(TAG, "Cannot listen for raw RGB UDP on port %u; will retry", this->raw_port_);
    return;
  }
  this->raw_socket_ = std::move(sock);
}

bool SyncBox::poll_raw_(uint32_t now) {
  if (!this->raw_socket_)
    this->open_raw_socket_(now);
  const bool accept = this->mode_ == MODE_VIDEO && this->light_ != nullptr && this->light_->is_requested_on();
  if (accept) {
    const bool was_active = this->raw_activity_.active();
    this->raw_activity_.expire(now, this->raw_timeout_ms_);
    if (was_active && !this->raw_activity_.active())
      this->udp_cadence_ = {};
  } else {
    this->raw_activity_.reset();
  }
  uint32_t received = 0;

  // An extra byte detects oversize datagrams even when recv truncates them.
  // Limit each pass so UDP cannot monopolize the strip's main loop.
  for (unsigned attempt = 0; this->raw_socket_ && attempt < 12; ++attempt) {
    const auto size = this->raw_socket_->read(this->raw_packet_.data(), this->raw_packet_.size());
    if (size < 0)
      break;
    if (static_cast<size_t>(size) != this->raw_rgb_.size())
      continue;
    if (!this->arbiter_.prefers_hdmi()) {
      const auto end = this->raw_packet_.begin() + size;
      this->lamp_.source_frame(now, std::any_of(this->raw_packet_.begin(), end, [](uint8_t v) { return v > 3; }));
    }
    if (!accept)
      continue;

    std::copy_n(this->raw_packet_.begin(), this->raw_rgb_.size(), this->raw_rgb_.begin());
    this->raw_activity_.packet(now);
    ++received;
  }
  if (received != 0)
    this->udp_cadence_.observe_udp(strip_wire_micros(), received);
  return received != 0;
}

static const uint32_t SOURCE_LOST_FADE_US = 1000000;

bool SyncBox::update_source_() {
  const auto next = select_ambilight_source(this->mode_ == MODE_VIDEO, this->signal_ && this->hdmi_target_ready_,
                                             this->network_wins_);
  if (next == this->source_)
    return false;

  this->source_ = next;
  this->output_active_ = false;
  if (this->light_ != nullptr && this->light_->is_on()) {
    const bool lost = this->mode_ == MODE_VIDEO && next == AmbilightSource::MANUAL;
    const uint32_t duration = lost ? SOURCE_LOST_FADE_US : this->source_transition_us_;
    this->light_->begin_source_transition(this->uses_animation() ? 0 : duration);
  }
  return true;
}

void SyncBox::start_strip_timer_(uint32_t period_us) {
#if defined(USE_LIBRETINY_VARIANT_BK7238) && !CFG_SUPPORT_BLE
  const InterruptLock lock;
  // Preserve the prescaler shared with the RTOS timer and leave an occupied channel alone.
  constexpr uint32_t busy_or_prescaled =
      (1U << STRIP_TIMER_CHANNEL) | (TIMERCTLA_CLKDIV_MASK << TIMERCTLA_CLKDIV_POSI);
  if ((REG_READ(TIMER0_2_CTL) & busy_or_prescaled) != 0)
    return;
  timer_param_t config{};
  config.channel = STRIP_TIMER_CHANNEL;
  config.div = 1;
  config.period = period_us;
  config.t_Int_Handler = strip_timer_tick;
  this->strip_timer_running_ = bk_timer_ctrl(CMD_TIMER_INIT_PARAM_US, &config) == BK_TIMER_SUCCESS;
  if (this->strip_timer_running_) {
#if CFG_GENERAL_DMA
    this->strip_worker_enabled_ = strip_worker_task != nullptr && this->strip_dma_ready_;
#endif
    uint32_t channel = STRIP_TIMER_CHANNEL;
    bk_timer_ctrl(CMD_TIMER_UNIT_ENABLE, &channel);
  }
#else
  (void) period_us;
#endif
}

void SyncBox::stop_strip_timer_() {
  this->cancel_strip_queue_();
#if defined(USE_LIBRETINY_VARIANT_BK7238) && !CFG_SUPPORT_BLE
  if (this->strip_timer_running_) {
    uint32_t channel = STRIP_TIMER_CHANNEL;
    bk_timer_ctrl(CMD_TIMER_UNIT_DISABLE, &channel);
    this->strip_timer_running_ = false;
  }
#endif
}

bool SyncBox::update_strip_clock_() {
  if (this->light_ != nullptr)
    this->light_->update_transition_default();
  const bool smooth = this->source_ != AmbilightSource::MANUAL &&
                      this->smoothing_ms_ > 0.0f;
  const bool active = this->light_ != nullptr && this->light_->is_on() &&
                      (this->uses_output_dithering() || smooth || this->interpolation_period() != 0);
  const uint32_t period = active ? (1000000U + this->render_rate_hz_ / 2) / this->render_rate_hz_ : 0;
  if (period == this->strip_output_period_us_ && (!this->strip_worker_enabled_ || this->strip_dma_ready_))
    return false;

  this->stop_strip_timer_();
  this->strip_output_period_us_ = period;
  if (period != 0) {
    this->next_output_us_ = micros();
    this->start_strip_timer_(period);
  }
  return true;
}

bool SyncBox::strip_output_due_(uint32_t now, bool first) {
  if (this->strip_output_period_us_ == 0)
    return true;
#if defined(USE_LIBRETINY_VARIANT_BK7238) && !CFG_SUPPORT_BLE
  if (this->strip_timer_running_) {
    const uint32_t tick = strip_timer_ticks;
    const bool due = first || tick != this->strip_timer_tick_seen_;
    // A delayed loop uses the newest tick once, without replaying missed writes.
    this->strip_timer_tick_seen_ = tick;
    return due;
  }
#endif
  if (static_cast<int32_t>(now - this->next_output_us_) < 0)
    return false;
  const uint32_t period_us = this->strip_output_period_us_;
  this->next_output_us_ += ((now - this->next_output_us_) / period_us + 1) * period_us;
  return true;
}

void SyncBox::render_output_(bool clock_changed) {
  if (this->light_ == nullptr || !this->light_->is_on()) {
    this->output_active_ = false;
    return;
  }

  const uint32_t now = micros();
  const bool first = !this->output_active_;
  const bool force = first || clock_changed;
  if (!this->strip_output_due_(now, force))
    return;
  this->output_active_ = true;

  if (this->uses_animation()) {
    this->light_->render_animation();
    return;
  }

  // Ambilight without a source keeps the strip dark until colors arrive again.
  const auto color = this->mode_ == MODE_VIDEO ? std::array<float, 3>{} : this->light_->normal_color();
  for (size_t i = 0; i < this->aux_levels_.size(); i += 3)
    std::copy(color.begin(), color.end(), this->aux_levels_.begin() + i);
  this->light_->push_video_f(this->aux_levels_.data(), this->seq_.size(), force);
}

uint32_t SyncBox::input_frame_period_() const {
  if (this->source_ == AmbilightSource::HDMI)
    return this->hdmi_cadence_.period();
  return this->source_ == AmbilightSource::UDP ? this->udp_cadence_.period() : 0U;
}

void SyncBox::set_dithering(bool enabled) {
  enabled = enabled && this->dithering_available_;
  if (this->light_ == nullptr || this->light_->get_dithering() == enabled)
    return;
  this->light_->set_dithering(enabled);
  // Smoothing can keep the worker running even when dithering changes.
  if (this->light_->is_on())
    this->light_->refresh();
}

void SyncBox::set_interpolation(bool enabled) {
  enabled = enabled && this->interpolation_available_;
  if (this->interpolation_ == enabled)
    return;
  this->interpolation_ = enabled;
  if (this->light_ != nullptr && this->source_ != AmbilightSource::MANUAL)
    this->light_->refresh();
}

uint32_t SyncBox::interpolation_period() const {
  const uint32_t period = this->interpolation_ ? this->input_frame_period_() : 0U;
  constexpr uint32_t FAST_CUT_PERIOD_US = 8000U;
  if (this->scene_cut_frame_ && period > FAST_CUT_PERIOD_US)
    return period - static_cast<uint32_t>((period - FAST_CUT_PERIOD_US) * this->cut_boost_ + 0.5f);
  return period;
}

uint32_t SyncBox::output_smoothing_us() const {
  if (this->source_ == AmbilightSource::MANUAL || this->first_video_frame_)
    return 0;
  float smoothing_us = this->smoothing_ms_ * 1000.0f;
  if (this->scene_cut_frame_)
    smoothing_us *= 1.0f - this->cut_boost_;
  return static_cast<uint32_t>(smoothing_us + 0.5f);
}

void SyncBox::apply_color_tuning_(float &r, float &g, float &b) const {
  if (this->cmix_on_)
    this->apply_cmix_(r, g, b);
  const float gray = (r + g + b) / 3.0f;
  r = clamp(gray + (r - gray) * this->saturation_, 0.0f, 255.0f);
  g = clamp(gray + (g - gray) * this->saturation_, 0.0f, 255.0f);
  b = clamp(gray + (b - gray) * this->saturation_, 0.0f, 255.0f);
}

void SyncBox::prepare_udp_frame_() {
  if (this->lut_dirty_)
    this->rebuild_lut_();
  // UDP zones already follow the strip. Resolve channel positions once per frame
  // so calibration still addresses logical R, G and B.
  uint8_t pos[3]{};
  for (uint8_t i = 0; i < 3; ++i)
    pos[this->udp_order_[i]] = i;
  for (size_t i = 0; i < this->raw_rgb_.size(); i += 3) {
    float r = this->lutf_[0][this->raw_rgb_[i + pos[0]]];
    float g = this->lutf_[1][this->raw_rgb_[i + pos[1]]];
    float b = this->lutf_[2][this->raw_rgb_[i + pos[2]]];
    this->apply_color_tuning_(r, g, b);
    this->udp_levels_[i] = r;
    this->udp_levels_[i + 1] = g;
    this->udp_levels_[i + 2] = b;
  }
}

void SyncBox::publish_video_target_(bool source_changed) {
  if (this->light_ == nullptr || !this->light_->is_on())
    return;
  const bool hdmi = this->source_ == AmbilightSource::HDMI;
  const auto &levels = hdmi ? this->hdmi_levels_ : this->udp_levels_;
  this->first_video_frame_ = source_changed;
  this->scene_cut_frame_ = this->scene_cut_.observe(levels, source_changed, this->cut_detection_);
  for (size_t i = 0; i < levels.size(); ++i)
    this->aux_levels_[i] = levels[i] * this->video_brightness_;
  this->light_->push_video_f(this->aux_levels_.data(), this->seq_.size(), source_changed);
  if (this->scene_cut_frame_)
    ESP_LOGI(TAG, "Ambilight cut detected (%s)", hdmi ? "HDMI" : "UDP RAW");
}

// Stored in flash. A map saved for another zone count is ignored.
struct StoredZoneMap {
  uint16_t zones;
  uint16_t count;  // 0 = use the default map
  ZoneAnchor anchors[ZoneMap::MAX_ANCHORS];
};
static constexpr uint32_t ZONE_MAP_PREF = 0x5A4D4150;
static constexpr uint32_t TEST_TIMEOUT_MS = 15000;

void SyncBox::setup_zone_map_() {
  this->map_pref_ = global_preferences->make_preference<StoredZoneMap>(ZONE_MAP_PREF, true);
  StoredZoneMap stored{};
  ZoneMap map;
  bool is_default = true;
  if (this->map_pref_.load(&stored) && stored.zones == this->total_segments() && stored.count >= 2 &&
      stored.count <= ZoneMap::MAX_ANCHORS) {
    map.zones = stored.zones;
    map.count = stored.count;
    std::copy_n(stored.anchors, stored.count, map.anchors);
    is_default = !map.valid();
  }
  if (is_default && !ZoneMap::parse(this->default_map_, this->total_segments(), map)) {
    ESP_LOGE(TAG, "Invalid default zone map");
    return;
  }
  this->apply_zone_map_(map, is_default);
  web_server_base::global_web_server_base->add_handler(new MapServer(this));  // NOLINT(cppcoreguidelines-owning-memory)
#ifdef HDMI_SYNCBOX_WEB_UPDATE
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
  web_server_base::global_web_server_base->add_handler(new UpdateServer(this));
#endif
}

void SyncBox::apply_zone_map_(const ZoneMap &map, bool is_default) {
  {
    const InterruptLock lock;
    this->map_ = map;
    this->map_is_default_ = is_default;
  }
  this->seq_.resize(map.zones);
  for (unsigned i = 0; i < map.zones; i++)
    this->seq_[i] = map.cell(i);
}

ZoneMap SyncBox::get_zone_map(bool &is_default) const {
  const InterruptLock lock;
  is_default = this->map_is_default_;
  return this->map_;
}

void SyncBox::save_zone_map(const ZoneMap &map) {
  StoredZoneMap stored{};
  stored.zones = map.zones;
  stored.count = map.count;
  std::copy_n(map.anchors, map.count, stored.anchors);
  this->apply_zone_map_(map, false);
  const bool saved = this->map_pref_.save(&stored) && global_preferences->sync();
  ESP_LOGI(TAG, "Zone map %08x: %s", (unsigned) map.revision(), saved ? "saved" : "NOT saved");
}

void SyncBox::reset_zone_map() {
  ZoneMap map;
  if (!ZoneMap::parse(this->default_map_, this->total_segments(), map))
    return;
  StoredZoneMap stored{};
  this->map_pref_.save(&stored);
  global_preferences->sync();
  this->apply_zone_map_(map, true);
  ESP_LOGI(TAG, "Default zone map restored");
}

void SyncBox::set_test_colors(const std::vector<uint8_t> &colors) {
  if (colors.size() != this->total_segments() * 3U) {
    this->stop_test_();
    return;
  }
  if (!this->test_active_) {
    this->stop_strip_timer_();
    this->strip_output_period_us_ = 0;
  }
  this->test_colors_ = colors;
  this->test_started_ms_ = millis();
  this->test_active_ = this->test_dirty_ = true;
}

void SyncBox::run_test_(uint32_t now) {
  if (now - this->test_started_ms_ >= TEST_TIMEOUT_MS) {
    this->stop_test_();
    return;
  }
  // Repeat the frame so that a disturbed one does not stay on the strip.
  if (!this->test_dirty_ && now - this->last_tx_ms_ < 100U)
    return;
  this->test_dirty_ = false;
  this->test_writing_ = true;
  this->transmit(this->test_colors_.data(), this->total_segments(), true);
  this->test_writing_ = false;
}

void SyncBox::stop_test_() {
  if (!this->test_active_)
    return;
  this->test_active_ = false;
  this->output_active_ = false;
  if (this->light_ != nullptr && this->light_->is_on()) {
    // The next loop restarts the strip clock and draws the current source.
    this->light_->refresh();
  } else {
    std::fill(this->test_colors_.begin(), this->test_colors_.end(), 0);
    this->transmit(this->test_colors_.data(), this->total_segments(), false);
  }
}

void SyncBox::setup_strip_dma_() {
#if defined(USE_LIBRETINY_VARIANT_BK7238) && CFG_GENERAL_DMA
  if ((REG_READ(GENER_DMA4_REG20_CONF) & GDMA_X_DMA_EN) != 0) {
    ESP_LOGW(TAG, "Strip DMA channel is busy; using CPU transmission");
    return;
  }
  strip_dma_done = xSemaphoreCreateBinaryStatic(&strip_dma_done_storage);
  GDMACFG_TPYES_ST config{};
  config.channel = STRIP_DMA_CHANNEL;
  // The encoded frame is word-aligned, with four UART symbols per source word.
  config.srcdat_width = 32;
  config.dstdat_width = 8;
  config.srcptr_incr = 1;
  config.dst_start_addr = reinterpret_cast<void *>(UART2_FIFO_PORT_REG);
  config.src_module = GDMA_X_SRC_DTCM_RD_REQ;
  config.dst_module = GDMA_X_DST_UART2_TX_REQ;
  config.fin_handler = strip_dma_finished;
  gdma_ctrl(CMD_GDMA_CFG_TYPE4, &config);

  GDMA_CFG_ST channel{};
  channel.channel = STRIP_DMA_CHANNEL;
  gdma_ctrl(CMD_GDMA_CFG_WORK_MODE, &channel);
  gdma_ctrl(CMD_GDMA_CFG_SRCADDR_LOOP, &channel);
  this->strip_dma_ready_ = true;
#if !CFG_SUPPORT_BLE
  const size_t strip_channels = this->total_segments() * 3U;
  this->tx_buf_.reserve(this->total_segments() * this->wire_channels() * 8U);
  this->strip_pending_levels_.reserve(strip_channels);
  this->strip_sent_colors_.reserve(strip_channels);
  this->strip_report_colors_.reserve(strip_channels);
  strip_wire_mutex = xSemaphoreCreateMutexStatic(&strip_wire_mutex_storage);
  const UBaseType_t priority = std::min<UBaseType_t>(uxTaskPriorityGet(nullptr) + 1U, configMAX_PRIORITIES - 1);
  if (xTaskCreate([](void *box) { static_cast<SyncBox *>(box)->strip_worker_loop_(); }, "hdmi_sync_tx", 768, this,
                  priority, &strip_worker_task) != pdPASS)
    ESP_LOGW(TAG, "Could not start strip output task; using main-loop transmission");
#endif
#endif
}

bool SyncBox::write_strip_dma_(const uint8_t *frame, size_t bytes) {
#if defined(USE_LIBRETINY_VARIANT_BK7238) && CFG_GENERAL_DMA
  if (!this->strip_dma_ready_)
    return false;

  GDMA_CFG_ST channel{};
  channel.channel = STRIP_DMA_CHANNEL;
  xSemaphoreTake(strip_dma_done, 0);
  gdma_ctrl(CMD_GDMA_CLR_FIN_INT_STATUS, &channel);
  channel.param = reinterpret_cast<uintptr_t>(frame);
  gdma_ctrl(CMD_GDMA_SET_SRC_START_ADDR, &channel);
  channel.param = bytes;
  gdma_ctrl(CMD_GDMA_SET_TRANS_LENGTH, &channel);
  channel.param = 1;
  gdma_ctrl(CMD_GDMA_SET_DMA_ENABLE, &channel);

  // Keep the frame buffer and power state valid until DMA has fed the UART.
  // The main task sleeps here; interrupts and the other tasks can keep running.
  const uint32_t wire_ms = (bytes * 8000U + UART_BAUD - 1) / UART_BAUD;
  if (xSemaphoreTake(strip_dma_done, pdMS_TO_TICKS(wire_ms + 6U)) == pdTRUE)
    return true;

  const bool transferred = (REG_READ(GENER_DMA4_REG20_CONF) & GDMA_X_DMA_EN) == 0;
  channel.param = 0;
  gdma_ctrl(CMD_GDMA_SET_DMA_ENABLE, &channel);
  gdma_ctrl(CMD_GDMA_CFG_FIN_INT_ENABLE, &channel);
  gdma_ctrl(CMD_GDMA_CLR_FIN_INT_STATUS, &channel);
  this->strip_dma_ready_ = false;
  ESP_LOGW(TAG, "Strip DMA completion timed out; using CPU transmission");
  if (transferred)
    return true;

  // A partial frame must end with a complete latch gap before the CPU retries it.
  wait_strip_uart_fifo();
  delayMicroseconds(this->reset_us_ + 3);
#else
  (void) frame;
  (void) bytes;
#endif
  return false;
}

void SyncBox::cancel_strip_queue_() {
  const InterruptLock lock;
  if (!this->strip_worker_enabled_)
    return;
  this->strip_worker_enabled_ = false;
  this->strip_frame_pending_ = false;
  this->strip_frame_force_ = false;
  this->strip_worker_generation_++;
}

void SyncBox::queue_strip_levels(std::vector<uint16_t> &levels, uint32_t interpolation_us, uint32_t smoothing_us,
                                  bool dither, bool force) {
  if (this->test_active_)
    return;
  if (!this->enabled_) {
    this->set_enable(true);
    delayMicroseconds(2000);
  }
  const InterruptLock lock;
  this->strip_pending_levels_.swap(levels);
  this->strip_frame_duration_ = interpolation_us;
  this->strip_frame_smoothing_us_ = smoothing_us;
  this->strip_frame_dither_ = dither;
  this->strip_frame_pending_ = true;
  this->strip_frame_force_ |= force;
}

bool SyncBox::copy_worker_output(std::vector<float> &levels) const {
  const InterruptLock lock;
  if (!this->last_output_from_worker_)
    return false;
  const auto &colors = this->strip_colors_pending_ ? this->strip_sent_colors_ : this->strip_report_colors_;
  if (colors.size() != levels.size())
    return false;
  std::copy(colors.begin(), colors.end(), levels.begin());
  return true;
}

void SyncBox::strip_worker_loop_() {
#if defined(USE_LIBRETINY_VARIANT_BK7238) && CFG_GENERAL_DMA
  std::vector<uint16_t> levels;
  StripTransition transition;
  std::vector<int8_t> errors;
  std::vector<uint8_t> colors, frame, report;
  const size_t channels = this->total_segments() * 3U;
  levels.reserve(channels);
  transition.reserve(channels);
  errors.reserve(channels);
  colors.reserve(channels);
  frame.reserve(this->total_segments() * this->wire_channels() * 8U);
  report.reserve(channels);
  uint32_t generation = 0;
  bool dither = false;

  while (true) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    bool force = false, retarget = false;
    uint32_t interpolation_us = 0, smoothing_us = 0;
    {
      const InterruptLock lock;
      if (!this->strip_worker_enabled_)
        continue;
      if (generation != this->strip_worker_generation_) {
        generation = this->strip_worker_generation_;
        transition.reset();
        errors.clear();
      }
      if (this->strip_frame_pending_) {
        levels.swap(this->strip_pending_levels_);
        interpolation_us = this->strip_frame_duration_;
        smoothing_us = this->strip_frame_smoothing_us_;
        dither = this->strip_frame_dither_;
        retarget = true;
        this->strip_frame_pending_ = false;
        force = this->strip_frame_force_;
        this->strip_frame_force_ = false;
      }
    }
    const uint32_t now = strip_wire_micros();
    if (retarget)
      transition.retarget(levels, now, interpolation_us, smoothing_us);
    else
      transition.advance(now);
    if (transition.size() == 0)
      continue;
    if (errors.size() != transition.size()) {
      errors.assign(transition.size(), 0);
      colors.assign(transition.size(), 0);
      force = true;
    }
    bool changed = false;
    for (size_t i = 0; i < transition.size(); ++i) {
      const uint8_t level = strip_output_level(transition.level(i), dither, errors[i]);
      changed |= colors[i] != level;
      colors[i] = level;
    }
    if (!force && !changed)
      continue;

    this->encode_strip_frame_(colors.data(), colors.size(), frame);
    xSemaphoreTake(strip_wire_mutex, portMAX_DELAY);
    bool current;
    {
      const InterruptLock lock;
      current = this->strip_worker_enabled_ && generation == this->strip_worker_generation_;
    }
    if (current) {
      this->write_strip_frame_(frame.data(), frame.size());
      report = colors;
      const InterruptLock lock;
      if (generation == this->strip_worker_generation_) {
        this->strip_sent_colors_.swap(report);
        this->strip_colors_pending_ = true;
        this->last_output_from_worker_ = true;
      }
    }
    xSemaphoreGive(strip_wire_mutex);
  }
#endif
}

void SyncBox::consume_strip_output_() {
  {
    const InterruptLock lock;
    if (!this->strip_colors_pending_)
      return;
    this->strip_sent_colors_.swap(this->strip_report_colors_);
    this->strip_colors_pending_ = false;
  }
  this->update_average_(this->strip_report_colors_.data(), this->strip_report_colors_.size() / 3U, true);
}

void SyncBox::encode_strip_frame_(const uint8_t *rgb, size_t channels, std::vector<uint8_t> &frame) const {
  frame.resize(channels / 3U * this->wire_channels() * 8U);
  const uint8_t one = this->rgbw_ ? UART_BIT1_SK6812 : UART_BIT1;
  size_t offset = 0;
  const auto put = [&frame, &offset, one](uint8_t color) {
    for (int bit = 7; bit >= 0; --bit)
      frame[offset++] = (color & (1U << bit)) ? one : UART_BIT0;
  };
  const uint32_t share = this->white_share_, gain = this->white_gain_;
  for (size_t i = 0; i < channels; i += 3) {
    uint8_t moved = 0;
    if (this->rgbw_)
      moved = (std::min({rgb[i], rgb[i + 1], rgb[i + 2]}) * share + 128U) >> 8;
    for (uint8_t channel : this->order_)
      put(rgb[i + channel] - moved);
    if (this->rgbw_)
      put(std::min<uint32_t>((moved * gain + 128U) >> 8, 255U));
  }
}

void SyncBox::write_strip_frame_(const uint8_t *frame, size_t bytes) {
  const int32_t since = static_cast<int32_t>(strip_wire_micros() - this->last_tx_end_us_);
  if (since < static_cast<int32_t>(this->reset_us_))
    delayMicroseconds(this->reset_us_ - std::max<int32_t>(since, 0) + 1U);

  if (this->write_strip_dma_(frame, bytes)) {
    wait_strip_uart_fifo();
  } else {
    const InterruptLock lock;
    Serial2.write(frame, bytes);
    wait_strip_uart_fifo();
  }
  delayMicroseconds(3);
  this->last_tx_end_us_ = strip_wire_micros();
  this->last_tx_ms_ = millis();
  this->frames_out_ = this->frames_out_ + 1U;
}

void SyncBox::transmit(const uint8_t *rgb, size_t num_leds, bool light_on) {
  if (!this->uart_ready_ || num_leds == 0 || (this->test_active_ && !this->test_writing_))
    return;

  this->cancel_strip_queue_();
  {
    const InterruptLock lock;
    this->strip_colors_pending_ = false;
    this->last_output_from_worker_ = false;
  }
  if (!light_on)
    this->output_active_ = false;

  if (light_on && !this->enabled_) {
    this->set_enable(true);
    delayMicroseconds(2000);
  }

  this->encode_strip_frame_(rgb, num_leds * 3U, this->tx_buf_);
#if defined(USE_LIBRETINY_VARIANT_BK7238) && CFG_GENERAL_DMA
  if (strip_worker_task != nullptr)
    xSemaphoreTake(strip_wire_mutex, portMAX_DELAY);
#endif
  this->write_strip_frame_(this->tx_buf_.data(), this->tx_buf_.size());
#if defined(USE_LIBRETINY_VARIANT_BK7238) && CFG_GENERAL_DMA
  if (strip_worker_task != nullptr)
    xSemaphoreGive(strip_wire_mutex);
#endif
  this->update_average_(rgb, num_leds, light_on);

  if (!light_on && this->enabled_)
    this->set_enable(false);
}

void SyncBox::loop() {
  // The strip keeps its last colors while the flash is being written.
  if (this->update_paused_)
    return;
  const uint32_t now = millis();
  const bool received_udp_frame = this->poll_raw_(now);
  bool received_hdmi_frame = false;
#ifdef HDMI_SYNCBOX_VIDEO
  this->link_loop_();
  if (!this->raw_activity_.active())
    this->arbiter_.network_lost();
  else if (received_udp_frame)
    this->arbiter_.network_frame(now, this->raw_rgb_.data(), this->raw_rgb_.size() / 3);
  const bool udp_active = this->raw_activity_.active() && !(this->signal_ && this->arbiter_.prefers_hdmi());
  if (this->network_wins_ != udp_active) {
    this->network_wins_ = udp_active;
    this->hdmi_sample_ms_ = now;
    this->hdmi_target_ready_ = false;
    this->hdmi_cadence_ = {};
  }
  // While the network plays, look at a few HDMI frames per second to compare the two pictures.
  this->skip_hdmi_ = udp_active && now - this->hdmi_sample_ms_ < SourceArbiter::SAMPLE_MS;
  const uint32_t captures = this->frames_total_;
  const bool spi_activity = captures != this->last_hdmi_count_;
  this->last_hdmi_count_ = captures;
  const bool consumed_hdmi_frame = this->frame_ready_;
  if (consumed_hdmi_frame && !udp_active) {
    received_hdmi_frame = this->process_frame_();
    this->hdmi_target_ready_ = received_hdmi_frame;
    if (received_hdmi_frame) {
      const auto &levels = this->hdmi_levels_;
      this->lamp_.source_frame(now, std::any_of(levels.begin(), levels.end(), [](float v) { return v > 8.0f; }));
    }
  } else if (consumed_hdmi_frame && !this->skip_hdmi_) {
    this->hdmi_sample_ms_ = now;
    this->skip_hdmi_ = true;
    if (this->source_ == AmbilightSource::UDP && this->process_frame_())
      this->arbiter_.compare(now, this->udp_levels_.data(), this->hdmi_levels_.data(), this->seq_.size());
    this->hdmi_cadence_ = {};
  }
  const bool sig = this->hdmi_activity_.update(now, spi_activity, true, this->signal_timeout_ms_);
  const bool signal_changed = sig != this->signal_;
  if (signal_changed) {
    this->signal_ = sig;
    if (!sig) {
      this->hdmi_cadence_ = {};
      this->arbiter_.hdmi_lost();
    }
    ESP_LOGD(TAG, "Signal from the video chip: %s", sig ? "present" : "none");
  }
#ifdef USE_BINARY_SENSOR
  if (this->signal_sensor_ != nullptr && (signal_changed || !this->signal_sensor_->has_state()))
    this->signal_sensor_->publish_state(sig);
#endif
  if (received_hdmi_frame)
    this->log_stats_();
  if (consumed_hdmi_frame)
    this->frame_ready_ = false;
#else
  this->network_wins_ = this->raw_activity_.active();
#endif
  if (this->test_active_) {
    this->run_test_(now);
    if (this->test_active_)
      return;
  }
  this->lamp_.loop(now);
  const bool source_changed = this->update_source_();
  const bool clock_changed = this->update_strip_clock_();
  if (this->source_ == AmbilightSource::MANUAL) {
    this->render_output_(clock_changed);
  } else if (this->light_ != nullptr) {
    this->output_active_ = false;
    const bool udp = this->source_ == AmbilightSource::UDP;
    if (source_changed || (udp ? received_udp_frame : received_hdmi_frame)) {
      if (udp)
        this->prepare_udp_frame_();
      this->publish_video_target_(source_changed);
    } else if (clock_changed) {
      this->light_->refresh();
    } else if (!this->uses_strip_worker() && this->strip_output_period_us_ != 0 &&
               this->strip_output_due_(micros(), false)) {
      this->light_->refresh_video_output();
    } else {
      this->light_->refresh_transition();
    }
  }
#ifdef USE_SENSOR
  if (this->input_fps_sensor_ != nullptr) {
    const uint32_t period = this->input_frame_period_();
    const bool first_estimate = period != 0 && this->input_fps_sensor_->state == 0.0f;
    if (source_changed || !this->input_fps_sensor_->has_state() || first_estimate ||
        now - this->last_input_fps_ms_ >= 10000U) {
      this->last_input_fps_ms_ = now;
      const float fps = period == 0 ? 0.0f : std::round(10000000.0f / period) * 0.1f;
      if (!this->input_fps_sensor_->has_state() || fps != this->input_fps_sensor_->state)
        this->input_fps_sensor_->publish_state(fps);
    }
  }
#endif
  this->consume_strip_output_();

  // Periodically resend static colors in case the strip lost power.
  if (this->refresh_interval_ms_ != 0 && this->light_ != nullptr && this->light_->is_on() &&
      (int32_t) (now - this->last_tx_ms_) >= (int32_t) this->refresh_interval_ms_)
    this->light_->refresh();

  const uint32_t strip_now = millis();
  const uint32_t strip_elapsed = strip_now - this->strip_stats_ms_;
  if (strip_elapsed >= 15000U) {
    const uint32_t completed = this->frames_out_;
    this->led_fps_ = (completed - this->stats_frames_out_) * 1000.0f / strip_elapsed;
    this->stats_frames_out_ = completed;
    this->strip_stats_ms_ = strip_now;
  }

  if (now - this->last_stats_ms_ >= 60000) {
    const float dt = (now - this->last_stats_ms_) / 1000.0f;
    const uint32_t fin = this->frames_total_;
    this->video_fps_ = (fin - this->stats_frames_in_) / dt;
    this->stats_frames_in_ = fin;
    this->last_stats_ms_ = now;
  }
#ifdef USE_TEXT_SENSOR
  if (this->avg_sensor_ != nullptr && this->avg_dirty_ && (uint32_t) (now - this->avg_published_ms_) >= 2000) {
    const Color c = this->avg_color_;
    const int dr = abs((int) c.r - this->avg_published_.r), dg = abs((int) c.g - this->avg_published_.g),
              db = abs((int) c.b - this->avg_published_.b);
    if (dr + dg + db >= 6 || !this->avg_sensor_->has_state()) {
      char buf[8];
      snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.r, c.g, c.b);
      this->avg_sensor_->publish_state(buf);
      this->avg_published_ = c;
      this->avg_published_ms_ = now;
    }
    this->avg_dirty_ = false;
  }
#endif
}

// Rebuild both lookup tables only when calibration changes.
void SyncBox::rebuild_lut_() {
  const float span = (float) (this->level_white_ - this->level_black_);
  for (int c = 0; c < 3; c++) {
    for (int i = 0; i < 256; i++) {
      float v = ((float) i - this->level_black_) / (span > 0 ? span : 1.0f);
      v = clamp(v, 0.0f, 1.0f) * this->wb_[c];
      v = clamp(v, 0.0f, 1.0f);
      const float gm = this->video_gamma_ * this->gamma_ch_[c];
      if (gm != 1.0f)
        v = powf(v, gm);
      this->lut_[c][i] = (uint8_t) (v * 255.0f + 0.5f);
      this->lutf_[c][i] = v * 255.0f;
    }
  }
  this->lut_dirty_ = false;
}

void SyncBox::update_average_(const uint8_t *rgb, size_t num_leds, bool light_on) {
  Color c = Color::BLACK;
  if (light_on && num_leds > 0) {
    uint32_t r = 0, g = 0, b = 0;
    for (size_t i = 0; i < num_leds; i++) {
      r += rgb[i * 3];
      g += rgb[i * 3 + 1];
      b += rgb[i * 3 + 2];
    }
    c = Color((uint8_t) (r / num_leds), (uint8_t) (g / num_leds), (uint8_t) (b / num_leds));
  }
  if (c.r != this->avg_color_.r || c.g != this->avg_color_.g || c.b != this->avg_color_.b) {
    this->avg_color_ = c;
    this->avg_dirty_ = true;
  }
}

#ifdef HDMI_SYNCBOX_VIDEO
// ESP32 console tunnel and status block, ported from matiserv/action-hdmi-sync-box (MIT), component v17.4.
// CRC16 CCITT (0x1021, start 0xFFFF), po pol bajtu z tablicy 16 pozycji.
static uint16_t crc16_(const uint8_t *d, size_t n) {
  static const uint16_t T[16] = {0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50A5, 0x60C6, 0x70E7,
                                 0x8108, 0x9129, 0xA14A, 0xB16B, 0xC18C, 0xD1AD, 0xE1CE, 0xF1EF};
  uint16_t c = 0xFFFF;
  while (n--) {
    const uint8_t v = *d++;
    c = (uint16_t) ((c << 4) ^ T[((c >> 12) ^ (v >> 4)) & 0x0F]);
    c = (uint16_t) ((c << 4) ^ T[((c >> 12) ^ v) & 0x0F]);
  }
  return c;
}

// Blok pomocniczy z ESP32 (za polem obrazu). Wolane z watku SPI.
bool SyncBox::parse_aux_(const uint8_t *a) {
  if (a[0] != 'S' || a[1] != 'B' || a[2] != 'X' || a[3] != '1')
    return false;
  if (crc16_(a, AUX_LEN - 2) != (uint16_t) ((a[AUX_LEN - 2] << 8) | a[AUX_LEN - 1])) {
    this->aux_bad_ = this->aux_bad_ + 1;
    return false;
  }
  this->aux_gen_ = this->aux_gen_ + 1;
  memcpy(this->aux_raw_, a, sizeof(this->aux_raw_));
  this->aux_seen_ms_ = millis();
  this->aux_gen_ = this->aux_gen_ + 1;
  this->aux_frames_ = this->aux_frames_ + 1;
  if (!this->tun_active_)
    return true;
  if (this->tun_resetting_) {
    if (a[4] & 0x10)  // ESP32 wyzerowal swoja strone tunelu
      this->tun_resetting_ = false;
    return true;
  }
  if (a[4] & 0x20) {  // ESP32 dopiero wystartowal: numeracja porcji od zera po obu stronach
    this->con_reset_ms_ = millis();
    this->tun_resetting_ = true;
    return true;
  }
  if (this->dn_len_ != 0 && a[22] == this->dn_seq_)
    this->dn_len_ = 0;  // nasza porcja doszla
  const uint16_t ul = (uint16_t) (a[24] | (a[25] << 8));
  if (ul != 0 && ul <= AUX_LEN - 28 && a[21] != this->up_last_ && this->con_up_.space() >= ul) {
    this->con_up_.write(a + 26, ul);
    this->up_last_ = a[21];
  }
  return true;
}

// Blok zwrotny dla ESP32 (linia MISO). Zwraca dlugosc do wyslania; 0 = nic (nie ma klienta konsoli), wtedy SPI pracuje
// tylko na odbior, dokladnie jak przed v17. Wolane z watku SPI przed uzbrojeniem transferu.
uint16_t SyncBox::build_dn_() {
  if (!this->tun_active_ || this->dn_buf_ == nullptr)
    return 0;
  uint8_t *p = this->dn_buf_ + 8;  // 8 bajtow zerowych z przodu: pierwsze bajty nadajnika slave bywaja zgubione
  uint16_t len = 0;
  uint8_t flags = 0x01;
  if (this->tun_resetting_) {
    flags |= 0x02;
    if (!this->reset_applied_) {
      this->con_dn_.drop_all();
      this->dn_len_ = 0;
      this->dn_seq_ = 0;
      this->up_last_ = 0;
      this->reset_applied_ = true;
    }
  } else {
    this->reset_applied_ = false;
    if (this->dn_len_ == 0) {
      const uint32_t n = this->con_dn_.read(this->dn_pay_, DN_MAX);
      if (n != 0) {
        this->dn_len_ = (uint16_t) n;
        this->dn_seq_ = this->dn_seq_ == 255 ? 1 : (uint8_t) (this->dn_seq_ + 1);
      }
    }
    len = this->dn_len_;
  }
  p[0] = 'S';
  p[1] = 'B';
  p[2] = 'D';
  p[3] = '1';
  p[4] = flags;
  p[5] = this->dn_seq_;
  p[6] = this->up_last_;
  p[7] = (uint8_t) len;
  p[8] = (uint8_t) (len >> 8);
  memcpy(p + 9, this->dn_pay_, len);
  const uint16_t crc = crc16_(p, 9 + (size_t) len);
  p[9 + len] = (uint8_t) (crc >> 8);
  p[10 + len] = (uint8_t) crc;
  return DN_SEND;
}

// Stan z ESP32 -> czujniki i log; obsluga klienta konsoli. Wolane z loop().
void SyncBox::link_loop_() {
  const uint32_t now = millis();
  uint8_t st[24];
  uint32_t g0, g1;
  int tries = 0;
  do {  // kopia spojna: watek SPI zwieksza aux_gen_ przed i po zapisie
    g0 = this->aux_gen_;
    memcpy(st, this->aux_raw_, sizeof(st));
    g1 = this->aux_gen_;
  } while ((g0 != g1 || (g0 & 1)) && ++tries < 4);
  const bool st_ok = tries < 4;  // false: cztery proby z rzedu trafily na zapis watku SPI - `st` moze byc sklejone
  const bool ever = this->aux_frames_ != 0;
  this->esp_fresh_ = ever && (uint32_t) (now - this->aux_seen_ms_) < 1500;
  if (this->esp_fresh_ && st_ok) {
    this->esp_flags_ = st[4];
    if (this->esp_ver_logged_ != st[20]) {
      this->esp_ver_logged_ = st[20];
      ESP_LOGI(TAG, "ESP32: firmware v%u.%u%s", st[20] / 10, st[20] % 10, (st[4] & 0x08) ? " (on trial)" : "");
    }
    const uint16_t drops = (uint16_t) (st[12] | (st[13] << 8));
    if (!this->esp_dropouts_known_ || drops != this->esp_dropouts_) {
      if (this->esp_dropouts_known_ && drops > this->esp_dropouts_)
        ESP_LOGW(TAG, "HDMI: input signal dropout (since ESP32 start: %u)", drops);
      this->esp_dropouts_ = drops;
      this->esp_dropouts_known_ = true;
#ifdef USE_SENSOR
      if (this->hdmi_dropouts_sensor_ != nullptr)
        this->hdmi_dropouts_sensor_->publish_state(drops);
#endif
    }
  }
  // tekst stanu czyta `st` tylko przy swiezych danych; z niespojnej kopii nie publikujemy (nastepne przejscie petli)
  if (ever && (st_ok || !this->esp_fresh_) && (uint32_t) (now - this->link_pub_ms_) >= 500) {
    this->link_pub_ms_ = now;
    char txt[48];
    if (!this->esp_fresh_) {
      snprintf(txt, sizeof(txt), "no data from ESP32");
    } else if (!(st[4] & 0x01)) {
      snprintf(txt, sizeof(txt), "no signal");
    } else {
      static const char *const HDR[] = {"SDR", "HDR10", "HDR10+", "Dolby Vision", "HLG", "HDR?"};
      const uint16_t w = (uint16_t) (st[6] | (st[7] << 8)), hh = (uint16_t) (st[8] | (st[9] << 8));
      snprintf(txt, sizeof(txt), "%ux%u%c%u %s", w, hh, st[11] >= 32 && st[11] < 127 ? (char) st[11] : '?', st[10],
               st[5] < 6 ? HDR[st[5]] : "?");
    }
    if (this->hdmi_published_ != txt) {
      this->hdmi_published_ = txt;
      ESP_LOGI(TAG, "HDMI input: %s", txt);
#ifdef USE_TEXT_SENSOR
      if (this->hdmi_input_sensor_ != nullptr)
        this->hdmi_input_sensor_->publish_state(txt);
#endif
    }
  }
  this->console_loop_();
}

void SyncBox::console_close_(const char *why) {
  this->tun_active_ = false;
  this->con_client_.reset();
  ESP_LOGI(TAG, "ESP32 console: client disconnected (%s)", why);
}

// Serwer TCP konsoli ESP32: bajty od klienta ida tunelem do konsoli ESP32, wyjscie konsoli wraca do klienta.
// Jeden klient naraz. Gdy klient jest podlaczony, do kazdej ramki SPI dochodzi blok zwrotny po MISO.
void SyncBox::console_loop_() {
  if (this->console_port_ == 0)
    return;
  if (!this->con_server_) {
    if (this->con_server_failed_ || !network::is_connected())
      return;
    this->con_server_ = socket::socket_ip(SOCK_STREAM, 0);
    bool ok = static_cast<bool>(this->con_server_);
    if (ok) {
      int en = 1;
      this->con_server_->setsockopt(SOL_SOCKET, SO_REUSEADDR, &en, sizeof(en));
      this->con_server_->setblocking(false);
      struct sockaddr_storage sa;
      const socklen_t sl = socket::set_sockaddr_any((struct sockaddr *) &sa, sizeof(sa), this->console_port_);
      ok = sl != 0 && this->con_server_->bind((struct sockaddr *) &sa, sl) == 0 && this->con_server_->listen(1) == 0;
    }
    if (!ok) {
      ESP_LOGE(TAG, "ESP32 console: cannot open port %u", this->console_port_);
      this->con_server_.reset();
      this->con_server_failed_ = true;
      return;
    }
    ESP_LOGI(TAG, "ESP32 console: TCP port %u", this->console_port_);
  }
#ifdef HDMI_SYNCBOX_WEB_UPDATE
  if (this->esp_update_.active() || this->esp_tunnel_) {
    this->esp_update_loop_();
    return;
  }
#endif
  if (!this->con_client_) {
    struct sockaddr_storage src;
    socklen_t al = sizeof(src);
    auto c = this->con_server_->accept((struct sockaddr *) &src, &al);
    if (!c)
      return;
    int en = 1;
    c->setsockopt(IPPROTO_TCP, TCP_NODELAY, &en, sizeof(en));
    c->setblocking(false);
    this->con_client_ = std::move(c);
    this->con_authed_ = false;
    this->con_auth_buf_.clear();
    this->con_up_.drop_all();
    this->tun_resetting_ = true;  // obie strony tunelu zaczynaja od zera
    this->tun_active_ = true;
    this->con_reset_ms_ = millis();
    ESP_LOGI(TAG, "ESP32 console: client connected");
    return;
  }
  if (this->tun_resetting_) {
    // czekamy, az ESP32 potwierdzi zerowanie tunelu (2-3 ramki); bez odpowiedzi (stary firmware ESP32, brak linii
    // MISO) klient dostaje komunikat i jest rozlaczany, zeby nie blokowal portu
    if ((uint32_t) (millis() - this->con_reset_ms_) > 3000) {
      static const char MSG[] = "ERR ESP32 does not answer on the return link\n";
      this->con_client_->write(MSG, sizeof(MSG) - 1);
      this->console_close_("ESP32 does not answer");  // najpierw wylacza tunel: watek SPI moze wejsc miedzy te linie
      this->tun_resetting_ = false;
    }
    return;
  }
  static uint8_t buf[1024];
  // klient -> ESP32
  uint32_t want = this->con_authed_ ? this->con_dn_.space() : 64;
  if (want > sizeof(buf))
    want = sizeof(buf);
  if (want != 0) {
    const ssize_t n = this->con_client_->read(buf, want);
    if (n == 0) {
      this->console_close_("connection closed");
      return;
    }
    if (n < 0) {
      if (errno != EWOULDBLOCK && errno != EAGAIN) {
        this->console_close_("read error");
        return;
      }
    } else if (this->con_authed_) {
      this->con_dn_.write(buf, (uint32_t) n);
    } else {
      // pierwsza linia od klienta to haslo
      for (ssize_t i = 0; i < n; i++) {
        if (this->con_authed_) {
          this->con_dn_.write(buf + i, 1);
        } else if (buf[i] == '\n') {
          AccessPassword::Text password;
          if (AccessPassword::copy(password) && this->con_auth_buf_ == password) {
            this->con_authed_ = true;
          } else {
            this->con_client_->write("ERR password\n", 13);
            this->console_close_("wrong password");
            return;
          }
        } else if (buf[i] != '\r' && this->con_auth_buf_.size() < 80) {
          this->con_auth_buf_.push_back((char) buf[i]);
        }
      }
    }
  }
  // ESP32 -> klient
  if (this->con_authed_) {
    uint32_t n = this->con_up_.avail();
    if (n > sizeof(buf))
      n = sizeof(buf);
    if (n != 0) {
      for (uint32_t i = 0; i < n; i++)
        buf[i] = this->con_up_.b[(this->con_up_.r + i) % this->con_up_.size];
      const ssize_t w = this->con_client_->write(buf, n);
      if (w > 0) {
        this->con_up_.r = this->con_up_.r + (uint32_t) w;
      } else if (w < 0 && errno != EWOULDBLOCK && errno != EAGAIN) {
        this->console_close_("write error");
        return;
      }
    }
  }
}

#ifdef HDMI_SYNCBOX_WEB_UPDATE
const char *SyncBox::request_esp_update(uint32_t size, uint32_t crc) {
  if (this->console_port_ == 0 || this->aux_frames_ == 0 || millis() - this->aux_seen_ms_ > 1500)
    return "La box non riceve dati dall'ESP32: riavviala e riprova";
  if (this->con_client_)
    return "La console dell'ESP32 e' gia' in uso da un computer";
  if (!this->esp_block_)
    this->esp_block_.reset(new (std::nothrow) uint8_t[EspUpdate::BLOCK]);
  if (!this->esp_block_)
    return "Memoria insufficiente: riavvia la box e riprova";
  this->esp_update_.begin(size, crc, this->esp_block_.get(), millis());
  return nullptr;
}

void SyncBox::cancel_esp_update(const char *why) {
  this->defer([this, why]() { this->esp_update_.fail(why); });
}

// Main loop: takes the console tunnel for the whole update, restart of the ESP32 included.
void SyncBox::esp_update_loop_() {
  if (!this->esp_tunnel_) {
    if (this->con_client_) {
      this->esp_update_.fail("La console dell'ESP32 e' gia' in uso da un computer");
      return;
    }
    ESP_LOGI(TAG, "ESP32 update from the browser");
    this->con_up_.drop_all();
    this->tun_resetting_ = true;
    this->tun_active_ = true;
    this->esp_tunnel_ = true;
    return;
  }
  this->esp_update_.run(this->con_up_, this->con_dn_, this->tun_resetting_, millis());
  if (this->esp_update_.active())
    return;
  this->tun_active_ = false;
  this->tun_resetting_ = false;
  this->esp_tunnel_ = false;
  if (this->esp_update_.state() == EspUpdate::DONE) {
    ESP_LOGI(TAG, "ESP32 updated");
  } else {
    ESP_LOGE(TAG, "ESP32 update: %s", this->esp_update_.error());
  }
}

void SyncBox::pause_for_update(bool pause) {
  this->defer([this, pause]() {
    if (pause == this->update_paused_)
      return;
    this->update_paused_ = pause;
    if (pause) {
      this->stop_strip_timer_();
      this->strip_output_period_us_ = 0;
    } else if (this->light_ != nullptr) {
      this->light_->refresh();
    }
  });
}

void SyncBox::restart_after_update() {
  // Time for the answer to reach the browser.
  this->defer([this]() { this->set_timeout(1500, []() { App.safe_reboot(); }); });
}
#endif

void SyncBox::spi_task_() {
  struct spi_message msg{};
  const uint16_t stock_size = this->frame_size_;
  const uint16_t capacity = std::max(stock_size, SBG2_TRANSFER);
  uint8_t *const rx = this->rx_buf_;
  uint8_t marker = 0xA5;
  while (true) {
    // CS can end a transfer before the DMA buffer fills. Clear old SBX1
    // trailers and mark both sides of the headerless frame boundary.
    memset(rx, 0, capacity);
    marker ^= 0xFF;
    rx[stock_size - 3] = marker;
    rx[stock_size - 2] = static_cast<uint8_t>(~marker);
    rx[stock_size - 1] = marker;
    const size_t guard = std::min<size_t>(4, capacity - stock_size);
    memset(rx + stock_size, 0xA5, guard);
    const uint16_t tx_len = this->build_dn_();
    msg.send_buf = tx_len != 0 ? this->dn_buf_ : nullptr;
    msg.send_len = tx_len;
    msg.recv_buf = rx;
    msg.recv_len = capacity;
    bk_spi_slave_dma_xfer(&msg);
    const uint32_t received_us = strip_wire_micros();

    const bool sbg2 = memcmp(rx, "SBG2", 4) == 0;
    uint8_t w = this->stock_w_, h = this->stock_h_;
    const uint8_t *pixels = rx;
    if (sbg2) {
      w = rx[4];
      h = rx[5];
      if (rx[6] != static_cast<uint8_t>(~w) || rx[7] != static_cast<uint8_t>(~h) ||
          !(rx[11] & 1) || rx[12] != 0x5A || rx[13] != 0xA5 || rx[14] != 0xC3 || rx[15] != 0x3C ||
          w > 48 || h > 27) {
        this->frames_partial_++;
        continue;
      }
      const size_t aux = SBG2_HEADER + size_t(w) * h * 3;
      if (aux + AUX_LEN <= capacity)
        this->parse_aux_(rx + aux);
      if (w == 0 || h == 0)
        continue;  // Status-only transfers must not keep the HDMI signal alive.
      pixels += SBG2_HEADER;
      if (memcmp(pixels + size_t(w) * h * 3, "SBX1", 4) != 0) {
        this->frames_partial_++;
        continue;
      }
    } else {
      const bool short_frame = rx[stock_size - 3] == marker &&
                               rx[stock_size - 2] == static_cast<uint8_t>(~marker) &&
                               rx[stock_size - 1] == marker;
      if (short_frame || size_t(w) * h * 3 > stock_size ||
          memcmp(rx + stock_size, "\xA5\xA5\xA5\xA5", guard) != 0) {
        this->frames_partial_++;
        continue;
      }
    }

    // During UDP playback only track SPI activity. Do not copy or process the image.
    if (this->skip_hdmi_) {
      this->frames_total_++;
      continue;
    }
    const size_t bytes = size_t(w) * h * 3;
    if (sbg2) {
      uint32_t sum = 0;
      for (size_t i = 0; i < bytes; ++i)
        sum += pixels[i];
      if (static_cast<uint16_t>(sum) != (rx[9] | (rx[10] << 8))) {
        this->frames_partial_++;
        continue;
      }
    }
    this->frames_total_++;
    if (!this->frame_ready_) {
      memcpy(this->frame_buf_, pixels, bytes);
      this->frame_w_ = w;
      this->frame_h_ = h;
      this->frame_sbg2_ = sbg2;
      this->hdmi_received_us_ = received_us;
      this->frame_ready_ = true;
      this->enable_loop_soon_any_context();
    } else {
      this->frames_dropped_++;
    }
  }
}

void SyncBox::update_crop_(const uint8_t *rows, const uint8_t *cols, const uint8_t *cols_mid) {
  // Row and column peaks distinguish black bars from dim scenes.
  const int W = this->grid_w_, H = this->grid_h_;
  // Limit cropping to a quarter of the image per side.
  const int max_v = H / 4, max_h = W / 4;
  bool any_bright = false;
  for (int y = 0; y < H; y++)
    if (rows[y] >= LUM_DARK)
      any_bright = true;
  if (!any_bright)
    return;  // Preserve crop on a black screen.
  int top = 0, bot = 0, left = 0, right = 0;
  while (top <= max_v && top < H && rows[top] < LUM_BAR)
    top++;
  while (bot <= max_v && bot < H && rows[H - 1 - bot] < LUM_BAR)
    bot++;
  if (top > max_v)
    top = 0;
  if (bot > max_v)
    bot = 0;
  while (left <= max_h && left < W && cols[left] < LUM_BAR)
    left++;
  while (right <= max_h && right < W && cols[W - 1 - right] < LUM_BAR)
    right++;
  // Use the middle rows to avoid horizontal blur at the top and bottom edges.
  const auto refine = [&](int n, bool from_left) {
    if (n == 0 || n > max_h)
      return n;
    const auto at = [&](int i) { return (int) cols_mid[from_left ? i : W - 1 - i]; };
    for (int k = 0; k < 3 && n < max_h && at(n) < LUM_BAR; k++)
      n++;
    if (n < max_h && n + 1 < W && at(n) * 2 < at(n + 1))
      n++;  // Partially lit boundary column.
    return n;
  };
  left = refine(left, true);
  right = refine(right, false);
  if (left > max_h || right > max_h) {
    left = right = 0;
  } else {
    // Asymmetric dark areas may be part of the picture.
    const int d = left > right ? left - right : right - left;
    left = right = d > 1 ? 0 : std::min(left, right);
  }
  const Crop cand{(uint8_t) left, (uint8_t) top, (uint8_t) (W - 1 - right), (uint8_t) (H - 1 - bot)};
  if (cand == this->crop_) {
    this->pending_crop_ = cand;
    this->pending_count_ = 0;
    return;
  }
  if (cand == this->pending_crop_) {
    if (this->pending_count_ < 255)
      this->pending_count_++;
  } else {
    this->pending_crop_ = cand;
    this->pending_count_ = 0;
  }
  const bool grows = cand.x0 <= this->crop_.x0 && cand.x1 >= this->crop_.x1 && cand.y0 <= this->crop_.y0 &&
                     cand.y1 >= this->crop_.y1;
  if (this->pending_count_ >= (grows ? CROP_GROW_FRAMES : CROP_SHRINK_FRAMES)) {
    this->crop_ = cand;
    ESP_LOGI(TAG, "Crop: x %u..%u, y %u..%u", cand.x0, cand.x1, cand.y0, cand.y1);
  }
}

void SyncBox::cell_range_(const ZoneCell &zone, uint8_t &xa, uint8_t &xb, uint8_t &ya, uint8_t &yb) const {
  const int cx0 = this->crop_.x0, cx1 = this->crop_.x1, cy0 = this->crop_.y0, cy1 = this->crop_.y1;
  const int cw = cx1 - cx0 + 1, ch = cy1 - cy0 + 1;
  const uint8_t side = zone.side;
  const int d = this->depth_;
  const int off = this->side_offset_[side];

  const auto span = [&zone](int base, int total, int &a, int &b) {
    a = base + std::min((int) floorf(zone.from * total + 1e-3f), total - 1);
    b = base + (int) ceilf(zone.to * total - 1e-3f) - 1;
    if (b < a)
      b = a;
  };

  int a = 0, b = 0, x0 = 0, x1 = 0, y0 = 0, y1 = 0;
  switch (side) {
    case SIDE_LEFT:
      span(cy0, ch, a, b);
      y0 = a;
      y1 = b;
      x0 = cx0 + off;
      x1 = x0 + d - 1;
      break;
    case SIDE_TOP:
      span(cx0, cw, a, b);
      x0 = a;
      x1 = b;
      y0 = cy0 + off;
      y1 = y0 + d - 1;
      break;
    case SIDE_RIGHT:
      span(cy0, ch, a, b);
      y0 = a;
      y1 = b;
      x1 = cx1 - off;
      x0 = x1 - d + 1;
      break;
    default:  // Bottom
      span(cx0, cw, a, b);
      x0 = a;
      x1 = b;
      y1 = cy1 - off;
      y0 = y1 - d + 1;
      break;
  }
  const int gw = this->grid_w_ - 1, gh = this->grid_h_ - 1;
  x0 = std::clamp(x0, 0, gw);
  x1 = std::clamp(x1, 0, gw);
  y0 = std::clamp(y0, 0, gh);
  y1 = std::clamp(y1, 0, gh);
  if (x1 < x0)
    x1 = x0;
  if (y1 < y0)
    y1 = y0;
  xa = x0;
  xb = x1;
  ya = y0;
  yb = y1;
}

bool SyncBox::process_frame_() {
  if (!this->grid_detected_ || this->grid_w_ != this->frame_w_ || this->grid_h_ != this->frame_h_ ||
      this->grid_sbg2_ != this->frame_sbg2_) {
    this->grid_detected_ = true;
    this->grid_w_ = this->frame_w_;
    this->grid_h_ = this->frame_h_;
    this->grid_sbg2_ = this->frame_sbg2_;
    this->crop_ = Crop{0, 0, uint8_t(this->grid_w_ - 1), uint8_t(this->grid_h_ - 1)};
    this->pending_crop_ = this->crop_;
    this->pending_count_ = 0;
    std::fill(this->mix_v_.begin(), this->mix_v_.end(), 0.0f);
    std::fill(this->mix_d_.begin(), this->mix_d_.end(), 0.0f);
    this->hdmi_cadence_ = {};
    ESP_LOGI(TAG, "HDMI %s %ux%u", this->grid_sbg2_ ? "SBG2" : "stock", this->grid_w_, this->grid_h_);
  }
  const int W = this->grid_w_, H = this->grid_h_;
  const uint8_t *f = this->frame_buf_;
  const uint8_t ir = this->grid_sbg2_ ? 0 : this->pix_order_[0];
  const uint8_t ig = this->grid_sbg2_ ? 1 : this->pix_order_[1];
  const uint8_t ib = this->grid_sbg2_ ? 2 : this->pix_order_[2];

  if (this->letterbox_) {
    uint8_t rows[64] = {0}, cols[64] = {0}, cols_mid[64] = {0};
    // The center rows give the sharpest lateral boundaries.
    const int ym0 = H * 3 / 8, ym1 = H - 1 - H * 3 / 8;
    for (int y = 0; y < H; y++) {
      const uint8_t *p = f + y * W * 3;
      const bool mid = y >= ym0 && y <= ym1;
      uint8_t rm = 0;
      for (int x = 0; x < W; x++, p += 3) {
        const uint8_t l = std::max(p[0], std::max(p[1], p[2]));
        if (l > rm)
          rm = l;
        if (l > cols[x])
          cols[x] = l;
        if (mid && l > cols_mid[x])
          cols_mid[x] = l;
      }
      rows[y] = rm;
    }
    this->update_crop_(rows, cols, cols_mid);
  }

  if (this->lut_dirty_)
    this->rebuild_lut_();
  this->hdmi_cadence_.observe(this->hdmi_received_us_);
  const float vb = this->video_brightness_;
  const size_t n = this->seq_.size();
  const float mix = this->inner_mix_, dim = this->inner_dim_;
  const bool mix_on = (mix > 0.0f || dim > 0.0f) && this->mix_v_.size() >= n && this->mix_d_.size() >= n;
  const auto period = this->hdmi_cadence_.period();
  const float mix_att = std::min(1.0f, (period == 0 ? 100000U : period) / MIX_TAU_US);
  for (size_t s = 0; s < n; s++) {
    uint8_t xa, xb, ya, yb;
    this->cell_range_(this->seq_[s], xa, xb, ya, yb);
    uint32_t r = 0, g = 0, b = 0, cnt = 0;
    for (int y = ya; y <= yb; y++) {
      for (int x = xa; x <= xb; x++) {
        const uint8_t *p = f + (y * W + x) * 3;
        r += p[ir];
        g += p[ig];
        b += p[ib];
        cnt++;
      }
    }
    if (cnt == 0)
      cnt = 1;
    // Interpolate the floating-point lookup table for fractional zone averages.
    const auto lut = [this, cnt](int c, uint32_t sum) -> float {
      const float a = (float) sum / (float) cnt;
      int i = (int) a;
      if (i >= 255)
        return this->lutf_[c][255];
      const float t = a - (float) i;
      return this->lutf_[c][i] + (this->lutf_[c][i + 1] - this->lutf_[c][i]) * t;
    };
    float fr = lut(0, r), fg = lut(1, g), fb = lut(2, b);
    this->apply_color_tuning_(fr, fg, fb);
    // Add only the missing light from the inner region, preserving edge detail.
    if (mix_on) {
      float &vs = this->mix_v_[s];
      uint8_t ixa = xa, ixb = xb, iya = ya, iyb = yb;
      if (!this->inner_range_(this->seq_[s].side, ixa, ixb, iya, iyb)) {
        vs = 0.0f;
      } else {
        uint32_t mr = 0, mg = 0, mb = 0;
        for (int y = iya; y <= iyb; y++) {
          const uint8_t *p = f + (y * W + ixa) * 3;
          for (int x = ixa; x <= ixb; x++, p += 3) {
            mr += this->lut_[0][p[ir]];
            mg += this->lut_[1][p[ig]];
            mb += this->lut_[2][p[ib]];
          }
        }
        const float inv = 1.0f / (float) ((iyb - iya + 1) * (ixb - ixa + 1));
        float m_r = (float) mr * inv, m_g = (float) mg * inv, m_b = (float) mb * inv;
        this->apply_color_tuning_(m_r, m_g, m_b);
        const float vm = std::max(m_r, std::max(m_g, m_b)), ve = std::max(fr, std::max(fg, fb));
        vs += (vm - vs) * mix_att;
        const float veff = vm < vs ? vm : vs;
        const float lift = mix * (veff - MIX_KNEE) - ve;
        if (lift > 0.0f) {
          const float k = lift / vm;
          fr += k * m_r;
          fg += k * m_g;
          fb += k * m_b;
        }
        // When the center is darker, reduce edge brightness without changing its hue.
        float &vd = this->mix_d_[s];
        if (vm >= vd)
          vd = vm;
        else
          vd += (vm - vd) * mix_att;
        if (dim > 0.0f && vd < ve) {
          const float k = 1.0f - dim * (ve - vd) / ve;
          fr *= k;
          fg *= k;
          fb *= k;
        }
      }
    }
    float *levels = &this->hdmi_levels_[s * 3];
    levels[0] = fr;
    levels[1] = fg;
    levels[2] = fb;
    this->seg_colors_[s] = Color((uint8_t) (fr * vb + 0.5f), (uint8_t) (fg * vb + 0.5f),
                                 (uint8_t) (fb * vb + 0.5f));
  }
  return true;
}

void SyncBox::log_stats_() {
  if ((!this->log_frames_ && !this->log_sections_) || this->frames_total_ - this->last_log_frames_ < 60)
    return;
  this->last_log_frames_ = this->frames_total_;
  const uint32_t t0 = micros();
  if (this->log_frames_) {
    const uint8_t *f = this->frame_buf_;
    ESP_LOGI(TAG,
             "frames: %u ok, %u partial, %u dropped; video %.1f fps, strip %.1f fps; bytes: %02X %02X %02X %02X "
             "%02X %02X; seg0=%02X%02X%02X; log %u us",
             (unsigned) this->frames_total_, (unsigned) this->frames_partial_, (unsigned) this->frames_dropped_,
             this->video_fps_, this->led_fps_, f[0], f[1], f[2], f[3], f[4], f[5], this->seg_colors_[0].r,
             this->seg_colors_[0].g, this->seg_colors_[0].b, (unsigned) this->log_us_);
  }
  if (this->log_sections_)
    this->log_sections_line_();
  this->log_us_ = micros() - t0;
}

// Report the sampled zones in strip order.
void SyncBox::log_sections_line_() {
  static const char NAMES[4] = {'L', 'T', 'R', 'B'};
  ESP_LOGI(TAG, "sections: crop x %u..%u y %u..%u inner %.0f%%", this->crop_.x0, this->crop_.x1, this->crop_.y0,
           this->crop_.y1, this->inner_mix_ * 100.0f);
  char buf[300];
  int k = 0;
  for (size_t s = 0; s < this->seq_.size(); s++) {
    const Color c = this->seg_colors_[s];
    k += snprintf(buf + k, sizeof(buf) - k, "%c%02X%02X%02X ", NAMES[this->seq_[s].side], c.r, c.g, c.b);
    if (k > (int) sizeof(buf) - 12 || s + 1 == this->seq_.size()) {
      ESP_LOGI(TAG, "%s", buf);
      k = 0;
    }
  }
}

// Extend the edge sample toward the center along the same zone.
bool SyncBox::inner_range_(uint8_t side, uint8_t &xa, uint8_t &xb, uint8_t &ya, uint8_t &yb) const {
  const int cx0 = this->crop_.x0, cx1 = this->crop_.x1, cy0 = this->crop_.y0, cy1 = this->crop_.y1;
  const int cw = cx1 - cx0 + 1, ch = cy1 - cy0 + 1;
  int a, b;
  switch (side) {
    case SIDE_LEFT:
      a = xb + 1;
      b = cx0 + cw / 2 - 1;
      break;
    case SIDE_RIGHT:
      a = cx1 - cw / 2 + 1;
      b = xa - 1;
      break;
    case SIDE_TOP:
      a = yb + 1;
      b = cy0 + ch / 2 - 1;
      break;
    default:  // SIDE_BOTTOM
      a = cy1 - ch / 2 + 1;
      b = ya - 1;
      break;
  }
  if (b - a + 1 < MIX_MIN_CELLS)
    return false;
  if (side == SIDE_LEFT || side == SIDE_RIGHT) {
    xa = (uint8_t) a;
    xb = (uint8_t) b;
  } else {
    ya = (uint8_t) a;
    yb = (uint8_t) b;
  }
  return true;
}

#else
void SyncBox::spi_task_() {}
void SyncBox::update_crop_(const uint8_t *, const uint8_t *, const uint8_t *) {}
void SyncBox::cell_range_(const ZoneCell &, uint8_t &xa, uint8_t &xb, uint8_t &ya, uint8_t &yb) const {
  xa = xb = ya = yb = 0;
}
bool SyncBox::process_frame_() { return false; }
void SyncBox::log_stats_() {}
void SyncBox::log_sections_line_() {}
bool SyncBox::inner_range_(uint8_t, uint8_t &, uint8_t &, uint8_t &, uint8_t &) const { return false; }
#endif

void SyncBoxLight::setup() {
  if (this->num_leds_ == 0 && this->parent_ != nullptr)
    this->num_leds_ = this->parent_->total_segments();
  if (this->num_leds_ == 0)
    this->num_leds_ = 28;
  RAMAllocator<uint8_t> allocator;
  if (!this->strip_colors_.allocate(allocator, this->num_leds_)) {
    ESP_LOGE(TAG, "Out of memory for the strip buffer");
    this->mark_failed();
    return;
  }
  this->accessor_ = &this->strip_colors_;
  const size_t channels = this->num_leds_ * 3;
  this->output_rgb_.assign(channels, 0);
  this->strip_target_levels_.resize(channels);
  this->fallback_transition_.reserve(channels);
  this->vid_f_.assign(channels, 0.0f);
  this->dith_err_.assign(channels, 0);
  this->rendered_.assign(channels, 0.0f);
  this->fade_from_.assign(channels, 0.0f);
}

void SyncBoxLight::dump_config() {
  ESP_LOGCONFIG(TAG,
                "Sync Box LED strip:\n"
                "  Sections: %u\n"
                "  Max refresh rate: %u us",
                this->num_leds_, (unsigned) this->max_refresh_rate_);
}

std::unique_ptr<light::LightTransformer> SyncBoxLight::create_default_transition() {
  // The hub applies brightness to each target before quantizing the output.
  return LightOutput::create_default_transition();
}

void SyncBoxLight::setup_state(light::LightState *state) {
  AddressableLight::setup_state(state);
  this->manual_transition_ms_ = state->get_default_transition_length();
  state->add_remote_values_listener(this);
  if (this->parent_ != nullptr)
    this->parent_->get_lamp()->setup(state);
}

void SyncBoxLight::on_light_remote_values_update() {
  auto &light = *this->state_parent_;
  if (!light.remote_values.is_on()) {
    // ESPHome has already stopped the effect. Fade its last visible frame.
    if (!this->was_off_ && this->selected_effect_ != 0 && this->video_f_)
      this->start_fade_(Fade::POWER_OFF, this->manual_transition_ms_ * 1000U);
    this->expected_on_ = light.remote_values;
    this->expected_on_.set_state(true);
    this->was_off_ = true;
    return;
  }

  if (this->was_off_) {
    this->was_off_ = false;
    // HA sends color_mode even on a simple ON. ESPHome only resumes a bare ON.
    if (this->resume_effect_ && this->selected_effect_ != 0 && light.get_current_effect_index() == 0 &&
        light.remote_values == this->expected_on_) {
      light.make_call().set_effect(this->selected_effect_).set_publish(false).set_save(false).perform();
    }
    // Starting an effect cancels ESPHome's transition. Blend the actual frames
    // so the same power curve applies to HDMI, UDP and addressable effects.
    if (light.get_current_effect_index() != 0 || this->fade_ == Fade::POWER_OFF)
      this->start_fade_(Fade::POWER_ON, this->manual_transition_ms_ * 1000U);
  }
  this->selected_effect_ = light.get_current_effect_index();
}

void SyncBoxLight::update_state(light::LightState *state) {
  AddressableLight::update_state(state);
  this->update_transition_default();
}

void SyncBoxLight::update_transition_default() {
  if (this->state_parent_ == nullptr || this->parent_ == nullptr)
    return;
  const uint32_t duration = this->parent_->uses_manual_light() ? this->manual_transition_ms_ : 0U;
  if (this->state_parent_->get_default_transition_length() != duration)
    this->state_parent_->set_default_transition_length(duration);
}

void SyncBoxLight::write_state(light::LightState *state) {
  if (this->parent_ == nullptr || this->strip_colors_.color_data == nullptr || state == nullptr)
    return;
  if (!state->current_values.is_on()) {
    if (this->fade_ != Fade::POWER_OFF && !state->remote_values.is_on() && this->parent_->is_enabled())
      this->turn_off_strip_();
    return;
  }
  if (this->parent_->uses_animation())
    this->mark_shown_();
}

void SyncBoxLight::turn_off_strip_() {
  this->reset_precision();
  std::fill(this->vid_f_.begin(), this->vid_f_.end(), 0.0f);
  std::fill(this->output_rgb_.begin(), this->output_rgb_.end(), 0);
  this->parent_->transmit(this->output_rgb_.data(), this->num_leds_, false);
}

void SyncBoxLight::render_animation() {
  if (this->strip_colors_.color_data == nullptr)
    return;
  for (size_t i = 0; i < this->vid_f_.size(); ++i)
    this->vid_f_[i] = this->strip_colors_.color_data[i] * this->animation_correction_[i % 3];
  const bool first = !this->video_f_;
  this->video_f_ = true;
  if (this->fade_ == Fade::SOURCE)
    this->fade_ = Fade::NONE;
  this->write_precision_(first);
}

void SyncBoxLight::write_precision_(bool force) {
  if (!this->is_on() || this->parent_ == nullptr || this->output_rgb_.empty())
    return;
  const uint32_t now = micros();
  if (this->max_refresh_rate_ != 0 && now - this->last_refresh_ < this->max_refresh_rate_)
    return;
  this->last_refresh_ = now;
  const auto &state = this->state_parent_->current_values;
  // Ambilight targets already include the configured brightness.
  const float manual_gain = this->parent_->uses_video_brightness() ? 1.0f : state.get_brightness();
  const float power_level = state.get_state();
  const bool animation = this->parent_->uses_animation();
  const bool dither = this->parent_->uses_output_dithering();
  const bool use_worker = this->parent_->uses_strip_worker();
  this->strip_target_levels_.resize(this->vid_f_.size());
  float blend = 1.0f;
  if (this->fade_ != Fade::NONE) {
    const uint32_t elapsed = now - this->fade_start_us_;
    if (elapsed < this->fade_duration_us_) {
      blend = static_cast<float>(elapsed) / this->fade_duration_us_;
      if (this->power_fading_()) {
        // Same smoothstep curve as ESPHome's LightTransformer.
        blend = blend * blend * blend * (blend * (blend * 6.0f - 15.0f) + 10.0f);
      }
    } else if (this->fade_ == Fade::POWER_OFF) {
      this->turn_off_strip_();
      return;
    } else {
      this->fade_ = Fade::NONE;
    }
  }
  const bool fading_off = this->fade_ == Fade::POWER_OFF;
  for (size_t i = 0; i < this->vid_f_.size(); ++i) {
    float target = fading_off ? 0.0f : std::clamp(this->vid_f_[i] * manual_gain * power_level, 0.0f, 255.0f);
    if (animation)
      target = 255.0f * this->state_parent_->gamma_correct_lut(target / 255.0f);
    const float v = blend < 1.0f ? this->fade_from_[i] + (target - this->fade_from_[i]) * blend : target;
    this->rendered_[i] = v;
    this->strip_target_levels_[i] = static_cast<uint16_t>(v * 256.0f + 0.5f);
  }
  // Source and power fades already generate intermediate targets in this task.
  const bool video_transition = this->fade_ == Fade::NONE;
  const uint32_t interpolation_us = video_transition ? this->parent_->interpolation_period() : 0U;
  const uint32_t smoothing_us = video_transition ? this->parent_->output_smoothing_us() : 0U;
  if (use_worker) {
    this->fallback_transition_.reset();
    this->parent_->queue_strip_levels(this->strip_target_levels_, interpolation_us, smoothing_us, dither, force);
    return;
  }

  this->fallback_transition_.retarget(this->strip_target_levels_, now, interpolation_us, smoothing_us);
  bool changed = false;
  for (size_t i = 0; i < this->vid_f_.size(); ++i) {
    const uint16_t target = this->fallback_transition_.level(i);
    this->rendered_[i] = target / 256.0f;
    const uint8_t level = strip_output_level(target, dither, this->dith_err_[i]);
    changed |= this->output_rgb_[i] != level;
    this->output_rgb_[i] = level;
  }
  if (force || changed)
    this->parent_->transmit(this->output_rgb_.data(), this->num_leds_, true);
}

void SyncBoxLight::push_video_f(const float *rgb, size_t n, bool repeat) {
  if (!this->is_on() || this->vid_f_.empty())
    return;
  const size_t channels = 3 * std::min<size_t>(n, this->num_leds_);
  std::copy_n(rgb, channels, this->vid_f_.begin());
  const bool first = !this->video_f_;
  this->video_f_ = true;
  this->write_precision_(repeat || first);
}

void SyncBoxLight::reset_precision() {
  this->video_f_ = false;
  this->fade_ = Fade::NONE;
  this->fallback_transition_.reset();
  std::fill(this->dith_err_.begin(), this->dith_err_.end(), 0);
}

void SyncBoxLight::begin_source_transition(uint32_t duration_us) {
  if (this->fade_ == Fade::POWER_OFF)
    return;
  if (this->fade_ == Fade::POWER_ON) {
    // UDP can take over from HDMI or standby partway through power-up.
    // Continue from the visible colors without extending the power transition.
    const uint32_t elapsed = micros() - this->fade_start_us_;
    if (this->video_f_ && elapsed < this->fade_duration_us_)
      this->start_fade_(Fade::POWER_ON, this->fade_duration_us_ - elapsed);
    return;
  }
  this->start_fade_(Fade::SOURCE, this->video_f_ ? duration_us : 0U);
}

void SyncBoxLight::start_fade_(Fade fade, uint32_t duration_us) {
  this->fade_ = duration_us == 0 ? Fade::NONE : fade;
  if (duration_us == 0)
    return;
  if (!this->video_f_)
    std::fill(this->fade_from_.begin(), this->fade_from_.end(), 0.0f);
  else if (!this->parent_->copy_worker_output(this->fade_from_))
    this->fade_from_ = this->rendered_;
  this->fade_start_us_ = micros();
  this->fade_duration_us_ = duration_us;
}

void SyncBoxLight::refresh_transition() {
  if (this->fade_ != Fade::NONE && micros() - this->last_refresh_ >= (this->power_fading_() ? 1000U : 16000U))
    this->write_precision_(false);
}

void SyncBoxLight::refresh() {
  if (this->video_f_)
    this->write_precision_();
}

}  // namespace esphome::hdmi_syncbox

#endif  // USE_BK72XX

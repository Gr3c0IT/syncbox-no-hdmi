"""Eurodomest / LSC HDMI Sync Box (2. gen, T1-U / BK7238) - ESPHome component."""

from esphome import pins
import esphome.codegen as cg
from esphome.components import binary_sensor, light, number, sensor, socket, switch, text_sensor, web_server_base
from esphome.components.light.effects import register_addressable_effect
from esphome.components.light.types import AddressableLightEffect
from esphome.components.web_server_base import CONF_WEB_SERVER_BASE_ID
import esphome.config_validation as cv
from esphome.const import (
    CONF_BRIGHTNESS,
    CONF_ENABLE_PIN,
    CONF_ID,
    CONF_INVERTED,
    CONF_GAMMA_CORRECT,
    CONF_NAME,
    CONF_NUMBER,
)

CODEOWNERS = ["@vevsvevs"]
DEPENDENCIES = ["libretiny"]
AUTO_LOAD = ["md5", "web_server_base", "sensor", "binary_sensor", "text_sensor", "socket", "switch"]

hdmi_syncbox_ns = cg.esphome_ns.namespace("hdmi_syncbox")
SyncBox = hdmi_syncbox_ns.class_("SyncBox", cg.Component)
AlexaServer = hdmi_syncbox_ns.class_("AlexaServer", cg.Component)
Profiles = hdmi_syncbox_ns.class_("Profiles", cg.Component)
SyncBoxVideoEffect = hdmi_syncbox_ns.class_("SyncBoxVideoEffect", AddressableLightEffect)

CONF_HDMI_SYNCBOX_ID = "hdmi_syncbox_id"
CONF_LAYOUT = "layout"
CONF_ZONE_MAP = "zone_map"
MAX_MAP_ANCHORS = 32
CONF_LEFT = "left"
CONF_TOP = "top"
CONF_RIGHT = "right"
CONF_BOTTOM = "bottom"
CONF_START_CORNER = "start_corner"
CONF_DIRECTION = "direction"
CONF_COLOR_ORDER = "color_order"
CONF_UDP_COLOR_ORDER = "udp_color_order"
CONF_RGBW = "rgbw"
CONF_VIDEO = "video"
CONF_AMBILIGHT = "ambilight"
CONF_DITHERING_SWITCH = "dithering_switch"
CONF_INTERPOLATION_SWITCH = "interpolation_switch"

# Conservative budget based on BK7238 measurements with 28 zones at 800 Hz.
ZONE_UPDATES_PER_SECOND = 28 * 700
MAX_RENDER_HZ = 800
MIN_DITHER_HZ = 300
MIN_INTERPOLATION_HZ = 120
CONF_ENABLED = "enabled"
CONF_SPI_MODE = "spi_mode"
CONF_FRAME_SIZE = "frame_size"
CONF_GRID_WIDTH = "grid_width"
CONF_GRID_HEIGHT = "grid_height"
CONF_PIXEL_ORDER = "pixel_order"
CONF_DEPTH = "depth"
CONF_SMOOTHING_MS = "smoothing_ms"
CONF_SATURATION = "saturation"
CONF_LETTERBOX_DETECTION = "letterbox_detection"
CONF_SIGNAL_TIMEOUT = "signal_timeout"
CONF_LOG_FRAMES = "log_frames"
CONF_INNER_MIX = "inner_mix"
CONF_INNER_DIM = "inner_dim"
CONF_INTERPOLATION = "interpolation"
CONF_INPUT_FPS = "input_fps"
CONF_HDMI_SIGNAL = "hdmi_signal"
CONF_RESET_TIME = "reset_time"
CONF_REFRESH_INTERVAL = "refresh_interval"
CONF_WHITE_BALANCE = "white_balance"
CONF_RED = "red"
CONF_GREEN = "green"
CONF_BLUE = "blue"
CONF_BLACK_LEVEL = "black_level"
CONF_WHITE_LEVEL = "white_level"
CONF_AVERAGE_COLOR = "average_color"
CONF_HDMI_INPUT = "hdmi_input"
CONF_HDMI_DROPOUTS = "hdmi_dropouts"
CONF_ESP32_CONSOLE = "esp32_console"
CONF_WEB_UPDATE = "web_update"
CONF_PROFILES = "profiles"
CONF_ALEXA = "alexa"
CONF_LIGHT = "light"
CONF_SETTINGS = "settings"
CONF_DEFAULTS = "defaults"
CONF_EFFECT = "effect"
CONF_INITIAL_NAME = "initial_name"
MAX_PROFILES = 8
MAX_PROFILE_SETTINGS = 12
# Sides in clockwise order, starting from each corner.
CORNERS = {
    "bottom_left": 0,
    "top_left": 1,
    "top_right": 2,
    "bottom_right": 3,
}
DIRECTIONS = {"clockwise": True, "counter_clockwise": False}
ORDERS = {
    "RGB": (0, 1, 2),
    "RBG": (0, 2, 1),
    "GRB": (1, 0, 2),
    "GBR": (1, 2, 0),
    "BRG": (2, 0, 1),
    "BGR": (2, 1, 0),
}


def zone_count(layout):
    return sum(layout[side] for side in (CONF_LEFT, CONF_TOP, CONF_RIGHT, CONF_BOTTOM))


def _render_rate(config):
    # The limit is per transmitted byte: a fourth channel takes a third more time.
    rate = ZONE_UPDATES_PER_SECOND * 3 // (4 if config[CONF_RGBW] else 3)
    return min(MAX_RENDER_HZ, rate // zone_count(config[CONF_LAYOUT]))


def _validate_layout(value):
    if not zone_count(value):
        raise cv.Invalid("Configure at least one addressable zone in hdmi_syncbox.layout")
    if zone_count(value) > 256:
        raise cv.Invalid(f"The strip has {zone_count(value)} zones, the limit is 256")
    if value[CONF_BOTTOM] == 0:
        start = value[CONF_START_CORNER]
        direction = value[CONF_DIRECTION]
        ok = (start == "bottom_left" and direction == "clockwise") or (
            start == "bottom_right" and direction == "counter_clockwise"
        )
        if not ok:
            raise cv.Invalid(
                "With a 3-sided mounting (bottom: 0) the strip starts at bottom_left "
                "(clockwise) or bottom_right (counter_clockwise)."
            )
    return value


def _layout_zone_map(layout):
    """Evenly spaced zones on each side, as anchors for zone_map.h."""
    # Side start and length along the screen edge, clockwise from the top left corner of a 16:9 screen.
    edges = {CONF_LEFT: (-9, 9), CONF_TOP: (0, 16), CONF_RIGHT: (16, 9), CONF_BOTTOM: (25, 16)}
    sides = [CONF_LEFT, CONF_TOP, CONF_RIGHT, CONF_BOTTOM]
    clockwise = DIRECTIONS[layout[CONF_DIRECTION]]
    first = CORNERS[layout[CONF_START_CORNER]]
    order = [(first + k if clockwise else first - 1 - k) for k in range(4)]
    anchors, zone = [], 0
    for index in order:
        count = layout[sides[index % 4]]
        if not count:
            continue
        start, length = edges[sides[index % 4]]
        start += 50 * (index // 4)
        spots = [start + length * (k + 0.5) / count for k in ({0, count - 1})]
        spots.sort(reverse=not clockwise)
        for k, spot in zip(sorted({0, count - 1}), spots):
            anchors.append((zone + k, spot / 50))
        zone += count
    return anchors


def _validate_zone_map(config):
    zones = zone_count(config[CONF_LAYOUT])
    if zones < 2:
        raise cv.Invalid("At least two zones are needed")
    if CONF_ZONE_MAP not in config:
        config[CONF_ZONE_MAP] = _layout_zone_map(config[CONF_LAYOUT])
    anchors = config[CONF_ZONE_MAP]
    if not 2 <= len(anchors) <= MAX_MAP_ANCHORS:
        raise cv.Invalid(f"zone_map needs 2 to {MAX_MAP_ANCHORS} points")
    if anchors[0][0] != 0 or anchors[-1][0] != zones - 1:
        raise cv.Invalid(
            f"zone_map must start at zone 0 and end at zone {zones - 1}. "
            "If you changed the number of zones, delete zone_map and use the /mappa page"
        )
    steps = [(b[0] - a[0], b[1] - a[1]) for a, b in zip(anchors, anchors[1:])]
    if any(z <= 0 for z, _ in steps) or not (all(p > 0 for _, p in steps) or all(p < 0 for _, p in steps)):
        raise cv.Invalid("zone_map zones must increase and positions must keep one direction")
    if abs(anchors[-1][1] - anchors[0][1]) > 1:
        raise cv.Invalid("zone_map covers more than one turn")
    return config


def _zone_map_point(value):
    if not isinstance(value, list) or len(value) != 2:
        raise cv.Invalid("Expected [zone, position]")
    return (cv.int_range(min=0, max=255)(value[0]), cv.float_range(min=-3, max=3)(value[1]))


LAYOUT_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.Optional(CONF_LEFT, default=7): cv.int_range(min=0, max=128),
            cv.Optional(CONF_TOP, default=14): cv.int_range(min=0, max=128),
            cv.Optional(CONF_RIGHT, default=7): cv.int_range(min=0, max=128),
            cv.Optional(CONF_BOTTOM, default=0): cv.int_range(min=0, max=128),
            cv.Optional(CONF_START_CORNER, default="bottom_left"): cv.one_of(
                *CORNERS, lower=True
            ),
            cv.Optional(CONF_DIRECTION, default="clockwise"): cv.one_of(
                *DIRECTIONS, lower=True
            ),
        }
    ),
    _validate_layout,
)

AMBILIGHT_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_SMOOTHING_MS, default=45): cv.int_range(min=0, max=500),
        cv.Optional(CONF_SATURATION, default=1.3): cv.float_range(min=0.0, max=3.0),
        cv.Optional(CONF_BRIGHTNESS, default=1.0): cv.percentage,
        cv.Optional(CONF_INTERPOLATION, default=True): cv.boolean,
        cv.Optional(CONF_BLACK_LEVEL, default=0): cv.int_range(min=0, max=200),
        cv.Optional(CONF_WHITE_LEVEL, default=255): cv.int_range(min=50, max=255),
        cv.Optional(CONF_WHITE_BALANCE, default={}): cv.Schema(
            {
                cv.Optional(CONF_RED, default=1.0): cv.float_range(min=0.0, max=2.0),
                cv.Optional(CONF_GREEN, default=1.0): cv.float_range(min=0.0, max=2.0),
                cv.Optional(CONF_BLUE, default=1.0): cv.float_range(min=0.0, max=2.0),
            }
        ),
        cv.Optional(CONF_GAMMA_CORRECT, default=1.0): cv.float_range(min=0.3, max=4.0),
    }
)

VIDEO_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_ENABLED, default=True): cv.boolean,
        cv.Optional(CONF_SPI_MODE, default=0): cv.int_range(min=0, max=3),
        cv.Optional(CONF_FRAME_SIZE, default=768): cv.int_range(min=3, max=8192),
        cv.Optional(CONF_GRID_WIDTH, default=16): cv.int_range(min=1, max=64),
        cv.Optional(CONF_GRID_HEIGHT, default=16): cv.int_range(min=1, max=64),
        cv.Optional(CONF_PIXEL_ORDER, default="RGB"): cv.one_of(*ORDERS, upper=True),
        cv.Optional(CONF_DEPTH, default=3): cv.int_range(min=1, max=8),
        cv.Optional(CONF_LETTERBOX_DETECTION, default=True): cv.boolean,
        cv.Optional(
            CONF_SIGNAL_TIMEOUT, default="1000ms"
        ): cv.positive_time_period_milliseconds,
        cv.Optional(CONF_LOG_FRAMES, default=False): cv.boolean,
        cv.Optional(CONF_INNER_MIX, default=0.0): cv.percentage,
        cv.Optional(CONF_INNER_DIM, default=0.0): cv.percentage,
    }
)


def _profile_name(value):
    value = cv.string_strict(value).strip()
    if not value or len(value.encode()) > 31 or any(c in '"\\' or ord(c) < 32 for c in value):
        raise cv.Invalid("Profile names need 1 to 31 bytes, without quotes or backslashes")
    return value


def _validate_profiles(value):
    for item in value[CONF_DEFAULTS]:
        for key in item[CONF_SETTINGS]:
            if key not in value[CONF_SETTINGS]:
                raise cv.Invalid(f"Unknown profile setting '{key}'")
    return value


PROFILES_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(Profiles),
            cv.Required(CONF_LIGHT): cv.use_id(light.LightState),
            # Names used by the API, with the number that each one stores.
            cv.Required(CONF_SETTINGS): cv.All(
                cv.Schema({cv.valid_name: cv.use_id(number.Number)}), cv.Length(max=MAX_PROFILE_SETTINGS)
            ),
            # Created at the first start: the present settings with this name, then the defaults.
            cv.Required(CONF_INITIAL_NAME): _profile_name,
            cv.Optional(CONF_DEFAULTS, default=[]): cv.All(
                [
                    cv.Schema(
                        {
                            cv.Required(CONF_NAME): _profile_name,
                            cv.Optional(CONF_EFFECT, default="Ambilight"): cv.string_strict,
                            cv.Optional(CONF_SETTINGS, default={}): cv.Schema({cv.valid_name: cv.float_}),
                        }
                    )
                ],
                cv.Length(max=MAX_PROFILES - 1),
            ),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    _validate_profiles,
)

SyncBoxOutputSwitch = hdmi_syncbox_ns.class_("SyncBoxOutputSwitch", switch.Switch, cg.Component)
OUTPUT_SWITCH_SCHEMA = switch.switch_schema(
    SyncBoxOutputSwitch, block_inverted=True, default_restore_mode="RESTORE_DEFAULT_ON",
    entity_category="config",
).extend(cv.COMPONENT_SCHEMA)


def _output_options(config):
    # Remove unavailable entities before ESPHome resolves IDs and automations.
    rate = _render_rate(config)
    if rate < MIN_DITHER_HZ:
        config.pop(CONF_DITHERING_SWITCH, None)
    if rate < MIN_INTERPOLATION_HZ:
        config.pop(CONF_INTERPOLATION_SWITCH, None)
    return config


def _network_sockets(config):
    if CONF_ESP32_CONSOLE in config:
        socket.consume_sockets(1, "hdmi_syncbox_console", socket.SocketType.TCP_LISTEN)(config)
        socket.consume_sockets(1, "hdmi_syncbox_console")(config)
    if CONF_ALEXA in config:
        socket.consume_sockets(1, "hdmi_syncbox_alexa", socket.SocketType.UDP)(config)
    socket.consume_sockets(1, "hdmi_syncbox_raw_udp", socket.SocketType.UDP)(config)
    return config


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(SyncBox),
            cv.Optional(
                CONF_REFRESH_INTERVAL, default="1s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_AVERAGE_COLOR): text_sensor.text_sensor_schema(),
            cv.Optional(
                CONF_ENABLE_PIN, default={CONF_NUMBER: "P24", CONF_INVERTED: True}
            ): pins.gpio_output_pin_schema,
            cv.GenerateID(CONF_WEB_SERVER_BASE_ID): cv.use_id(web_server_base.WebServerBase),
            cv.Optional(CONF_LAYOUT, default={}): LAYOUT_SCHEMA,
            # Position of some zones along the screen edge, clockwise from the top left corner seen from
            # the front (1.0 = full turn). Without it the zones are spread evenly over the layout sides.
            cv.Optional(CONF_ZONE_MAP): [_zone_map_point],
            cv.Optional(CONF_COLOR_ORDER, default="BRG"): cv.one_of(*ORDERS, upper=True),
            # Defaults to color_order.
            cv.Optional(CONF_UDP_COLOR_ORDER): cv.one_of(*ORDERS, upper=True),
            # SK6812 RGBW: 32 bits per LED and SK6812 pulse widths.
            cv.Optional(CONF_RGBW, default=False): cv.boolean,
            cv.Optional(
                CONF_RESET_TIME, default="300us"
            ): cv.positive_time_period_microseconds,
            cv.Optional(CONF_VIDEO, default={}): VIDEO_SCHEMA,
            cv.Optional("udp_port", default=5568): cv.port,
            cv.Optional("udp_timeout", default="1s"): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_AMBILIGHT, default={}): AMBILIGHT_SCHEMA,
            cv.Optional(CONF_DITHERING_SWITCH): OUTPUT_SWITCH_SCHEMA,
            cv.Optional(CONF_INTERPOLATION_SWITCH): OUTPUT_SWITCH_SCHEMA,
            cv.Optional("source_transition", default="250ms"): cv.All(
                cv.positive_time_period_milliseconds, cv.Range(max=cv.TimePeriod(seconds=5))
            ),
            cv.Optional(CONF_INPUT_FPS): sensor.sensor_schema(
                unit_of_measurement="fps",
                accuracy_decimals=1,
            ),
            cv.Optional(CONF_HDMI_SIGNAL): binary_sensor.binary_sensor_schema(),
            cv.Optional(CONF_HDMI_INPUT): text_sensor.text_sensor_schema(),
            cv.Optional(CONF_HDMI_DROPOUTS): sensor.sensor_schema(accuracy_decimals=0),
            # TCP bridge to the ESP32 console, used to update the ESP32 over Wi-Fi.
            # The password is mandatory: anyone connected can replace the ESP32 firmware.
            # Update page for both chips at /aggiorna. Needs an ota: platform; the ESP32 needs esp32_console.
            cv.Optional(CONF_WEB_UPDATE): cv.All(
                cv.requires_component("ota"),
                cv.Schema({cv.Required("password"): cv.All(cv.string_strict, cv.Length(min=8, max=64))}),
            ),
            cv.Optional(CONF_PROFILES): PROFILES_SCHEMA,
            # Voice control from Echo devices on the same network. Needs the web server on port 80.
            cv.Optional(CONF_ALEXA): cv.Schema(
                {
                    cv.GenerateID(): cv.declare_id(AlexaServer),
                    cv.Required(CONF_LIGHT): cv.use_id(light.LightState),
                    cv.Required("ambilight_brightness"): cv.use_id(number.Number),
                    cv.Optional(CONF_NAME, default="Striscia"): _profile_name,
                }
            ).extend(cv.COMPONENT_SCHEMA),
            cv.Optional(CONF_ESP32_CONSOLE): cv.Schema(
                {
                    cv.Optional("port", default=2323): cv.port,
                    cv.Required("password"): cv.All(cv.string_strict, cv.Length(min=8, max=80)),
                }
            ),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    cv.only_on(["bk72xx"]),
    _validate_zone_map,
    _output_options,
    _network_sockets,
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await cg.get_variable(config[CONF_WEB_SERVER_BASE_ID])
    cg.add(var.set_udp_port(config["udp_port"]))
    cg.add(var.set_udp_timeout(config["udp_timeout"]))
    rate = _render_rate(config)
    cg.add(var.set_output_limits(rate, rate >= MIN_DITHER_HZ, rate >= MIN_INTERPOLATION_HZ))
    for key in (CONF_INTERPOLATION_SWITCH, CONF_DITHERING_SWITCH):
        if key in config:
            control = await switch.new_switch(config[key])
            await cg.register_component(control, config[key])
            cg.add(control.set_output(var, key == CONF_DITHERING_SWITCH))
    cg.add(var.set_source_transition(config["source_transition"]))

    pin = await cg.gpio_pin_expression(config[CONF_ENABLE_PIN])
    cg.add(var.set_enable_pin(pin))

    lay = config[CONF_LAYOUT]
    cg.add(
        var.set_sides(lay[CONF_LEFT], lay[CONF_TOP], lay[CONF_RIGHT], lay[CONF_BOTTOM])
    )
    cg.add(var.set_default_zone_map(",".join(f"{zone}:{pos:.4f}" for zone, pos in config[CONF_ZONE_MAP])))

    o = ORDERS[config[CONF_COLOR_ORDER]]
    cg.add(var.set_color_order(o[0], o[1], o[2]))
    u = ORDERS[config.get(CONF_UDP_COLOR_ORDER, config[CONF_COLOR_ORDER])]
    cg.add(var.set_udp_color_order(u[0], u[1], u[2]))
    cg.add(var.set_rgbw(config[CONF_RGBW]))
    cg.add(var.set_reset_time(config[CONF_RESET_TIME]))
    cg.add(var.set_refresh_interval(config[CONF_REFRESH_INTERVAL]))

    if CONF_AVERAGE_COLOR in config:
        t = await text_sensor.new_text_sensor(config[CONF_AVERAGE_COLOR])
        cg.add(var.set_average_color_sensor(t))

    v = config[CONF_VIDEO]
    common = config[CONF_AMBILIGHT]
    cg.add(var.set_video_enabled(v[CONF_ENABLED]))
    cg.add(var.set_spi_mode(v[CONF_SPI_MODE]))
    cg.add(var.set_frame_size(v[CONF_FRAME_SIZE]))
    cg.add(var.set_grid(v[CONF_GRID_WIDTH], v[CONF_GRID_HEIGHT]))
    # Convert wire order to RGB channel indices.
    po = ORDERS[v[CONF_PIXEL_ORDER]]
    inv = [0, 0, 0]
    for pos, chan in enumerate(po):
        inv[chan] = pos
    cg.add(var.set_pixel_order(inv[0], inv[1], inv[2]))
    cg.add(var.set_depth(v[CONF_DEPTH]))
    cg.add(var.set_smoothing_ms(common[CONF_SMOOTHING_MS]))
    cg.add(var.set_saturation(common[CONF_SATURATION]))
    cg.add(var.set_video_brightness(common[CONF_BRIGHTNESS]))
    cg.add(var.set_letterbox_detection(v[CONF_LETTERBOX_DETECTION]))
    cg.add(var.set_signal_timeout(v[CONF_SIGNAL_TIMEOUT]))
    cg.add(var.set_log_frames(v[CONF_LOG_FRAMES]))
    cg.add(var.set_inner_mix(v[CONF_INNER_MIX]))
    cg.add(var.set_inner_dim(v[CONF_INNER_DIM]))
    cg.add(var.set_interpolation(common[CONF_INTERPOLATION]))
    cg.add(var.set_video_levels(common[CONF_BLACK_LEVEL], common[CONF_WHITE_LEVEL]))
    wb = common[CONF_WHITE_BALANCE]
    cg.add(var.set_white_balance(wb[CONF_RED], wb[CONF_GREEN], wb[CONF_BLUE]))
    cg.add(var.set_video_gamma(common[CONF_GAMMA_CORRECT]))

    if v[CONF_ENABLED]:
        # Enable SPI slave DMA in the Beken SDK.
        cg.add_platformio_option(
            "custom_options.sys_config#h",
            ["CFG_USE_SPI=1", "CFG_USE_SPI_DMA_SLAVE=1"],
        )
        cg.add_define("HDMI_SYNCBOX_VIDEO")

    if CONF_INPUT_FPS in config:
        s = await sensor.new_sensor(config[CONF_INPUT_FPS])
        cg.add(var.set_input_fps_sensor(s))
    if CONF_HDMI_INPUT in config:
        t = await text_sensor.new_text_sensor(config[CONF_HDMI_INPUT])
        cg.add(var.set_hdmi_input_sensor(t))
    if CONF_HDMI_DROPOUTS in config:
        s = await sensor.new_sensor(config[CONF_HDMI_DROPOUTS])
        cg.add(var.set_hdmi_dropouts_sensor(s))
    if CONF_PROFILES in config:
        conf = config[CONF_PROFILES]
        cg.add_define("HDMI_SYNCBOX_PROFILES")
        profiles = cg.new_Pvariable(conf[CONF_ID])
        await cg.register_component(profiles, conf)
        cg.add(profiles.set_light(await cg.get_variable(conf[CONF_LIGHT])))
        for key, number_id in conf[CONF_SETTINGS].items():
            cg.add(profiles.add_setting(key, await cg.get_variable(number_id)))
        cg.add(profiles.set_initial_name(conf[CONF_INITIAL_NAME]))
        for item in conf[CONF_DEFAULTS]:
            cg.add(profiles.add_default(item[CONF_NAME], item[CONF_EFFECT]))
            for key, value in item[CONF_SETTINGS].items():
                cg.add(profiles.add_default_setting(key, value))
    if CONF_ALEXA in config:
        conf = config[CONF_ALEXA]
        cg.add_define("HDMI_SYNCBOX_ALEXA")
        alexa = cg.new_Pvariable(conf[CONF_ID])
        await cg.register_component(alexa, conf)
        cg.add(alexa.set_light(await cg.get_variable(conf[CONF_LIGHT])))
        cg.add(alexa.set_ambilight_brightness(await cg.get_variable(conf["ambilight_brightness"])))
        cg.add(alexa.set_name(conf[CONF_NAME]))
        if CONF_PROFILES in config:
            cg.add(alexa.set_profiles(profiles))
    if CONF_WEB_UPDATE in config:
        cg.add_define("HDMI_SYNCBOX_WEB_UPDATE")
        cg.add(var.set_update_password(config[CONF_WEB_UPDATE]["password"]))
    if CONF_ESP32_CONSOLE in config:
        c = config[CONF_ESP32_CONSOLE]
        cg.add(var.set_console(c["port"], c["password"]))
    if CONF_HDMI_SIGNAL in config:
        b = await binary_sensor.new_binary_sensor(config[CONF_HDMI_SIGNAL])
        cg.add(var.set_signal_sensor(b))


# The effect enables source selection. The light keeps its saved color for standby.
@register_addressable_effect(
    "hdmi_syncbox_video",
    SyncBoxVideoEffect,
    "Ambilight",
    {
        cv.GenerateID(CONF_HDMI_SYNCBOX_ID): cv.use_id(SyncBox),
    },
)
async def hdmi_syncbox_video_effect_to_code(config, effect_id):
    parent = await cg.get_variable(config[CONF_HDMI_SYNCBOX_ID])
    effect = cg.new_Pvariable(effect_id, config[CONF_NAME])
    cg.add(effect.set_parent(parent))
    return effect

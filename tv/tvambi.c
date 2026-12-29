/*
 * Screen reading derived from Universal Ambient Light, Copyright (c) 2026 vasmarfas, and its original MTK AIDL server
 * by LorexIQ (https://github.com/vasmarfas/universal-ambient-light/pull/73). Used with permission, noncommercial use only.
 * Keep the three texts in tv/licenze/ with every copy, source or binary.
 *
 * tvambi: legge i colori dei bordi dello schermo e li invia in UDP RAW alla LSC Sync Box.
 * Pacchetto: 3 byte per zona, senza intestazione (firmware vevsvevs, porta 5568).
 * Sul TCL 55C7K va avviato dalla shell ADB, senza root. Sul PC funziona solo con --pattern.
 * Se la TV dichiara la sorgente protetta il programma smette di inviare e attende: non la aggira.
 */
#define _GNU_SOURCE
#include "zones.h"
#include "mappa.h"
#include "ponte.h"
#include "bande.h"
#include "effetti.h"
#include "stelle.h"
#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include <getopt.h>
#include <poll.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define CAP_OK 0
#define CAP_SECURE 2 /* risposta della libreria per HDCP o video protetto */
#define SECURE_RETRY_MS 500
#define GIVE_UP_MS 10000

typedef int (*capture_fn)(int type, int x, int y, int w, int h, int fmt, int ow, int oh,
                          void *dst, int size, unsigned *io_size);

static volatile sig_atomic_t running = 1;
static void on_signal(int s) { (void)s; running = 0; }

static int64_t now_us(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

/* Attende; con --stdin-watch termina quando chi ci ha avviato chiude stdin. */
static void wait_us(int64_t us, int watch) {
    if (us < 0) us = 0;
    struct timespec ts = { us / 1000000, (us % 1000000) * 1000 };
    struct pollfd p = { .fd = 0, .events = POLLIN };
    int r = ppoll(&p, watch ? 1 : 0, &ts, NULL);
    if (r > 0) {
        char b[64];
        if (!(p.revents & POLLIN) || read(0, b, sizeof b) <= 0) running = 0;
    }
}

static capture_fn load_capture(void) {
#ifdef __ANDROID__
    void *lib = dlopen("libthal_display.so", RTLD_NOW);
    if (!lib) { fprintf(stderr, "libthal_display.so: %s\n", dlerror()); return NULL; }
    capture_fn f = (capture_fn)dlsym(lib, "thal_capture_do_capture_window");
    /* La libreria registra ascoltatori binder: senza thread che rispondano la TV può restare
     * con lo schermo nero al cambio di ingresso. Quindi senza thread non si parte. */
    void *ndk = dlopen("libbinder_ndk.so", RTLD_NOW);
    int (*set_max)(uint32_t) = ndk ? (int (*)(uint32_t))dlsym(ndk, "ABinderProcess_setThreadPoolMaxThreadCount") : NULL;
    void (*start)(void) = ndk ? (void (*)(void))dlsym(ndk, "ABinderProcess_startThreadPool") : NULL;
    if (!f || !start) { fprintf(stderr, "funzioni di cattura o binder mancanti\n"); return NULL; }
    if (set_max) set_max(1);
    start();
    int *level = (int *)dlsym(lib, "CAPTURE_LOG_LEVEL");
    if (level) *level = 0x10; /* solo errori */
    return f;
#else
    fprintf(stderr, "sul PC usa --pattern\n");
    return NULL;
#endif
}

#include "misura.h"

/* Lettura finta con i tempi dello schermo a 60 Hz e una stella bianca nell'angolo, solo per le prove sul PC. */
static int fake_capture(int type, int x, int y, int w, int h, int fmt, int ow, int oh, void *dst, int size, unsigned *io) {
    (void)type; (void)x; (void)y; (void)w; (void)h; (void)fmt; (void)ow; (void)oh;
    int64_t t = now_us();
    wait_us(16667 - t % 16667, 0);
    memset(dst, ow == 640 ? 40 : (int)(t / 16667 % 200), (size_t)size);
    for (int j = -7; ow == 640 && j <= 7; j++) memset((uint8_t *)dst + ((STAR_Y + j) * 640 + STAR_X - 7) * 4, 182, 15 * 4);
    *io = (unsigned)size;
    return CAP_OK;
}

/* Immagini di prova: sides = rosso a sinistra, verde in alto, blu a destra, bianco in basso;
 * run = una zona accesa che scorre lungo la striscia, per controllare verso e partenza. */
static void draw_pattern(const char *p, uint8_t *px, int w, int h, const rect_t *z, int n, long frame) {
    memset(px, 0, (size_t)w * h * 4);
    if (!strcmp(p, "sides")) {
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            uint8_t *q = px + (y * w + x) * 4;
            /* i lati verticali vincono negli angoli */
            if (x < w / 4) q[0] = 255;
            else if (x >= w - w / 4) q[2] = 255;
            else if (y < h / 2) q[1] = 255;
            else q[0] = q[1] = q[2] = 255;
        }
    } else if (!strcmp(p, "film")) {
        /* 2,39:1 con bande nere: lati come sides, solo nella parte centrale */
        int bar = h * 128 / 1000;
        for (int y = bar; y < h - bar; y++) for (int x = 0; x < w; x++)
            px[(y * w + x) * 4 + (x < w / 4 ? 0 : x >= w - w / 4 ? 2 : 1)] = 255;
    } else {
        rect_t r = z[frame / 5 % n];
        for (int y = r.y0; y < r.y1; y++) for (int x = r.x0; x < r.x1; x++)
            memset(px + (y * w + x) * 4, 255, 3);
    }
}

/* Registrazione per mettere a punto gli effetti: solo su stdout, niente rete. Ogni immagine: "FAMR", larghezza e
 * altezza (16 bit), tipo (32 bit: 0 piccola, 1 intera, 2 angolo in alto a destra), microsecondi (64 bit), poi RGB. */
/* Un thread a parte scrive: il collegamento adb è lento e un'immagine grande terrebbe ferma la lettura per un secondo. */
#define QUEUE (8 << 20)
#define QUEUE_SMALL (2 << 20) /* spazio riservato alle piccole: se il collegamento non ce la fa si perdono prima le grandi */
static struct {
    pthread_mutex_t lock; pthread_cond_t more;
    uint8_t *b; size_t head, used;
    int closed; long lost_small, lost_big;
} queue = { .lock = PTHREAD_MUTEX_INITIALIZER, .more = PTHREAD_COND_INITIALIZER };

static void queue_put(const void *p, size_t n) { /* con il lock preso e lo spazio già controllato */
    size_t at = (queue.head + queue.used) % QUEUE, a = n < QUEUE - at ? n : QUEUE - at;
    memcpy(queue.b + at, p, a);
    memcpy(queue.b, (const uint8_t *)p + a, n - a);
    queue.used += n;
}

static void *queue_writer(void *arg) {
    (void)arg;
    pthread_mutex_lock(&queue.lock);
    for (;;) {
        while (!queue.used && !queue.closed) pthread_cond_wait(&queue.more, &queue.lock);
        if (!queue.used) break;
        size_t n = queue.used < QUEUE - queue.head ? queue.used : QUEUE - queue.head;
        if (n > 65536) n = 65536;
        pthread_mutex_unlock(&queue.lock);
        ssize_t w = write(1, queue.b + queue.head, n);
        pthread_mutex_lock(&queue.lock);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) { queue.used = 0; running = 0; break; }
        queue.head = (queue.head + (size_t)w) % QUEUE;
        queue.used -= (size_t)w;
    }
    pthread_mutex_unlock(&queue.lock);
    return NULL;
}

static void write_shot(int kind, const uint8_t *px, int w, int h, int64_t t) {
    static uint8_t rgb[640 * 360 * 3];
    struct { char m[4]; uint16_t w, h; uint32_t kind, zero; int64_t t; } head = { "", (uint16_t)w, (uint16_t)h, (uint32_t)kind, 0, t };
    size_t n = (size_t)(w * h) * 3;
    memcpy(head.m, "FAMR", 4);
    for (int i = 0; i < w * h; i++) memcpy(rgb + i * 3, px + i * 4, 3);
    pthread_mutex_lock(&queue.lock);
    if (queue.used + n + sizeof head > (size_t)(kind ? QUEUE - QUEUE_SMALL : QUEUE)) { if (kind) queue.lost_big++; else queue.lost_small++; }
    else { queue_put(&head, sizeof head); queue_put(rgb, n); pthread_cond_signal(&queue.more); }
    pthread_mutex_unlock(&queue.lock);
}

/* Scrive ogni immagine piccola e, ogni every_ms, le due grandi. Se la sorgente e' protetta non registra nulla. */
static int record(capture_fn cap, const char *pattern, int w, int h, int fps, int seconds, int every_ms, int watch,
                  const bridge_t *src) {
    enum { SW = 640, SH = 360 };
    static uint8_t px[SW * SH * 4];
    int64_t start = now_us(), next = start, big = start, check = 0;
    int on = 0, told = -1;
    pthread_t th;
    if (!(queue.b = malloc(QUEUE)) || pthread_create(&th, NULL, queue_writer, NULL) != 0) { perror("registrazione"); return 1; }
    while (running && (!seconds || now_us() - start < (int64_t)seconds * 1000000)) {
        int64_t t = now_us();
        if (t >= check) { on = bridge_source_ok(src); check = t + 1000000; }
        int state = on ? 1 : 0;
        for (int kind = 0; on && kind < 3; kind++) {
            if (kind == 1) { if (now_us() < big) break; big = now_us() + (int64_t)every_ms * 1000; }
            int ow = kind ? SW : w, oh = kind ? SH : h, r = CAP_OK;
            unsigned size = (unsigned)(ow * oh * 4);
            if (pattern && !strcmp(pattern, "protetta")) r = CAP_SECURE;
            else if (pattern) memset(px, 60 * (kind + 1), size);
            else if (kind == 2) r = cap(2, 1280, 0, 640, 360, 0, ow, oh, px, (int)size, &size);
            else r = cap(2, 0, 0, 1920, 1080, 0, ow, oh, px, (int)size, &size);
            if (r != CAP_OK || size != (unsigned)(ow * oh * 4)) { state = r == CAP_SECURE ? 2 : 3; break; }
            write_shot(kind, px, ow, oh, now_us());
        }
        if (state != told) {
            static const char *const msg[] = { "altro ingresso: non registro", "registro", "sorgente protetta: non registro", "immagine non disponibile" };
            fprintf(stderr, "%s\n", msg[told = state]);
        }
        next += state == 1 ? 1000000 / fps : 500000;
        t = now_us();
        if (next < t) next = t;
        wait_us(next - t, watch);
    }
    pthread_mutex_lock(&queue.lock);
    queue.closed = 1;
    pthread_cond_signal(&queue.more);
    pthread_mutex_unlock(&queue.lock);
    pthread_join(th, NULL);
    fprintf(stderr, "collegamento lento: perse %ld piccole e %ld grandi\n", queue.lost_small, queue.lost_big);
    return 0;
}

/* Le stelle si leggono in un thread a parte. Misurato sulla TV il 28/12/2026: ogni lettura è agganciata allo schermo;
 * in serie quelle delle stelle tolgono circa 4 fotogrammi al secondo ai colori, in parallelo circa 2. */
typedef struct {
    capture_fn cap;
    int64_t start;
    atomic_int want;   /* 1 = leggere; a 0 si dimentica lo stato */
    atomic_int mode;   /* POL_... per l'effetto */
    bridge_t src;      /* ingresso dei giochi, come in ActiveSrc; .src 0 = qualsiasi */
    atomic_int game;   /* 1 = sullo schermo c'è quell'ingresso */
    atomic_long n, us; /* letture e tempo, per il log */
} star_thread_t;

static void *star_loop(void *arg) {
    static const int mode[] = { POL_FREE, POL_CHASE, POL_FREE, POL_SEARCH };
    static const char *const name[] = { "libero", "inseguito", "in uscita, stelle lampeggianti", "cercato" };
    static uint8_t corner[640 * 360 * 4];
    star_thread_t *s = arg;
    stars_t st = {0};
    int odd = 0, game = -1;
    int64_t check = 0;
    while (running) {
        if (now_us() >= check) {
            /* se lo stato non si legge vale "altro ingresso": effetti spenti */
            int g = bridge_source_ok(&s->src);
            if (s->src.src && g != game) fprintf(stderr, g ? "ingresso dei giochi: effetti possibili\n" : "altro ingresso: effetti spenti\n");
            game = g;
            atomic_store(&s->game, g);
            check = now_us() + 1000000;
        }
        if (!game || !atomic_load(&s->want)) {
            if (st.on || st.sure || st.steady) memset(&st, 0, sizeof st);
            atomic_store(&s->mode, POL_FREE);
            wait_us(100000, 0);
            continue;
        }
        unsigned size = sizeof corner;
        int64_t t = now_us();
        int r = s->cap(2, 1280, 0, 640, 360, 0, 640, 360, corner, (int)sizeof corner, &size), was = st.on;
        int64_t done = now_us();
        atomic_fetch_add(&s->n, 1);
        atomic_fetch_add(&s->us, (long)(done - t));
        if (r == CAP_OK && size == sizeof corner && atomic_load(&s->want)) {
            atomic_store(&s->mode, mode[stars_track(&st, corner, 640, done)]);
            if (st.on != was) {
                int c[3];
                spot(corner, 640, STAR_X, STAR_Y, 4, c);
                fprintf(stderr, "polizia: %s, stelle %d, prima stella %d/%d/%d, %lld s dall'avvio\n",
                        name[st.on], st.count, c[0], c[1], c[2], (long long)((done - s->start) / 1000000));
            }
        }
        /* da liberi basta una lettura al secondo; poi intervalli alternati, per non andare a tempo con il lampeggio */
        int64_t every = st.on || st.sure || st.steady ? ((odd ^= 1) ? 300000 : 400000) : 1000000;
        wait_us(every - (now_us() - t), 0);
    }
    return NULL;
}

/* Conta le immagini diverse sia dalla precedente sia dalla successiva, che invece si somigliano: letture sbagliate. */
typedef struct { uint8_t old[2][48]; int have; } odd_t;

static int odd_frame(odd_t *o, const uint8_t *px, int w, int h) {
    uint8_t now[48];
    shot_small(px, w, h, now);
    int odd = o->have >= 2 && bench_far(o->old[1], o->old[0]) > 20 && bench_far(o->old[1], now) > 20 && bench_far(o->old[0], now) < 8;
    memcpy(o->old[0], o->old[1], 48);
    memcpy(o->old[1], now, 48);
    if (o->have < 2) o->have++;
    return odd;
}

/* Zone calcolate sulla sola parte attiva dell'immagine, tolte le bande nere. */
static int active_zones(const map_t *m, const layout_t *l, int w, int h, int cx, int cy, rect_t *z) {
    int aw = w - 2 * cx, ah = h - 2 * cy;
    int n = m->n ? map_zones(m, aw, ah, l->depth, z) : build_zones(l, aw, ah, z);
    for (int i = 0; i < n; i++) { z[i].x0 += cx; z[i].x1 += cx; z[i].y0 += cy; z[i].y1 += cy; }
    return n;
}

static void usage(void) {
    fputs("uso: tvambi --host IP [opzioni]\n"
          "  --port N (5568)  --fps N (60)  --size LxA (64x36)  --depth % (12)\n"
          "  --zones SX,ALTO,DX,BASSO (7,14,7,0)  --corner bl|tl|tr|br (bl)  --dir cw|ccw (cw)\n"
          "  --order BRG  --map FILE  --map-box (segue quella della box)  --map-every S (5)\n"
          "  --map-port N (80)  --gamma 1 (0.3-1, più basso = ombre più chiare)  --black 2\n"
          "  --bars (ignora le bande nere dei film)\n"
          "  --bridge-port N (accetta i colori dell'app Fire Stick)  --bridge-src N (12 = HDMI3, 0 = qualsiasi)\n"
          "  --fx lampi,polizia (effetti per i giochi)  --fx-strength % (70)  --fx-demo esplosione|lampo|polizia|ricerca\n"
          "  --fx-src N (effetti solo con questo ingresso: 10 = HDMI1, 11 = HDMI2; 0 = qualsiasi)\n"
          "  --record MS (registra su stdout invece di inviare: immagini piccole, piu' due grandi ogni MS)\n"
          "  --bench 1|2 (misura solo la lettura dello schermo; --seconds per ogni prova, 4)\n"
          "  --seconds N (0 = continuo)  --stdin-watch  --pattern sides|run\n"
          "  corner e dir si intendono guardando lo schermo da davanti\n", stderr);
}

static int run(int argc, char **argv) {
    layout_t l = { 7, 14, 7, 0, CORNER_BL, 0, 12, {2, 0, 1} };
    const char *host = NULL, *pattern = NULL;
    map_t map = {0};
    static map_feed_t feed;
    const char *map_file = NULL;
    int map_port = 80, map_every = 5, map_box = 0;
    float gamma = 1.f, black = 2.f;
    static bridge_t br = { .sock = -1, .src = 12, .info = "/sys/devices/platform/mtk_srccap0/mtk_dbg/hdmirx/HDMI_INFO" };
    int br_port = 0, br_on = 0, use_bars = 0, cut_v = 0, cut_h = 0;
    static bars_t bars;
    static fx_t fx = { .strength = .7f };
    const char *demo = NULL;
    static star_thread_t stars;
    static odd_t odd;
    long wrong = 0;
    int fx_use = 0, fx_src = 0; /* effetti scelti; fx.use = quelli attivi adesso */
    int rec = 0, bm = 0;
    unsigned seen = 0, tuned = 0;
    int port = 5568, fps = 60, w = 64, h = 36, seconds = 0, watch = 0, c, bad = 0;
    static const struct option o[] = {
        {"host",1,0,'H'},{"port",1,0,'p'},{"fps",1,0,'f'},{"size",1,0,'s'},{"depth",1,0,'d'},
        {"zones",1,0,'z'},{"corner",1,0,'c'},{"dir",1,0,'r'},{"order",1,0,'o'},{"seconds",1,0,'t'},
        {"stdin-watch",0,0,'w'},{"pattern",1,0,'P'},{"map",1,0,'m'},{"map-box",0,0,'u'},
        {"map-every",1,0,'e'},{"gamma",1,0,'g'},{"bars",0,0,'n'},{"bridge-port",1,0,'B'},{"bridge-src",1,0,'S'},{"bridge-info",1,0,'I'},
        {"black",1,0,'b'},{"map-port",1,0,'q'},
        {"fx",1,0,'x'},{"fx-strength",1,0,'X'},{"fx-src",1,0,'G'},{"fx-demo",1,0,'D'},{"record",1,0,'R'},{"bench",1,0,'M'},{0,0,0,0}};
    while ((c = getopt_long(argc, argv, "", o, NULL)) != -1) switch (c) {
        case 'H': host = optarg; break;
        case 'p': port = atoi(optarg); break;
        case 'f': fps = atoi(optarg); break;
        case 's': bad |= sscanf(optarg, "%dx%d", &w, &h) != 2; break;
        case 'd': l.depth = atoi(optarg); break;
        case 'z': bad |= sscanf(optarg, "%d,%d,%d,%d", &l.left, &l.top, &l.right, &l.bottom) != 4; break;
        case 'c': l.corner = !strcmp(optarg,"bl") ? CORNER_BL : !strcmp(optarg,"tl") ? CORNER_TL :
                             !strcmp(optarg,"tr") ? CORNER_TR : !strcmp(optarg,"br") ? CORNER_BR : -1; break;
        case 'r': l.ccw = !strcmp(optarg, "ccw"); bad |= !l.ccw && strcmp(optarg, "cw"); break;
        case 'o': bad |= parse_order(optarg, l.order) != 0; break;
        case 't': seconds = atoi(optarg); break;
        case 'w': watch = 1; break;
        case 'm': map_file = optarg; break;
        case 'u': map_box = 1; break;
        case 'e': map_every = atoi(optarg); break;
        case 'n': use_bars = 1; break;
        case 'B': br_port = atoi(optarg); bad |= br_port < 1 || br_port > 65535; break;
        case 'S': br.src = atoi(optarg); break;
        case 'I': br.info = optarg; break;
        case 'g': gamma = (float)atof(optarg); break;
        case 'b': bad |= sscanf(optarg, "%f", &black) != 1; break;
        case 'q': map_port = atoi(optarg); break;
        case 'x':
            for (char *q = strtok(optarg, ","); q; q = strtok(NULL, ","))
                if (!strcmp(q, "lampi")) fx_use |= FX_USE_PULSE;
                else if (!strcmp(q, "polizia")) fx_use |= FX_USE_POLICE;
                else bad = 1;
            break;
        case 'X': fx.strength = (float)atoi(optarg) / 100.f; bad |= !(fx.strength > 0.f && fx.strength <= 1.f); break;
        case 'G': fx_src = atoi(optarg); bad |= fx_src < 0; break;
        case 'D': demo = optarg; bad |= strcmp(demo, "esplosione") && strcmp(demo, "lampo") && strcmp(demo, "polizia") && strcmp(demo, "ricerca"); break;
        case 'M': bm = atoi(optarg); bad |= bm < 1 || bm > 2; break;
        case 'R': rec = atoi(optarg); bad |= rec < 200; break;
        case 'P': pattern = optarg; bad |= strcmp(optarg, "sides") && strcmp(optarg, "run") && strcmp(optarg, "protetta") && strcmp(optarg, "film") && strcmp(optarg, "finta"); break;
        default: bad = 1;
    }
    if (!(gamma >= .3f && gamma <= 1.f) || !(black >= 0.f && black <= 40.f)) bad = 1;
    if (map_every < 1 || map_port < 1 || map_port > 65535) bad = 1;
    if (map_file && load_map_file(map_file, &map) != 0) { fprintf(stderr, "mappa non valida: %s\n", map_file); return 2; }
    int total = 0;
    int side[4] = { l.left, l.top, l.right, l.bottom };
    for (int i = 0; i < 4; i++) { if (side[i] < 0 || side[i] > MAX_ZONES) bad = 1; else total += side[i]; }
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons((uint16_t)port) };
    if (bad || optind != argc || (!rec && !bm && (!host || inet_pton(AF_INET, host, &to.sin_addr) != 1)) || l.corner < 0 ||
        port < 1 || port > 65535 || fps < 1 || fps > 60 || w < 16 || h < 9 || w > 640 || h > 360 ||
        (w & 1) || (h & 1) || l.depth < 1 || l.depth > 50 || total < 1 || total > MAX_ZONES || seconds < 0) {
        usage();
        return 2;
    }
    if (bm) {
        capture_fn bc = pattern ? fake_capture : load_capture();
        return bc ? bench(bc, bm, seconds ? seconds : 4) : 1;
    }
    if (rec) {
        capture_fn rc = pattern ? NULL : load_capture();
        return pattern || rc ? record(rc, pattern, w, h, fps, seconds, rec, watch, &br) : 1;
    }
    if (demo) fx_use |= FX_USE_PULSE | FX_USE_POLICE;
    rect_t z[MAX_ZONES];
    /* con una mappa, corner e dir non contano: l'ordine e' gia' quello della striscia */
    int n = map.n ? map_zones(&map, w, h, l.depth, z) : build_zones(&l, w, h, z);
    if (map_box) {
        pthread_t th;
        feed.addr = to; feed.addr.sin_port = htons((uint16_t)map_port);
        feed.every = map_every;
        pthread_mutex_init(&feed.lock, NULL);
        if (pthread_create(&th, NULL, map_thread, &feed) != 0) { perror("thread mappa"); return 1; }
        pthread_detach(th);
    }
    uint8_t packet[MAX_ZONES * 3], *px = malloc((size_t)w * h * 4);
    int sock = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (!px || sock < 0) { perror("avvio"); return 1; }
    if (br_port && bridge_open(&br, br_port) != 0) { perror("porta del ponte"); return 1; }
    capture_fn cap = NULL;
    if (pattern && !strcmp(pattern, "finta")) { cap = fake_capture; pattern = NULL; }
    else if (!pattern && !(cap = load_capture())) return 1;

    fprintf(stderr, "invio %d zone (%d byte) a %s:%d, %d fps\n", n, n * 3, host, port, fps);
    int64_t period = 1000000 / fps, start = now_us(), next = start, stat = start, last_ok = start, cap_us = 0;
    if (cap) {
        pthread_t th;
        stars.cap = cap; stars.start = start;
        stars.src.src = fx_src; stars.src.info = br.info;
        if (pthread_create(&th, NULL, star_loop, &stars) != 0) { perror("thread stelle"); return 1; }
        pthread_detach(th);
    }
    long frame = 0, sent = 0, lost = 0, errors = 0, got = 0;
    int secure = 0;
    while (running) {
        int64_t t = now_us();
        if (seconds && t - start >= (int64_t)seconds * 1000000) break;
        if (map_box && pthread_mutex_trylock(&feed.lock) == 0) {
            if (feed.version != seen) {
                seen = feed.version;
                map = feed.map;
                n = active_zones(&map, &l, w, h, cut_h, cut_v, z);
                fprintf(stderr, "mappa della box applicata: %d zone\n", n);
            }
            if (feed.tune_version != tuned) {
                tuned = feed.tune_version;
                gamma = feed.tune.gamma;
                if (!demo) {
                    fx_use = (feed.tune.flashes ? FX_USE_PULSE : 0) | (feed.tune.police ? FX_USE_POLICE : 0);
                    fx.strength = (float)feed.tune.strength / 100.f;
                }
                fprintf(stderr, "profilo della box: gamma %.2f, lampi %d, polizia %d, intensita' %d%%\n",
                        (double)gamma, feed.tune.flashes, feed.tune.police, feed.tune.strength);
            }
            pthread_mutex_unlock(&feed.lock);
        }
        int r = CAP_OK;
        unsigned size = (unsigned)(w * h * 4);
        if (pattern && !strcmp(pattern, "protetta")) r = CAP_SECURE; /* solo per le prove */
        else if (pattern) draw_pattern(pattern, px, w, h, z, n, frame);
        else r = cap(2, 0, 0, 1920, 1080, 0, w, h, px, w * h * 4, &size);
        frame++;
        int64_t done = now_us();
        if (r == CAP_SECURE) {
            if (!secure) fprintf(stderr, "sorgente protetta: invio sospeso\n");
            secure = 1; last_ok = done;
            fx_reset(&fx);
            atomic_store(&stars.want, 0);
            odd.have = 0;
            if (br.sock < 0) wait_us(SECURE_RETRY_MS * 1000, watch);
            else {
                /* fino al prossimo controllo della TV, inoltra i colori dell'app se l'ingresso e' il suo */
                int src_ok = bridge_source_ok(&br), used = 0;
                int64_t end = done + SECURE_RETRY_MS * 1000LL;
                for (int64_t now = done; running && now < end; now = now_us()) {
                    if (bridge_poll(&br, now) && src_ok) {
                        rect_t bz[MAX_ZONES];
                        int bn = map.n ? map_zones(&map, br.w, br.h, l.depth, bz) : build_zones(&l, br.w, br.h, bz);
                        sample_zones(br.px, br.w, bz, bn, l.order, gamma, black, packet);
                        if (sendto(sock, packet, (size_t)bn * 3, 0, (struct sockaddr *)&to, sizeof to) == bn * 3) sent++; else lost++;
                        used = 1;
                    }
                    wait_us(period, watch);
                }
                if (used != br_on) { br_on = used; fprintf(stderr, used ? "colori dalla Fire Stick\n" : "nessun colore dalla Fire Stick\n"); }
            }
            next = now_us();
            continue;
        }
        if (r != CAP_OK || size != (unsigned)(w * h * 4)) {
            errors++;
            if (done - last_ok > GIVE_UP_MS * 1000LL) { fprintf(stderr, "nessuna immagine da 10 s (codice %d)\n", r); return 1; }
        } else {
            if (secure) fprintf(stderr, "sorgente di nuovo leggibile\n");
            secure = 0; br_on = 0; last_ok = done; got++; cap_us += done - t;
            if (use_bars) {
                bars_track(&bars, px, w, h, done);
                int cv = bar_cut(&bars.v), ch = bar_cut(&bars.h);
                if (cv != cut_v || ch != cut_h) {
                    cut_v = cv; cut_h = ch;
                    n = active_zones(&map, &l, w, h, cut_h, cut_v, z);
                    fprintf(stderr, "bande nere: %d%% sopra e sotto, %d%% ai lati\n", cv * 100 / h, ch * 100 / w);
                }
            }
            sample_zones(px, w, z, n, l.order, gamma, black, packet);
            int use = !cap || demo || atomic_load(&stars.game) ? fx_use : 0;
            if (fx.use && !use) fx_reset(&fx);
            fx.use = use;
            atomic_store(&stars.want, cap && !demo && (use & FX_USE_POLICE));
            if (!demo) fx.police = atomic_load(&stars.mode);
            if (fx.use) {
                int e = demo ? FX_NONE : fx_look(&fx, px, w, h, done);
                if (e) fprintf(stderr, "effetto: %s, schiarito %.0f%%, scurito %.0f%%, RGB %.0f/%.0f/%.0f, %lld s dall'avvio\n",
                               e == FX_BLAST ? "esplosione" : FX_SHOW_FLASH ? "lampo" : "lampo (non mostrato)", (double)fx.up * 100, (double)fx.down * 100,
                               (double)fx.mean[0], (double)fx.mean[1], (double)fx.mean[2], (long long)((done - start) / 1000000));
                if (demo) {
                    int blast = !strcmp(demo, "esplosione");
                    fx.police = !strcmp(demo, "polizia") ? POL_CHASE : !strcmp(demo, "ricerca") ? POL_SEARCH : POL_FREE;
                    if (!fx.police && done - fx.hit > 3000000) {
                        static const float col[2][3] = { { 215, 230, 255 }, { 255, 120, 25 } };
                        memcpy(fx.color, col[blast], sizeof fx.color);
                        fx.cx = fx.cy = .5f; fx.wide = 1.f; fx.hit = done;
                    }
                }
                fx_apply(&fx, packet, z, n, l.order, w, h, done);
            }
            /* socket non bloccante: se la rete è ferma si scarta, non si accumula ritardo */
            if (sendto(sock, packet, (size_t)n * 3, 0, (struct sockaddr *)&to, sizeof to) == n * 3) sent++; else lost++;
            wrong += odd_frame(&odd, px, w, h);
        }
        done = now_us();
        if (done - stat >= 5000000) {
            fprintf(stderr, "fps %.1f, cattura %.1f ms, scartati %ld, errori %ld, immagini sbagliate %ld\n", got * 1e6 / (double)(done - stat),
                    got ? cap_us / 1000.0 / (double)got : 0.0, lost, errors, wrong);
            long sn = atomic_exchange(&stars.n, 0), su = atomic_exchange(&stars.us, 0);
            if (sn) fprintf(stderr, "stelle: %ld letture, %.1f ms l'una\n", sn, (double)su / 1000.0 / (double)sn);
            stat = done; got = 0; cap_us = 0;
        }
        next += period;
        if (next < done - period) next = done; /* in ritardo: non recuperare a raffica */
        wait_us(next - done, watch);
    }
    fprintf(stderr, "fine: inviati %ld, scartati %ld, errori %ld\n", sent, lost, errors);
    return 0;
}

int main(int argc, char **argv) {
    struct sigaction sa = { .sa_handler = on_signal };
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    int rc = run(argc, argv);
    /* Niente dlclose né distruttori: quelli della libreria del produttore a volte liberano due
     * volte la stessa memoria (SIGABRT in __cxa_finalize, visto il 27/12). Il kernel chiude tutto. */
    fflush(NULL);
    _exit(rc);
}

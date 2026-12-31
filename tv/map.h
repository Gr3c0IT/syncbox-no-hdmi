/* Mappa delle zone: {"rev":"..","zones":28,"points":[[x,y],...]}, un punto sul bordo per zona, in ordine di
 * striscia, x e y da 0 a 1, origine in alto a sinistra vista di fronte. Da un file o dalla box: /map.json, e
 * /map/rev che risponde solo la revisione. */
#ifndef MAPPA_H
#define MAPPA_H
#include "zones.h"
#include <arpa/inet.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

typedef struct { int n; float x[MAX_ZONES], y[MAX_ZONES]; } map_t;

static const char *skip_ws(const char *p) { while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++; return p; }

/* Accetta solo una mappa completa e con valori validi; altrimenti -1 e *m non va usata. */
static int parse_map(const char *s, map_t *m) {
    const char *p = strstr(s, "\"points\"");
    m->n = 0;
    if (!p) return -1;
    p = skip_ws(p + 8);
    if (*p++ != ':') return -1;
    p = skip_ws(p);
    if (*p++ != '[') return -1;
    for (;;) {
        float v[2];
        p = skip_ws(p);
        if (*p++ != '[') return -1;
        for (int i = 0; i < 2; i++) {
            char *e;
            v[i] = strtof(p, &e);
            if (e == p || !(v[i] >= 0.f && v[i] <= 1.f)) return -1;
            p = skip_ws(e);
            if (*p++ != (i ? ']' : ',')) return -1;
        }
        if (m->n >= MAX_ZONES) return -1;
        m->x[m->n] = v[0]; m->y[m->n++] = v[1];
        p = skip_ws(p);
        if (*p == ']') return 0;
        if (*p++ != ',') return -1;
    }
}

/* Per ogni punto una finestra verso l'interno: lunga quanto la distanza media dai punti vicini,
 * profonda depth% del lato, spostata per restare nello schermo. */
static int map_zones(const map_t *m, int w, int h, int depth, rect_t *out) {
    for (int i = 0; i < m->n; i++) {
        float x = m->x[i], y = m->y[i], sum = 0;
        int c = 0;
        for (int k = i - 1; k <= i + 1; k += 2)
            if (k >= 0 && k < m->n) { sum += hypotf((m->x[k] - x) * 16, (m->y[k] - y) * 9); c++; }
        float len = c ? sum / (float)c : 2.f;
        if (len > 4.f) len = 4.f;
        float dl = x, dr = 1 - x, dt = y, db = 1 - y;
        int vertical = fminf(dl, dr) * 16 < fminf(dt, db) * 9 || (fminf(dl, dr) == 0 && fminf(dt, db) > 0);
        int dx = (int)(vertical ? (float)(w * depth) / 100 : len / 16 * (float)w + .5f);
        int dy = (int)(vertical ? len / 9 * (float)h + .5f : (float)(h * depth) / 100);
        dx = dx < 1 ? 1 : dx > w ? w : dx;
        dy = dy < 1 ? 1 : dy > h ? h : dy;
        int px = (int)floorf(x * (float)w - (float)dx / 2 + .5f), py = (int)floorf(y * (float)h - (float)dy / 2 + .5f);
        px = px < 0 ? 0 : px > w - dx ? w - dx : px;
        py = py < 0 ? 0 : py > h - dy ? h - dy : py;
        out[i] = mk(px, py, px + dx, py + dy);
    }
    return m->n;
}

static int load_map_file(const char *path, map_t *m) {
    static char b[32768];
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    size_t n = fread(b, 1, sizeof b - 1, f);
    fclose(f);
    b[n] = 0;
    return parse_map(b, m);
}

/* GET breve, con attese limitate. Ritorna il corpo solo con risposta 200. */
static const char *http_get(const struct sockaddr_in *to, const char *path) {
    static char b[32768];
    size_t n = 0;
    struct timeval tv = { 3, 0 };
    char ip[INET_ADDRSTRLEN], req[256];
    const char *body = NULL;
    int s = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (s < 0) return NULL;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    inet_ntop(AF_INET, &to->sin_addr, ip, sizeof ip);
    int l = snprintf(req, sizeof req, "GET %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n", path, ip);
    if (connect(s, (const struct sockaddr *)to, sizeof *to) == 0 && send(s, req, (size_t)l, MSG_NOSIGNAL) == l) {
        time_t end = time(NULL) + 6;
        ssize_t r;
        while (n < sizeof b - 1 && time(NULL) < end && (r = recv(s, b + n, sizeof b - 1 - n, 0)) > 0) n += (size_t)r;
        b[n] = 0;
        if (n > 12 && !strncmp(b, "HTTP/1.", 7) && !strncmp(b + 8, " 200", 4)) body = strstr(b, "\r\n\r\n");
    }
    close(s);
    return body ? body + 4 : NULL;
}

/* Scelte del profilo attivo sulla box: {"rev":"..","gamma":0.50,"lampi":false,"polizia":false,"intensita":70} */
typedef struct { float gamma; int flashes, police, strength; } tune_t;

static const char *json_value(const char *s, const char *key) {
    char k[32];
    snprintf(k, sizeof k, "\"%s\"", key);
    const char *p = strstr(s, k);
    if (!p) return NULL;
    p = skip_ws(p + strlen(k));
    return *p == ':' ? skip_ws(p + 1) : NULL;
}

static int json_bool(const char *s, const char *key, int *v) {
    const char *p = json_value(s, key);
    if (!p || (strncmp(p, "true", 4) && strncmp(p, "false", 5))) return -1;
    *v = *p == 't';
    return 0;
}

/* Tutti e quattro i valori validi, altrimenti -1 e *t non va usata. */
static int parse_tune(const char *s, tune_t *t) {
    const char *g = json_value(s, "gamma"), *i = json_value(s, "intensita");
    char *e;
    if (!g || !i || json_bool(s, "lampi", &t->flashes) || json_bool(s, "polizia", &t->police)) return -1;
    t->gamma = strtof(g, &e);
    if (e == g || !(t->gamma >= .3f && t->gamma <= 1.f)) return -1;
    t->strength = (int)strtol(i, &e, 10);
    return e == i || t->strength < 10 || t->strength > 100 ? -1 : 0;
}

/* Un thread a parte segue la mappa della box: una box lenta non deve fermare i colori. */
typedef struct {
    struct sockaddr_in addr; int every;
    pthread_mutex_t lock; map_t map; unsigned version;
    tune_t tune; unsigned tune_version; /* 0 = la box non l'ha mai data */
} map_feed_t;

static void *map_thread(void *arg) {
    map_feed_t *f = arg;
    static map_t m;
    char have[64] = "", rev[64];
    int warned = 0;
    for (;;) {
        const char *b = http_get(&f->addr, "/map/rev");
        snprintf(rev, sizeof rev, "%s", b ? skip_ws(b) : "");
        rev[strcspn(rev, " \r\n\t")] = 0;
        if (*rev && strcmp(rev, have) && (b = http_get(&f->addr, "/map.json")) && parse_map(b, &m) == 0) {
            pthread_mutex_lock(&f->lock);
            f->map = m; f->version++;
            pthread_mutex_unlock(&f->lock);
            strcpy(have, rev);
        }
        int bad = !*rev || strcmp(rev, have);
        if (bad && !warned) fprintf(stderr, "mappa della box non disponibile o non valida: tengo quella attuale\n");
        warned = bad;
        tune_t t;
        if ((b = http_get(&f->addr, "/tv.json")) && parse_tune(b, &t) == 0 &&
            (!f->tune_version || t.gamma != f->tune.gamma || t.flashes != f->tune.flashes ||
             t.police != f->tune.police || t.strength != f->tune.strength)) {
            pthread_mutex_lock(&f->lock);
            f->tune = t; f->tune_version++;
            pthread_mutex_unlock(&f->lock);
        }
        sleep((unsigned)f->every);
    }
    return NULL;
}
#endif

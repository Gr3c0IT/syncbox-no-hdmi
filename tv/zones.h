/* Geometria delle zone LED e calcolo dei colori. Nessuna dipendenza da Android. */
#ifndef ZONES_H
#define ZONES_H
#include <math.h>
#include <stdint.h>
#include <string.h>

#define MAX_ZONES 400
enum { CORNER_BL, CORNER_TL, CORNER_TR, CORNER_BR }; /* ordine orario */

typedef struct { int x0, y0, x1, y1; } rect_t; /* x1 e y1 esclusi */
typedef struct {
    int left, top, right, bottom; /* zone per lato */
    int corner, ccw;              /* angolo di partenza, verso antiorario */
    int depth;                    /* profondità campionata, % del lato */
    int order[3];                 /* per ogni byte in uscita: 0=R 1=G 2=B */
} layout_t;

static int span(int i, int n, int size) { return (int)((long)i * size / n); }

static rect_t mk(int x0, int y0, int x1, int y1) {
    if (x1 <= x0) x1 = x0 + 1;
    if (y1 <= y0) y1 = y0 + 1;
    rect_t r = { x0, y0, x1, y1 };
    return r;
}

/* Rettangoli nell'ordine in cui la striscia incontra le zone. Ritorna il numero di zone. */
static int build_zones(const layout_t *l, int w, int h, rect_t *out) {
    int dx = w * l->depth / 100, dy = h * l->depth / 100, n = 0;
    if (dx < 1) dx = 1;
    if (dy < 1) dy = 1;
    for (int s = 0; s < 4; s++) {
        int side = (l->corner + s) % 4; /* 0 sinistra, 1 alto, 2 destra, 3 basso */
        int c = side == 0 ? l->left : side == 1 ? l->top : side == 2 ? l->right : l->bottom;
        for (int i = 0; i < c; i++) {
            int a = span(i, c, side % 2 ? w : h), b = span(i + 1, c, side % 2 ? w : h);
            if (side == 0) out[n++] = mk(0, h - b, dx, h - a);
            if (side == 1) out[n++] = mk(a, 0, b, dy);
            if (side == 2) out[n++] = mk(w - dx, a, w, b);
            if (side == 3) out[n++] = mk(w - b, h - dy, w - a, h);
        }
    }
    if (l->ccw)
        for (int i = 0; i < n / 2; i++) { rect_t t = out[i]; out[i] = out[n-1-i]; out[n-1-i] = t; }
    return n;
}

/* Schiarisce le ombre: guadagno unico per i tre canali, ricavato dal piu' forte, quindi la tinta non
 * cambia e 255 resta 255. Fino a `black` resta spento, poi sale gradualmente fino a 3 volte `black`. */
static float lift_gain(float m, float gamma, float black) {
    if (gamma >= 1.f) return 1.f;
    if (m <= black || m <= 0.f) return 0.f;
    float g = powf(m / 255.f, gamma) * 255.f / m, r = black > 0.f ? (m - black) / (2.f * black) : 1.f;
    return r < 1.f ? g * r : g;
}

/* Media per zona di un'immagine RGBA, scritta nell'ordine colore richiesto. */
static void sample_zones(const uint8_t *rgba, int w, const rect_t *z, int n,
                         const int order[3], float gamma, float black, uint8_t *out) {
    for (int i = 0; i < n; i++) {
        uint32_t sum[3] = {0, 0, 0}, cnt = 0;
        for (int y = z[i].y0; y < z[i].y1; y++)
            for (int x = z[i].x0; x < z[i].x1; x++, cnt++)
                for (int c = 0; c < 3; c++) sum[c] += rgba[(y * w + x) * 4 + c];
        uint32_t top = sum[0] > sum[1] ? sum[0] : sum[1];
        if (sum[2] > top) top = sum[2];
        float g = lift_gain((float)top / (float)cnt, gamma, black) / (float)cnt;
        for (int k = 0; k < 3; k++) {
            float v = (float)sum[order[k]] * g + .5f;
            out[i * 3 + k] = v >= 255.f ? 255 : (uint8_t)v;
        }
    }
}

static int parse_order(const char *s, int order[3]) {
    int seen = 0;
    if (strlen(s) != 3) return -1;
    for (int i = 0; i < 3; i++) {
        static const char rgb[] = "RGB";
        const char *p = strchr(rgb, s[i] & ~0x20);
        if (!p || !*p) return -1;
        order[i] = (int)(p - rgb);
    }
    for (int i = 0; i < 3; i++) seen |= 1 << order[i];
    return seen == 7 ? 0 : -1;
}
#endif

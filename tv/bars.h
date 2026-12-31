/* Bande nere dei film: trova la parte attiva dell'immagine, così le zone leggono il bordo del film.
 * Stessa logica in firestick/src/tv/fam/stick/Bars.java: cambiarle insieme.
 *
 * Una riga è di banda se quasi tutti i suoi punti sono scuri e uniformi: il nero di alcuni canali arriva a 17-47 su 255
 * (misurato con Rakuten TV sul TCL), quindi il livello si ricava dalla riga più esterna. Loghi e scritte si tollerano.
 * Il taglio cambia solo con una prova chiara: un confine netto fra banda e immagine, uguale sopra e sotto. Una scena buia
 * non dice nulla e lascia tutto com'è. */
#ifndef BANDE_H
#define BANDE_H
#include <stdint.h>
#include <string.h>

#define BAR_BLACK 14         /* livello sempre accettato come nero, 0-255 */
#define BAR_GREY 48          /* fondo più chiaro che può essere una banda */
#define BAR_NOISE 16         /* scarto dal fondo della banda */
#define BAR_GROW_US 1000000  /* confine netto visto per 1 s in tutto: si taglia */
#define BAR_MORE_US 3000000  /* per allargare un taglio che c'è già serve di più */
#define BAR_STEP_US 100000   /* quanto conta al massimo un solo fotogramma */
#define BAR_FORGET_US 10000000 /* dopo 10 s senza conferme si ricomincia */
#define BAR_DROP_US 300000   /* immagine su entrambe le bande: si torna a quello che si vede */
#define BAR_ONE_US 20000000  /* immagine su una sola: di solito sottotitoli o menu, si aspetta */

typedef struct { int crop, cand; int64_t seen, last, both, one, sum; } bar_axis_t;
typedef struct { bar_axis_t v, h; } bars_t;

static int bar_level(const uint8_t *p) { int m = p[0] > p[1] ? p[0] : p[1]; return p[2] > m ? p[2] : m; }

/* Quanti punti della riga superano `level`. */
static int line_over(const uint8_t *px, int start, int step, int n, int level) {
    int k = 0;
    for (int i = 0; i < n; i++) k += bar_level(px + (start + i * step) * 4) > level;
    return k;
}

/* Righe di banda consecutive dal bordo; *edge = 1 se subito dopo comincia un'immagine ben distinta. */
static int bar_side(const uint8_t *px, int start, int next, int count, int step, int n, int spots, int *edge) {
    int hist[256] = {0}, ref = 0, k = 0, limit;
    for (int i = 0; i < n; i++) hist[bar_level(px + (start + i * step) * 4)]++;
    for (int sum = hist[0]; sum <= n / 2; sum += hist[++ref]) { }
    limit = ref <= BAR_GREY && ref + BAR_NOISE > BAR_BLACK ? ref + BAR_NOISE : BAR_BLACK;
    if (ref <= 1) limit = BAR_BLACK;
    while (k < count && line_over(px, start + k * next, step, n, limit) <= spots) k++;
    *edge = 0;
    for (int i = k; i < k + 3 && i < count; i++) *edge |= line_over(px, start + i * next, step, n, limit + 6) * 5 >= n * 2;
    return k;
}

/* a e b: righe di banda dai due bordi opposti, su `size`; edge: confine netto su entrambi. */
static void bar_update(bar_axis_t *s, int a, int b, int edge, int size, int max_pct, int64_t now) {
    int m = a < b ? a : b, big = a > b ? a : b;
    int64_t dt = now - s->last;
    s->last = now;
    if (dt > BAR_STEP_US) dt = BAR_STEP_US;
    if (s->crop && m < s->crop) {
        /* una riga di differenza è solo il bordo sfumato */
        if (big + 1 < s->crop) { if (!s->both) s->both = now; } else s->both = 0;
        if (!s->one) s->one = now;
        if (s->both && now - s->both >= BAR_DROP_US) { s->crop = big; s->cand = 0; s->both = s->one = 0; }
        else if (now - s->one >= BAR_ONE_US) { s->crop = m; s->cand = 0; s->both = s->one = 0; }
        return;
    }
    s->both = s->one = 0;
    if (s->cand && now - s->seen > BAR_FORGET_US) s->cand = 0;
    if (!edge || big - m > 1 + size / 36 || m <= s->crop || m > size * max_pct / 100) return;
    if (!s->cand || m < s->cand - 1) { s->cand = m; s->sum = 0; }
    else if (m > s->cand + 1) return;
    else if (m < s->cand) s->cand = m;
    s->seen = now;
    s->sum += dt;
    if (s->sum >= (s->crop ? BAR_MORE_US : BAR_GROW_US)) { s->crop = s->cand; s->cand = 0; }
}

static void bars_track(bars_t *s, const uint8_t *px, int w, int h, int64_t now) {
    int e[4], t = bar_side(px, 0, w, h, 1, w, w / 5, &e[0]);
    if (t == h) return; /* tutto uguale: non dice nulla */
    int b = bar_side(px, (h - 1) * w, -w, h, 1, w, w / 5, &e[1]);
    int l = bar_side(px, 0, 1, w, w, h, h / 8, &e[2]), r = bar_side(px, w - 1, -1, w, w, h, h / 8, &e[3]);
    bar_update(&s->v, t, b, e[0] && e[1], h, 20, now);
    bar_update(&s->h, l, r, e[2] && e[3], w, 14, now);
}

/* Righe da togliere per lato: una in più, perché quella di confine è mescolata al nero. */
static int bar_cut(const bar_axis_t *s) { return s->crop ? s->crop + 1 : 0; }
#endif

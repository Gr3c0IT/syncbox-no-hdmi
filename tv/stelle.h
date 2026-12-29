/* Livello di sospetto di GTA VI, letto dall'angolo in alto a destra (1280,0 640x360 di 1920x1080, senza riduzione).
 * Misure prese dalla registrazione del 28/12/2026 a 4K HDR: sei posti da destra, distanti 36 punti; durante
 * l'inseguimento compaiono sotto due o tre icone rosse, allineate a destra. Viste fino a quattro stelle. */
#ifndef STELLE_H
#define STELLE_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define STAR_X 593
#define STAR_Y 45
#define STAR_STEP 36
#define STAR_BLINK_US 3000000 /* due letture spente in questo tempo, almeno una grigia = stelle che lampeggiano */
#define STAR_LOST_US 5000000  /* mai grigie ma sparite tre volte in questo tempo = lampeggiano su sfondo scuro */
#define STAR_STEADY_US 1500000 /* dopo rosse o lampeggio, le bianche devono restare fisse per far ripartire la sirena */
#define STAR_KEEP_US 12000000 /* senza stelle leggibili: una sola stella, o le grigie su sfondo scuro, si perdono per secondi */
#define STAR_KEEP_RED_US 6000000 /* le rosse si leggono bene: usciti dall'area si torna liberi prima */
enum { SLOT_NO, SLOT_WHITE, SLOT_GREY, SLOT_RED };
enum { SEEN_NONE, SEEN_WEAK, SEEN_SURE, SEEN_UNKNOWN }; /* debole: basta per restare, non per iniziare */

enum { LOOK_NONE, LOOK_WHITE, LOOK_GREY, LOOK_RED }; /* bianche fisse = inseguito, rosse = cercato nell'area,
 * grigie o lampeggianti bianco e grigio = fuori da ogni raggio, stanno per sparire */
typedef struct {
    int on, count, sure;     /* on: LOOK_..., 0 = libero */
    int64_t last;            /* ultima conferma */
    int64_t dim[3];          /* ultime letture spente mentre erano bianche o lampeggiavano, la più recente alla fine */
    int grey[3];             /* quali erano davvero grigie e non solo illeggibili */
    int64_t steady;          /* da quando sono bianche senza interruzioni; 0 = non lo sono */
} stars_t;

static int cmp_u8(const void *a, const void *b) { return *(const uint8_t *)a - *(const uint8_t *)b; }

/* Mediana per canale del quadrato di lato 2r+1. */
static void spot(const uint8_t *px, int w, int cx, int cy, int r, int out[3]) {
    uint8_t v[81];
    for (int c = 0; c < 3; c++) {
        int n = 0;
        for (int y = cy - r; y <= cy + r; y++) for (int x = cx - r; x <= cx + r; x++) v[n++] = px[(y * w + x) * 4 + c];
        qsort(v, (size_t)n, 1, cmp_u8);
        out[c] = v[n / 2];
    }
}

static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }
static int is_red(const int c[3], int low) {
    return c[0] >= low && c[0] <= 135 && c[0] * 10 >= c[1] * 18 && c[0] * 10 >= c[2] * 18;
}

/* Una stella si stacca da ciò che ha intorno: a metà strada fra due posti c'è sempre lo sfondo. */
static int star_slot(const uint8_t *px, int w, int i) {
    int x = STAR_X - i * STAR_STEP, c[3], b[3], around = 0, red_around = 0;
    static const int off[4][2] = { { -18, 0 }, { 18, 0 }, { 0, -21 }, { 0, 21 } };
    spot(px, w, x, STAR_Y, 4, c);
    for (int k = 0; k < 4; k++) {
        spot(px, w, x + off[k][0], STAR_Y + off[k][1], 1, b);
        around = imax(around, imax(b[0], imax(b[1], b[2])));
        red_around += is_red(b, 60);
    }
    int hi = imax(c[0], imax(c[1], c[2])), lo = imin(c[0], imin(c[1], c[2]));
    if (hi - lo <= 14 && lo >= 160 && hi <= 228 && hi - around >= 35) return SLOT_WHITE;
    if (hi - lo <= 14 && lo >= 85 && hi <= 140 && hi - around >= 20) return SLOT_GREY;
    if (is_red(c, 60) && red_around == 0) return SLOT_RED;
    return SLOT_NO;
}

/* Le due icone rosse più a destra (la terza non c'è sempre), uguali fra loro: il fondo del cerchio va cercato, perché al centro c'è il disegno. */
static int red_icons(const uint8_t *px, int w) {
    static const int cx[2] = { 561, 595 };
    for (int i = 0; i < 2; i++) {
        int n = 0;
        for (int y = 80 - 10; y <= 80 + 10; y++) for (int x = cx[i] - 10; x <= cx[i] + 10; x++) {
            const uint8_t *p = px + (y * w + x) * 4;
            /* (105,35,28) dalla Xbox in HDR, (110-133,19-29,27-39) nei video SDR */
            n += p[0] >= 87 && p[0] <= 145 && p[1] <= 50 && p[2] <= 50 && p[0] * 10 >= imax(p[1], p[2]) * 24;
        }
        int above[3], below[3]; /* fra un cerchio e l'altro, sopra e sotto: non deve essere rosso */
        spot(px, w, cx[i] - 17, 80 - 15, 1, above);
        spot(px, w, cx[i] - 17, 80 + 15, 1, below);
        if (n < 130 || is_red(above, 75) || is_red(below, 75)) return 0;
    }
    return 1;
}

static int stars_read(const uint8_t *px, int w, int *count, int *look) {
    int same = 1, first[3], c[3];
    spot(px, w, STAR_X, STAR_Y, 4, first);
    for (int i = 0; i < 6; i++) for (int dy = -25; dy <= 35; dy += 30) {
        spot(px, w, STAR_X - i * STAR_STEP + 18, STAR_Y + dy, 1, c);
        for (int k = 0; k < 3; k++) same &= abs(c[k] - first[k]) <= 5;
    }
    *count = 0;
    *look = LOOK_NONE;
    if (same) return SEEN_UNKNOWN; /* mappa, menu, schermo nero: niente da leggere */
    /* si riempiono da destra; su sfondi forti una può sfuggire: due bianche vicine valgono anche senza la prima */
    int white = 0, red = 0, n = 0, slot[6];
    for (int i = 0; i < 6; i++) slot[i] = star_slot(px, w, i);
    while (n < 6 && slot[n] != SLOT_NO) n++;
    for (int i = 1; i < 6; i++) if (slot[i] == SLOT_WHITE && slot[i - 1] == SLOT_WHITE) n = imax(n, i + 1);
    for (int i = 0; i < n; i++) { white += slot[i] == SLOT_WHITE; red += slot[i] == SLOT_RED; }
    *count = n;
    *look = white ? LOOK_WHITE : red ? LOOK_RED : n ? LOOK_GREY : LOOK_NONE;
    if (red_icons(px, w)) { *count = imax(n, 1); return SEEN_SURE; }
    /* una macchia rossa può essere lo sfondo: per iniziare ne servono almeno due, della stessa tinta */
    spot(px, w, STAR_X - STAR_STEP, STAR_Y, 4, c);
    int alike = abs(c[0] - first[0]) <= 10 && abs(c[1] - first[1]) <= 8 && abs(c[2] - first[2]) <= 8;
    if (white || (red >= 2 && red == n && alike)) return SEEN_SURE;
    return n ? SEEN_WEAK : SEEN_NONE;
}

/* Da chiamare circa tre volte al secondo, a intervalli non tutti uguali per non andare a tempo con il lampeggio.
 * Due letture sicure di fila per iniziare. Ritorna LOOK_NONE se libero, altrimenti lo stato. */
static int stars_track(stars_t *s, const uint8_t *px, int w, int64_t now) {
    int n, look, seen = stars_read(px, w, &n, &look);
    if (seen == SEEN_UNKNOWN) { if (s->on) s->last = now; s->steady = 0; return s->on; }
    /* spente: grigie, oppure appena sparite dopo una lettura bianca (su sfondo scuro le grigie non si leggono) */
    if (look == LOOK_GREY || (look == LOOK_NONE && s->steady)) {
        s->dim[0] = s->dim[1]; s->dim[1] = s->dim[2]; s->dim[2] = now;
        s->grey[0] = s->grey[1]; s->grey[1] = s->grey[2]; s->grey[2] = look == LOOK_GREY;
    }
    if (look != LOOK_WHITE) s->steady = 0;
    else if (!s->steady) s->steady = now;
    int blink = (s->dim[1] && now - s->dim[1] <= STAR_BLINK_US && (s->grey[1] || s->grey[2])) ||
                (s->dim[0] && now - s->dim[0] <= STAR_LOST_US);
    if (seen == SEEN_SURE) {
        if (++s->sure >= 2 && !s->on) s->on = look == LOOK_WHITE && blink ? LOOK_GREY : look ? look : LOOK_GREY;
    } else s->sure = 0;
    if (s->on && seen != SEEN_NONE) { s->last = now; s->count = n; }
    if (s->on && look == LOOK_RED) { s->on = LOOK_RED; s->dim[0] = s->dim[1] = s->dim[2] = 0; }
    else if (s->on && blink) s->on = LOOK_GREY;
    else if (s->on && s->steady && now - s->steady >= STAR_STEADY_US) s->on = LOOK_WHITE;
    if (s->on && now - s->last > (s->on == LOOK_RED ? STAR_KEEP_RED_US : STAR_KEEP_US)) memset(s, 0, sizeof *s);
    return s->on;
}
#endif

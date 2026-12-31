/* Effetti per i giochi, ricavati dall'immagine: impulso su esplosioni e lampi, lampeggiante della polizia,
 * respiro rosso lento quando ha perso le tracce ma cerca ancora.
 * L'impulso parte un fotogramma dopo (circa 17 ms), per scartare le immagini sbagliate isolate viste sulla TV.
 * Nessun ritardo aggiunto ai colori normali.
 * Limiti fissi: al massimo un impulso al secondo e polizia a 1 Hz con passaggi graduali, mai uno stroboscopio. */
#ifndef EFFETTI_H
#define EFFETTI_H
#include "zones.h"

#define FX_W 32
#define FX_H 18
#define FX_N (FX_W * FX_H)
#define FX_GAP_US 1000000    /* distanza minima fra due impulsi */
#define FX_DECAY_US 450000.f /* durata della scia */
#define FX_BASE_US 200000.f  /* memoria dell'immagine "di prima" */
#define FX_STEP 38.f         /* aumento di luce che conta, 0-255 */
#define FX_BRIGHT 130.f      /* luce minima di una cella nel lampo */
/* Soglie provvisorie: tolgono i falsi dei video del 28/12/2026 ma si basano su una sola esplosione vera, in SDR. */
#define FX_BLAST_AREA .15f   /* parte di schermo minima per un'esplosione */
#define FX_BLAST_LIGHT 175.f /* luce media minima della parte schiarita; la Xbox in HDR è più scura dei video */
#define FX_FLASH_AREA .35f   /* il lampo illumina quasi tutto: fari, insegne e menu no */
#define FX_FLASH_LIGHT 190.f
#define FX_SHOW_FLASH 0      /* i lampi si annotano nel log ma non si mostrano: finora solo falsi, nessun fulmine vero */

enum { FX_NONE, FX_BLAST, FX_FLASH };        /* esplosione (calda), lampo (bianco o freddo) */
enum { POL_FREE, POL_CHASE, POL_SEARCH }; /* libero, sirena, respiro rosso */
enum { FX_USE_PULSE = 1, FX_USE_POLICE = 2 };

typedef struct {
    int use;               /* effetti attivi */
    float strength;        /* intensità massima, 0-1 */
    int police;            /* POL_... */
    int ready, pending;    /* pending: candidato da confermare con l'immagine successiva */
    int64_t last, hit, dark; /* ultimo fotogramma, ultimo impulso, ultimo schermo nero */
    int64_t found;         /* ultimo riconosciuto, anche se non mostrato */
    float base[FX_N];      /* luce recente di ogni cella */
    float color[3], cx, cy, wide; /* impulso: colore 0-255, centro 0-1, 1 = tutta la striscia */
    float pol, breath;     /* comparsa graduale di sirena e respiro, 0-1 */
    int64_t pol_start, breath_start;
    float up, down, mean[3]; int warm; /* ultima immagine: parti schiarite e scurite, 0-1; per la messa a punto */
} fx_t;

/* Dopo una pausa (sorgente protetta, cambio ingresso) l'immagine di prima non vale più. */
static void fx_reset(fx_t *f) { f->ready = f->pending = 0; f->hit = f->found = 0; f->pol = f->breath = 0; f->police = POL_FREE; }

/* Esamina un'immagine RGBA. Ritorna FX_NONE o il tipo di impulso appena partito. */
static int fx_look(fx_t *f, const uint8_t *px, int w, int h, int64_t now) {
    float up = 0, down = 0, r = 0, g = 0, b = 0, sx = 0, sy = 0, was = 0;
    float keep[FX_N];
    memcpy(keep, f->base, sizeof keep);
    float k = f->ready ? (float)(now - f->last) / FX_BASE_US : 1.f;
    if (f->ready && now - f->last > 500000) k = 1.f, f->ready = 0;
    if (k > 1.f) k = 1.f;
    for (int j = 0; j < FX_H; j++) for (int i = 0; i < FX_W; i++) {
        rect_t c = mk(span(i, FX_W, w), span(j, FX_H, h), span(i + 1, FX_W, w), span(j + 1, FX_H, h));
        uint32_t s[3] = {0, 0, 0}, n = 0;
        for (int y = c.y0; y < c.y1; y++) for (int x = c.x0; x < c.x1; x++, n++)
            for (int q = 0; q < 3; q++) s[q] += px[(y * w + x) * 4 + q];
        float R = (float)s[0] / (float)n, G = (float)s[1] / (float)n, B = (float)s[2] / (float)n;
        float l = fmaxf(R, fmaxf(G, B)), *was_l = &f->base[j * FX_W + i], d = l - *was_l;
        was += *was_l;
        if (d > FX_STEP && l > FX_BRIGHT) { up++; r += R; g += G; b += B; sx += (float)i + .5f; sy += (float)j + .5f; }
        else if (d < -FX_STEP) down++;
        *was_l += d * k;
    }
    int first = !f->ready;
    f->up = up / FX_N; f->down = down / FX_N; f->warm = r > b * 1.35f && r >= g;
    for (int q = 0; q < 3; q++) f->mean[q] = up > 0 ? (q == 0 ? r : q == 1 ? g : b) / up : 0;
    int confirm = f->pending;
    f->pending = 0;
    f->ready = 1; f->last = now;
    if (!first && was < 6.f * FX_N) f->dark = now;
    if (first || !(f->use & FX_USE_PULSE) || (f->found && now - f->found < FX_GAP_US)) return FX_NONE;
    /* Un'esplosione aggiunge luce e basta. Nei cambi di inquadratura parte dell'immagine si scurisce.
     * Appena finito uno schermo nero (caricamenti) non si capisce: si aspetta mezzo secondo. */
    if (up < FX_BLAST_AREA * FX_N || down > up * .12f || (f->dark && now - f->dark < 500000)) return FX_NONE;
    int warm = f->warm && g >= b; /* il rosso puro è la mappa, non il fuoco */
    if (f->mean[0] < FX_BLAST_LIGHT && warm) return FX_NONE;
    float strong = fmaxf(f->mean[0], fmaxf(f->mean[1], f->mean[2])), weak = fminf(f->mean[0], fminf(f->mean[1], f->mean[2]));
    if (!warm && (strong < FX_FLASH_LIGHT || weak < strong * .6f)) return FX_NONE; /* un lampo è quasi bianco */
    float area = up / FX_N;
    if (!warm && area < FX_FLASH_AREA) return FX_NONE;
    if (!confirm) { /* l'immagine di prima resta il riferimento finché non si sa se questa è buona */
        f->pending = 1;
        memcpy(f->base, keep, sizeof keep);
        return FX_NONE;
    }
    float top = fmaxf(r, fmaxf(g, b));
    f->color[0] = r / top * 255.f; f->color[1] = g / top * 255.f; f->color[2] = b / top * 255.f;
    f->cx = sx / up / FX_W; f->cy = sy / up / FX_H;
    f->wide = warm ? fminf(area * 3.f, 1.f) : 1.f;
    f->found = now;
    if (warm || FX_SHOW_FLASH) f->hit = now;
    return warm ? FX_BLAST : FX_FLASH;
}

static float fx_ramp(float v, float target) { /* mezzo secondo a 60 fps */
    return v < target ? fminf(v + .03f, target) : fmaxf(v - .03f, target);
}

/* Aggiunge gli effetti ai colori già pronti. z: zone in pixel di un'immagine w x h. */
static void fx_apply(fx_t *f, uint8_t *out, const rect_t *z, int n, const int order[3], int w, int h, int64_t now) {
    float p = 0;
    if ((f->use & FX_USE_PULSE) && f->hit) {
        float t = 1.f - (float)(now - f->hit) / FX_DECAY_US;
        if (t > 0) p = t * t * f->strength;
    }
    int mode = f->use & FX_USE_POLICE ? f->police : POL_FREE;
    if (f->pol <= 0) f->pol_start = now;
    if (f->breath <= 0) f->breath_start = now;
    f->pol = fx_ramp(f->pol, mode == POL_CHASE ? 1.f : 0.f);
    f->breath = fx_ramp(f->breath, mode == POL_SEARCH ? 1.f : 0.f);
    if (p <= 0 && f->pol <= 0 && f->breath <= 0) return;
    /* Un respiro ogni 4 s su tutta la striscia. Sfuma verso un rosso fisso invece di aggiungerne: sommato ai colori
     * si vedeva solo nelle zone scure. Fra un respiro e l'altro tornano i colori del gioco. */
    float red = f->breath * (.55f + .35f * f->strength) * (.5f - .5f * cosf((float)((now - f->breath_start) % 4000000) * 1.5707963e-6f));
    float side = sinf((float)((now - f->pol_start) % 1000000) * 6.2831853e-6f); /* +1 rosso a sinistra, -1 blu a destra */
    for (int i = 0; i < n; i++) {
        float x = (float)(z[i].x0 + z[i].x1) / 2 / (float)w, y = (float)(z[i].y0 + z[i].y1) / 2 / (float)h;
        float near = 1.f - hypotf(x - f->cx, (y - f->cy) * .56f) * 1.2f;
        float e = p * (f->wide + (1.f - f->wide) * (near > 0 ? near : 0));
        int left = x < .5f;
        float s = left ? side : -side, a = f->pol * .75f, lamp = (s > 0 ? s : 0) * 255.f * f->strength;
        for (int c = 0; c < 3; c++) {
            uint8_t *q = &out[i * 3 + c];
            float v = *q, light = f->color[order[c]] * e;
            v = v * (1.f - a) + (order[c] == (left ? 0 : 2) ? lamp * a : 0);
            v = v * (1.f - red) + (order[c] == 0 ? 165.f * f->strength * red : 0);
            if (light > v) v = light; /* mai meno luce dell'immagine */
            *q = v >= 255.f ? 255 : (uint8_t)(v + .5f);
        }
    }
}
#endif

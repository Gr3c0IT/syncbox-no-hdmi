/* SPDX-License-Identifier: MIT
 * Colori della simulazione, calcolati con lo stesso codice della TV (zones.h, bande.h, effetti.h).
 * stdin, per ogni fotogramma a 60 al secondo: 1 byte (0 libero, 1 stelle bianche, 2 stelle rosse) e 64x36 pixel RGBA.
 * stdout: 28 colori RGB. */
#include <stdio.h>
#include "zones.h"
#include "bande.h"
#include "effetti.h"

int main(void) {
    enum { W = 64, H = 36 };
    static uint8_t px[W * H * 4], out[MAX_ZONES * 3];
    static fx_t fx = { .strength = .7f, .use = FX_USE_POLICE };
    static bars_t bars;
    layout_t l = { 7, 14, 7, 0, CORNER_BL, 0, 12, {0, 1, 2} };
    rect_t z[MAX_ZONES];
    int mode;
    for (int64_t now = 1000000; (mode = getchar()) != EOF && fread(px, sizeof px, 1, stdin) == 1; now += 16667) {
        bars_track(&bars, px, W, H, now);
        int cy = bar_cut(&bars.v), cx = bar_cut(&bars.h), n = build_zones(&l, W - 2 * cx, H - 2 * cy, z);
        for (int i = 0; i < n; i++) { z[i].x0 += cx; z[i].x1 += cx; z[i].y0 += cy; z[i].y1 += cy; }
        sample_zones(px, W, z, n, l.order, .5f, 2.f, out);
        fx.police = mode; /* POL_FREE, POL_CHASE, POL_SEARCH: qui lo decide la scena, non la lettura delle stelle */
        fx_apply(&fx, out, z, n, l.order, W, H, now);
        fwrite(out, 3, (size_t)n, stdout);
    }
    return 0;
}

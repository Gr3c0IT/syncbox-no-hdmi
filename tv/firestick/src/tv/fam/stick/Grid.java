package tv.fam.stick;

import java.nio.ByteBuffer;

/** Riduce uno schermo RGBA a una griglia di colori medi e la scrive nel pacchetto per la TV. */
final class Grid {
    static final int W = 32, H = 15, SIZE = 8 + W * H * 3;

    /** Fino a questo livello è nero, come --black di tvambi: non va schiarito, o le scene nere accendono la striscia. */
    private static final int BLACK = 2;

    private Grid() { }

    /**
     * Guadagno per ogni livello del canale più forte. La TV applica già la sua curva: questa vi si aggiunge (gli esponenti
     * si moltiplicano), quindi 1 = come la TV, più basso = scene scure più chiare. 255 resta 255.
     */
    static float[] gains(float gamma) {
        float[] g = new float[256];
        for (int i = 0; i < 256; i++) {
            float curve = i == 0 ? 1 : (float) (Math.pow(i / 255.0, gamma) * 255 / i);
            float ramp = gamma < 1 ? Math.max(0, Math.min(1, (i - BLACK) / (2f * BLACK))) : 1;
            g[i] = 1 + (curve - 1) * ramp;
        }
        return g;
    }

    static byte[] newPacket() {
        byte[] p = new byte[SIZE];
        p[0] = 'F'; p[1] = 'A'; p[2] = 'M'; p[3] = '1'; p[4] = W; p[5] = H;
        return p;
    }

    static void fill(ByteBuffer px, int w, int h, int pixelStride, int rowStride, int cutH, int cutV,
                     int counter, float[] gains, byte[] out) {
        out[6] = (byte) (counter >> 8);
        out[7] = (byte) counter;
        int o = 8;
        w -= 2 * cutH;
        h -= 2 * cutV;
        for (int gy = 0; gy < H; gy++) {
            int y0 = cutV + gy * h / H, y1 = cutV + (gy + 1) * h / H;
            for (int gx = 0; gx < W; gx++) {
                int x0 = cutH + gx * w / W, x1 = cutH + (gx + 1) * w / W, r = 0, g = 0, b = 0, n = 0;
                for (int y = y0; y < y1; y++) {
                    int i = y * rowStride + x0 * pixelStride;
                    for (int x = x0; x < x1; x++, i += pixelStride, n++) {
                        r += px.get(i) & 255;
                        g += px.get(i + 1) & 255;
                        b += px.get(i + 2) & 255;
                    }
                }
                // Un solo guadagno per i tre canali: la tinta non cambia.
                float k = gains[(Math.max(r, Math.max(g, b)) + n / 2) / n] / n;
                out[o++] = level(r * k);
                out[o++] = level(g * k);
                out[o++] = level(b * k);
            }
        }
    }

    private static byte level(float v) { return (byte) Math.min(255, (int) (v + .5f)); }
}

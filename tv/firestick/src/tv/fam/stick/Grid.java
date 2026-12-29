package tv.fam.stick;

import java.nio.ByteBuffer;

/** Riduce uno schermo RGBA a una griglia di colori medi e la scrive nel pacchetto per la TV. */
final class Grid {
    static final int W = 32, H = 15, SIZE = 8 + W * H * 3;

    private Grid() { }

    static byte[] newPacket() {
        byte[] p = new byte[SIZE];
        p[0] = 'F'; p[1] = 'A'; p[2] = 'M'; p[3] = '1'; p[4] = W; p[5] = H;
        return p;
    }

    static void fill(ByteBuffer px, int w, int h, int pixelStride, int rowStride, int cutH, int cutV,
                     int counter, byte[] out) {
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
                out[o++] = (byte) ((r + n / 2) / n);
                out[o++] = (byte) ((g + n / 2) / n);
                out[o++] = (byte) ((b + n / 2) / n);
            }
        }
    }
}

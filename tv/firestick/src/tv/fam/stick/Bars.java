package tv.fam.stick;

import java.nio.ByteBuffer;

/** Bande nere dei film. Stessa logica di bande.h, usato sulla TV e spiegato lì: cambiarli insieme. */
final class Bars {
    private static final int BLACK = 14, GREY = 48, NOISE = 16;
    private static final int GROW_MS = 1000, MORE_MS = 3000, STEP_MS = 100, FORGET_MS = 10000, DROP_MS = 300, ONE_MS = 20000;

    private static final class Axis {
        int crop, cand;
        long seen, last, both, one, sum;

        void update(int a, int b, boolean edge, int size, int maxPct, long now) {
            int m = Math.min(a, b), big = Math.max(a, b);
            long dt = Math.min(now - last, STEP_MS);
            last = now;
            if (crop > 0 && m < crop) {
                if (big + 1 < crop) { if (both == 0) both = now; } else both = 0;
                if (one == 0) one = now;
                if (both > 0 && now - both >= DROP_MS) reset(big); else if (now - one >= ONE_MS) reset(m);
                return;
            }
            both = one = 0;
            if (cand > 0 && now - seen > FORGET_MS) cand = 0;
            if (!edge || big - m > 1 + size / 36 || m <= crop || m > size * maxPct / 100) return;
            if (cand == 0 || m < cand - 1) { cand = m; sum = 0; } else if (m > cand + 1) return; else if (m < cand) cand = m;
            seen = now;
            sum += dt;
            if (sum >= (crop > 0 ? MORE_MS : GROW_MS)) { crop = cand; cand = 0; }
        }

        private void reset(int to) { crop = to; cand = 0; both = one = 0; }
    }

    private final Axis v = new Axis(), h = new Axis();
    private final int[] hist = new int[256];
    private boolean edge;

    int cutV() { return v.crop > 0 ? v.crop + 1 : 0; }

    int cutH() { return h.crop > 0 ? h.crop + 1 : 0; }

    private static int level(ByteBuffer p, int i) { return Math.max(p.get(i) & 255, Math.max(p.get(i + 1) & 255, p.get(i + 2) & 255)); }

    /** Quanti punti della riga superano il livello. */
    private static int over(ByteBuffer p, int i, int step, int n, int level) {
        int k = 0;
        for (int j = 0; j < n; j++, i += step) if (level(p, i) > level) k++;
        return k;
    }

    /** Righe di banda consecutive dal bordo; edge dice se subito dopo comincia un'immagine ben distinta. */
    private int side(ByteBuffer p, int start, int next, int count, int step, int n, int spots) {
        java.util.Arrays.fill(hist, 0);
        for (int i = 0; i < n; i++) hist[level(p, start + i * step)]++;
        int ref = 0, k = 0;
        for (int sum = hist[0]; sum <= n / 2; sum += hist[++ref]) { }
        int limit = ref > 1 && ref <= GREY ? Math.max(BLACK, ref + NOISE) : BLACK;
        while (k < count && over(p, start + k * next, step, n, limit) <= spots) k++;
        edge = false;
        for (int i = k; i < k + 3 && i < count; i++) edge |= over(p, start + i * next, step, n, limit + 6) * 5 >= n * 2;
        return k;
    }

    void track(ByteBuffer p, int w, int hh, int ps, int rs, long now) {
        int t = side(p, 0, rs, hh, ps, w, w / 5);
        if (t == hh) return;
        boolean e = edge;
        int b = side(p, (hh - 1) * rs, -rs, hh, ps, w, w / 5);
        v.update(t, b, e && edge, hh, 20, now);
        int l = side(p, 0, ps, w, rs, hh, hh / 8);
        e = edge;
        int r = side(p, (w - 1) * ps, -ps, w, rs, hh, hh / 8);
        h.update(l, r, e && edge, w, 14, now);
    }
}

/* Misura della sola lettura dello schermo, per capire che cosa limita la fluidità. Non invia nulla.
 * tvambi --bench 1: un programma, dimensioni e attese diverse. --bench 2: due letture sovrapposte (da fare per ultima). */
#ifndef MISURA_H
#define MISURA_H
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BENCH_MAX 1200
typedef struct {
    capture_fn cap; int x, y, sw, sh, w, h, pause_us, every_us; int64_t end;
    int n, bad; float took[BENCH_MAX]; int64_t at[BENCH_MAX];
    uint8_t (*small)[48]; /* 4x4 colori medi per fotogramma, per riconoscere copie e immagini sbagliate */
} bench_t;

/* Colore medio di 4x4 riquadri, su un punto ogni nove. */
static void shot_small(const uint8_t *px, int w, int h, uint8_t out[48]) {
    for (int c = 0; c < 48; c++) {
        uint32_t s = 0, k = 0;
        int gx = c / 3 % 4, gy = c / 12;
        for (int y = gy * h / 4; y < (gy + 1) * h / 4; y += 3)
            for (int x = gx * w / 4; x < (gx + 1) * w / 4; x += 3, k++) s += px[(y * w + x) * 4 + c % 3];
        out[c] = (uint8_t)(s / k);
    }
}

static void *bench_loop(void *arg) {
    bench_t *b = arg;
    uint8_t *px = malloc((size_t)b->w * b->h * 4);
    while (px && running && b->n < BENCH_MAX) {
        int64_t t = now_us();
        if (t >= b->end) break;
        unsigned size = (unsigned)(b->w * b->h * 4);
        int r = b->cap(2, b->x, b->y, b->sw, b->sh, 0, b->w, b->h, px, (int)size, &size);
        int64_t done = now_us();
        if (r != CAP_OK) { b->bad++; wait_us(20000, 0); continue; }
        shot_small(px, b->w, b->h, b->small[b->n]);
        b->took[b->n] = (float)(done - t) / 1000.f;
        b->at[b->n++] = done;
        if (b->pause_us) wait_us(b->pause_us, 0);
        if (b->every_us) wait_us(b->every_us - (now_us() - t), 0);
    }
    free(px);
    return NULL;
}

static int cmp_f(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }

static int bench_far(const uint8_t *a, const uint8_t *b) {
    int d = 0;
    for (int c = 0; c < 48; c++) d += abs(a[c] - b[c]);
    return d / 48;
}

static void bench_print(const char *name, bench_t *b) {
    static float g[BENCH_MAX];
    int same = 0, odd = 0, n = b->n;
    if (n < 10) { printf("%-34s letture %d, rifiutate %d\n", name, n, b->bad); return; }
    for (int i = 1; i < n; i++) {
        g[i - 1] = (float)(b->at[i] - b->at[i - 1]) / 1000.f;
        same += !memcmp(b->small[i], b->small[i - 1], 48);
        if (i + 1 < n) odd += bench_far(b->small[i], b->small[i - 1]) > 20 && bench_far(b->small[i], b->small[i + 1]) > 20 && bench_far(b->small[i - 1], b->small[i + 1]) < 8;
    }
    double fps = (n - 1) * 1e6 / (double)(b->at[n - 1] - b->at[0]);
    qsort(g, (size_t)(n - 1), sizeof *g, cmp_f);
    qsort(b->took, (size_t)n, sizeof *b->took, cmp_f);
    printf("%-34s %5.1f/s | lettura ms %4.1f %4.1f %4.1f | intervallo ms %4.1f %4.1f %4.1f %5.1f | copie %d, sbagliate %d, rifiutate %d\n", name, fps,
           (double)b->took[n / 20], (double)b->took[n / 2], (double)b->took[n * 19 / 20],
           (double)g[n / 20], (double)g[(n - 1) / 2], (double)g[(n - 1) * 19 / 20], (double)g[n - 2], same, odd, b->bad);
    fflush(stdout);
}

static int bench(capture_fn cap, int level, int seconds) {
    static uint8_t small[2][BENCH_MAX][48];
    static bench_t b[2];
    static const int size[4][2] = { { 64, 36 }, { 128, 72 }, { 320, 180 }, { 640, 360 } };
    static const int pause[5] = { 1000, 3000, 6000, 10000, 14000 };
    int64_t len = (int64_t)seconds * 1000000;
    char name[64];
#define FULL .cap = cap, .sw = 1920, .sh = 1080
    printf("valori: 5%%, mediana, 95%%; per l'intervallo anche il massimo\n");
    for (int i = 0; level == 1 && i < 4 && running; i++) {
        b[0] = (bench_t){ FULL, .w = size[i][0], .h = size[i][1], .end = now_us() + len, .small = small[0] };
        bench_loop(&b[0]);
        snprintf(name, sizeof name, "schermo %dx%d di fila", size[i][0], size[i][1]);
        bench_print(name, &b[0]);
    }
    for (int i = 0; level == 1 && i < 5 && running; i++) {
        b[0] = (bench_t){ FULL, .w = 64, .h = 36, .pause_us = pause[i], .end = now_us() + len, .small = small[0] };
        bench_loop(&b[0]);
        snprintf(name, sizeof name, "64x36, pausa %d ms", pause[i] / 1000);
        bench_print(name, &b[0]);
    }
    for (int i = 0; level == 2 && i < 2 && running; i++) {
        pthread_t th;
        int64_t end = now_us() + 2 * len;
        b[0] = (bench_t){ FULL, .w = 64, .h = 36, .end = end, .small = small[0] };
        b[1] = i ? (bench_t){ .cap = cap, .x = 1280, .sw = 640, .sh = 360, .w = 640, .h = 360, .every_us = 350000, .end = end, .small = small[1] } : b[0];
        b[1].small = small[1];
        if (pthread_create(&th, NULL, bench_loop, &b[1]) != 0) return 1;
        if (!i) wait_us(8000, 0); /* sfasate di mezzo fotogramma */
        bench_loop(&b[0]);
        pthread_join(th, NULL);
        bench_print(i ? "64x36 con stelle in parallelo" : "due 64x36 insieme, prima", &b[0]);
        bench_print(i ? "  le stelle in parallelo" : "due 64x36 insieme, seconda", &b[1]);
    }
    return 0;
}
#endif

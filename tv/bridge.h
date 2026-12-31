/* Ponte per sorgenti che la TV non può leggere: l'app sulla Fire Stick manda il proprio schermo, ridotto a una
 * griglia, e tvambi lo usa solo mentre la TV dichiara protetta la sorgente e l'ingresso attivo è quello giusto.
 * Pacchetto UDP: "FAM1", larghezza, altezza, 2 byte di contatore, poi RGB per righe dall'alto a sinistra. */
#ifndef PONTE_H
#define PONTE_H
#include <arpa/inet.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define BRIDGE_MAX_CELLS 480 /* 32x15: sta in un solo pacchetto Wi-Fi */
#define BRIDGE_STALE_US 1000000

typedef struct {
    int sock, src;        /* src: ingresso richiesto, come in ActiveSrc (12 = HDMI3); 0 = qualsiasi */
    const char *info;     /* file con lo stato HDMI della TV */
    int w, h;
    int64_t last;
    uint8_t px[BRIDGE_MAX_CELLS * 4];
} bridge_t;

static int bridge_open(bridge_t *b, int port) {
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons((uint16_t)port) };
    b->sock = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    return b->sock < 0 || bind(b->sock, (struct sockaddr *)&a, sizeof a) != 0 ? -1 : 0;
}

/* Tiene solo l'ultima immagine valida. Ritorna 1 se ce n'è una recente. */
static int bridge_poll(bridge_t *b, int64_t now) {
    uint8_t p[8 + BRIDGE_MAX_CELLS * 3 + 1];
    ssize_t n;
    for (int i = 0; i < 64 && (n = recv(b->sock, p, sizeof p, 0)) >= 0; i++) {
        int c = n >= 8 ? p[4] * p[5] : 0;
        if (n < 8 || memcmp(p, "FAM1", 4) || p[4] < 8 || p[5] < 8 || c > BRIDGE_MAX_CELLS || n != 8 + c * 3) continue;
        b->w = p[4]; b->h = p[5]; b->last = now;
        for (int k = 0; k < c; k++) memcpy(b->px + k * 4, p + 8 + k * 3, 3);
    }
    return b->last && now - b->last < BRIDGE_STALE_US;
}

/* L'ingresso mostrato è quello atteso? Se non si riesce a leggerlo, no. */
static int bridge_source_ok(const bridge_t *b) {
    char s[256];
    int v = -1;
    if (!b->src) return 1;
    FILE *f = fopen(b->info, "r");
    if (!f) return 0;
    while (v < 0 && fgets(s, sizeof s, f)) if (!strncmp(s, "ActiveSrc(UI)", 13)) sscanf(s + 13, "%d", &v);
    fclose(f);
    return v == b->src;
}
#endif

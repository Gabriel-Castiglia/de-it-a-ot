/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 16_contadores.c - leer los contadores de error de todos los ESC de una línea
   con UNA trama: N datagramas APRD, cada uno dirigido a una posición distinta.
   Uso:   sudo ./16_contadores <tarjeta> <posiciones> [borrar]
   Con "borrar" primero pone en cero los contadores de todos (un BWR) y espera 1 s.
   Solo con el bus detenido: no se corre al lado de un MainDevice en operación. Detenerlo saca
   de Op a los equipos (un eje puede quedar sin torque): antes se detiene la máquina.
   Compilar: gcc -std=c11 -Wall -Wextra -O2 16_contadores.c -o 16_contadores */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <net/if.h>
#include <linux/if_packet.h>
#include <arpa/inet.h>

#define ETHERTYPE_ECAT 0x88A4
#define REG_ERRORES    0x0300   /* 0x0300..0x0313: errores por puerto, reenviados, pérdidas de enlace */
#define LARGO          20       /* bytes que se leen desde 0x0300 */
#define MAX_POS        40       /* 40 × (10 + 20 + 2) bytes entran en una trama */

static int s;                   /* el socket crudo */
static struct sockaddr_ll dest; /* a dónde se manda: la tarjeta, en broadcast */
static uint8_t mac[6];

/* Arma el encabezado Ethernet y EtherCAT; devuelve dónde empieza el primer datagrama. */
static size_t encabezado(uint8_t *t, size_t largo_datagramas)
{
    memset(t, 0xFF, 6);                                  /* destino: broadcast */
    memcpy(t + 6, mac, 6);                               /* origen: esta tarjeta */
    t[12] = 0x88; t[13] = 0xA4;                          /* EtherType EtherCAT */
    t[14] = (uint8_t)largo_datagramas;                   /* largo, 11 bits, little-endian */
    t[15] = (uint8_t)(0x10 | ((largo_datagramas >> 8) & 0x07));   /* tipo 1 = datagramas */
    return 16;
}

/* Un datagrama: comando, índice, ADP (posición) y ADO (registro), largo, bit M. */
static size_t datagrama(uint8_t *t, size_t p, uint8_t cmd, uint16_t adp, uint16_t ado,
                        uint16_t n, int hay_mas)
{
    t[p] = cmd; t[p + 1] = 0x40;                          /* índice: un valor propio */
    t[p + 2] = (uint8_t)adp; t[p + 3] = (uint8_t)(adp >> 8);
    t[p + 4] = (uint8_t)ado; t[p + 5] = (uint8_t)(ado >> 8);
    uint16_t l = (uint16_t)(n | (hay_mas ? 0x8000 : 0)); /* bit 15: viene otro */
    t[p + 6] = (uint8_t)l; t[p + 7] = (uint8_t)(l >> 8);
    t[p + 8] = t[p + 9] = 0;                              /* IRQ */
    memset(t + p + 10, 0, n + 2u);                        /* datos y WKC en cero */
    return p + 10 + n + 2;
}

/* Manda la trama y espera la que vuelve. */
static ssize_t ida_y_vuelta(uint8_t *t, size_t n, uint8_t *r, size_t max)
{
    if (sendto(s, t, n < 60 ? 60 : n, 0, (struct sockaddr *)&dest, sizeof dest) < 0) {
        perror("sendto"); exit(1);
    }
    for (;;) {
        struct sockaddr_ll de; socklen_t l = sizeof de;
        ssize_t k = recvfrom(s, r, max, 0, (struct sockaddr *)&de, &l);
        if (k < 0) return -1;                             /* venció la espera */
        /* Descarta las tramas que salen. Este socket no las recibe, porque Linux nunca se las copia al que
           las mandó; uno abierto con ETH_P_ALL sí vería las que mandan otros. */
        if (de.sll_pkttype == PACKET_OUTGOING) continue;
        return k;
    }
}

int main(int argc, char *argv[])
{
    if (argc < 3) { fprintf(stderr, "uso: %s TARJETA POSICIONES [borrar]\n", argv[0]); return 1; }
    int npos = atoi(argv[2]);
    if (npos < 1 || npos > MAX_POS) { fprintf(stderr, "posiciones: 1 a %d\n", MAX_POS); return 1; }

    s = socket(AF_PACKET, SOCK_RAW, htons(ETHERTYPE_ECAT));   /* solo tramas 0x88A4 */
    if (s < 0) { perror("socket (¿falta sudo?)"); return 1; }
    memset(&dest, 0, sizeof dest);
    dest.sll_family = AF_PACKET;
    dest.sll_protocol = htons(ETHERTYPE_ECAT);
    dest.sll_ifindex = (int)if_nametoindex(argv[1]);
    if (dest.sll_ifindex == 0) { fprintf(stderr, "no existe la tarjeta %s\n", argv[1]); return 1; }
    dest.sll_halen = 6;
    memset(dest.sll_addr, 0xFF, 6);
    if (bind(s, (struct sockaddr *)&dest, sizeof dest) < 0) { perror("bind"); return 1; }
    struct ifreq ifr; memset(&ifr, 0, sizeof ifr);
    strncpy(ifr.ifr_name, argv[1], IFNAMSIZ - 1);
    if (ioctl(s, SIOCGIFHWADDR, &ifr) < 0) { perror("SIOCGIFHWADDR"); return 1; }
    memcpy(mac, ifr.ifr_hwaddr.sa_data, 6);
    struct timeval esp = { 0, 100000 };                  /* 100 ms para la vuelta */
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &esp, sizeof esp);

    uint8_t t[1514] = {0}, r[1514];                      /* en cero: el relleno sale en cero */
    if (argc > 3 && strcmp(argv[3], "borrar") == 0) {
        /* BWR: todos escriben ceros en 0x0300..0x0313; escribir ahí los pone en cero. */
        size_t p = encabezado(t, 10 + LARGO + 2);
        p = datagrama(t, p, 8 /* BWR */, 0, REG_ERRORES, LARGO, 0);
        ssize_t k = ida_y_vuelta(t, p, r, sizeof r);
        printf("borrado: %s\n", k < 0 ? "no volvió la trama" : "hecho");
        sleep(1);                                         /* dejar que el tráfico sume */
    }

    size_t p = encabezado(t, (size_t)npos * (10 + LARGO + 2));
    for (int i = 0; i < npos; i++)                        /* ADP = -i: el i-ésimo lo ve en 0 */
        p = datagrama(t, p, 1 /* APRD */, (uint16_t)(-i), REG_ERRORES, LARGO, i < npos - 1);
    ssize_t k = ida_y_vuelta(t, p, r, sizeof r);
    if (k < 0) {
        printf("no volvió ninguna trama: no hay SubDevices o la tarjeta no tiene enlace\n");
        return 0;
    }

    printf("pos WKC | inv0 rx0 | inv1 rx1 | fwd0 fwd1 | proc pdi | link0 link1\n");
    for (int i = 0; i < npos; i++) {
        const uint8_t *d = r + 16 + (size_t)i * (10 + LARGO + 2) + 10;   /* datos del datagrama i */
        unsigned wkc = (unsigned)(d[LARGO] | d[LARGO + 1] << 8);
        if (wkc == 0) { printf("%3d   0 | (no hay SubDevice en esta posición)\n", i); continue; }
        printf("%3d %3u | %4u %3u | %4u %3u | %4u %4u | %4u %3u | %5u %5u\n", i, wkc,
               d[0], d[1], d[2], d[3],     /* 0x0300..0x0303: inválidas y errores RX, puertos 0 y 1 */
               d[8], d[9],                 /* 0x0308, 0x0309: errores reenviados, puertos 0 y 1 */
               d[12], d[13],               /* 0x030C unidad de proceso, 0x030D PDI */
               d[16], d[17]);              /* 0x0310, 0x0311: pérdidas de enlace, puertos 0 y 1 */
    }
    close(s);
    return 0;
}

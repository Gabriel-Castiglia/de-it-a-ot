/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: raw_capturar.c - un capturador mínimo: muestra las tramas de una tarjeta */
#define _DEFAULT_SOURCE
/* Las cabeceras de raw_enviar.c (sin ioctl.h), más stdlib.h.                        */
#include <stdio.h>
#include <stdlib.h>             /* strtoul: texto hexadecimal -> número                */
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/socket.h>
#include <net/if.h>
#include <linux/if_packet.h>    /* también struct packet_mreq y PACKET_OUTGOING        */
#include <linux/if_ether.h>
#include <arpa/inet.h>

int main(int argc, char *argv[])
{
    if (argc < 2) { fprintf(stderr, "uso: %s TARJETA [ETHERTYPE_HEX]\n", argv[0]); return 1; }
    unsigned filtro = (argc > 2) ? (unsigned)strtoul(argv[2], NULL, 16) : 0;  /* 0 = todos */

    int s = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));   /* ETH_P_ALL: todo tipo  */
    if (s < 0) { perror("socket (¿falta sudo?)"); return 1; }

    /* Atar el socket a UNA tarjeta: si no, recibe de todas. */
    struct sockaddr_ll a;
    memset(&a, 0, sizeof a);
    a.sll_family = AF_PACKET;
    a.sll_protocol = htons(ETH_P_ALL);
    a.sll_ifindex = (int)if_nametoindex(argv[1]);
    if (a.sll_ifindex == 0) { perror("if_nametoindex"); return 1; }  /* 0 = todas     */
    if (bind(s, (struct sockaddr *)&a, sizeof a) < 0) { perror("bind"); return 1; }

    /* Modo promiscuo: que la tarjeta entregue también las tramas para otras MAC. */
    struct packet_mreq m;
    memset(&m, 0, sizeof m);
    m.mr_ifindex = a.sll_ifindex;
    m.mr_type = PACKET_MR_PROMISC;
    setsockopt(s, SOL_PACKET, PACKET_ADD_MEMBERSHIP, &m, sizeof m);

    for (;;) {
        uint8_t t[2048];
        struct sockaddr_ll de;                        /* recvfrom cuenta de dónde vino */
        socklen_t l = sizeof de;
        ssize_t n = recvfrom(s, t, sizeof t, 0, (struct sockaddr *)&de, &l);
        if (n < 14) continue;                         /* más corta que un encabezado  */
        unsigned tipo = (unsigned)(t[12] << 8 | t[13]);  /* EtherType, big-endian     */
        if (filtro && tipo != filtro) continue;

        printf("%s %02x:%02x:%02x:%02x:%02x:%02x -> %02x:%02x:%02x:%02x:%02x:%02x tipo 0x%04x  %zd bytes\n",
               de.sll_pkttype == PACKET_OUTGOING ? "SALE  " : "ENTRA ",  /* ¿la mandé yo? */
               t[6], t[7], t[8], t[9], t[10], t[11],  /* origen                       */
               t[0], t[1], t[2], t[3], t[4], t[5],    /* destino                      */
               tipo, n);
        for (ssize_t i = 0; i < n && i < 64; i++)     /* volcado de los primeros 64   */
            printf("%02x%s", t[i], (i % 16 == 15) ? "\n" : " ");
        printf("\n");
    }
}

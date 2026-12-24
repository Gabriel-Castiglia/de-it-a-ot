/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: raw_enviar.c - armar una trama Ethernet entera y ponerla en el cable.
   Solo en un banco: no lo corras en la red de una máquina en marcha ni en la de la oficina. */
#define _DEFAULT_SOURCE         /* pedir struct ifreq y las demás definiciones de Linux   */
#include <stdio.h>              /* printf, perror                                      */
#include <string.h>             /* memset, memcpy, strncpy, strlen                     */
#include <stdint.h>             /* uint8_t                                             */
#include <unistd.h>             /* close                                               */
#include <sys/socket.h>         /* socket, sendto                                      */
#include <sys/ioctl.h>          /* ioctl: pedirle datos de la tarjeta al sistema       */
#include <net/if.h>             /* if_nametoindex, struct ifreq                        */
#include <linux/if_packet.h>    /* struct sockaddr_ll: dirección de capa 2             */
#include <linux/if_ether.h>     /* ETH_ALEN (6)                                        */
#include <arpa/inet.h>          /* htons                                               */

#define TIPO_PRUEBA 0x88B5      /* EtherType experimental local (capítulo 3)           */

int main(int argc, char *argv[])
{
    if (argc != 2) { fprintf(stderr, "uso: %s TARJETA   (ej. enp3s0)\n", argv[0]); return 1; }

    /* Un socket de paquetes: el programa arma la trama desde la MAC de destino. */
    int s = socket(AF_PACKET, SOCK_RAW, htons(TIPO_PRUEBA));
    if (s < 0) { perror("socket (¿falta sudo?)"); return 1; }

    unsigned idx = if_nametoindex(argv[1]);           /* "enp3s0" -> número de tarjeta */
    if (idx == 0) { perror("if_nametoindex"); return 1; }

    struct ifreq ifr;                                 /* pedido al sistema sobre una tarjeta */
    memset(&ifr, 0, sizeof ifr);
    strncpy(ifr.ifr_name, argv[1], IFNAMSIZ - 1);     /* de cuál tarjeta              */
    if (ioctl(s, SIOCGIFHWADDR, &ifr) < 0) { perror("SIOCGIFHWADDR"); return 1; }  /* su MAC */

    uint8_t t[60];                                    /* 60 = mínimo sin el FCS       */
    memset(t, 0, sizeof t);                           /* el relleno queda en cero     */
    memset(t, 0xFF, 6);                               /* destino: broadcast           */
    memcpy(t + 6, ifr.ifr_hwaddr.sa_data, 6);         /* origen: la MAC de la tarjeta */
    t[12] = TIPO_PRUEBA >> 8;                         /* EtherType en big-endian      */
    t[13] = TIPO_PRUEBA & 0xFF;
    const char *txt = "Hola desde una trama propia";  /* los datos: cualquier cosa    */
    memcpy(t + 14, txt, strlen(txt));

    struct sockaddr_ll a;                             /* a dónde: tarjeta y MAC destino */
    memset(&a, 0, sizeof a);
    a.sll_family = AF_PACKET;
    a.sll_ifindex = (int)idx;                         /* por esta tarjeta             */
    a.sll_halen = ETH_ALEN;                           /* direcciones de 6 bytes       */
    memset(a.sll_addr, 0xFF, 6);                      /* destino (el mismo que en t)  */

    ssize_t n = sendto(s, t, sizeof t, 0, (struct sockaddr *)&a, sizeof a);
    if (n < 0) { perror("sendto"); return 1; }
    printf("enviados %zd bytes por %s (la tarjeta agrega el FCS)\n", n, argv[1]);
    close(s);
    return 0;
}

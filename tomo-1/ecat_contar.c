/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: ecat_contar.c - lo que hace un MainDevice EtherCAT al arrancar, en miniatura:
   manda una lectura "a todos" y cuenta cuántos SubDevices la contestaron.
   Solo en un banco: no se desconecta el MainDevice de una línea en servicio para probarlo. */
#define _DEFAULT_SOURCE
/* Las cabeceras de raw_enviar.c, más sys/time.h.                                    */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/time.h>    /* struct timeval, para el tiempo de espera                */
#include <net/if.h>
#include <linux/if_packet.h>
#include <linux/if_ether.h>
#include <arpa/inet.h>

#define ETHERTYPE_ECAT 0x88A4

int main(int argc, char *argv[])
{
    if (argc != 2) { fprintf(stderr, "uso: %s TARJETA\n", argv[0]); return 1; }

    int s = socket(AF_PACKET, SOCK_RAW, htons(ETHERTYPE_ECAT));   /* solo 0x88A4 */
    if (s < 0) { perror("socket (¿falta sudo?)"); return 1; }
    struct sockaddr_ll a;
    memset(&a, 0, sizeof a);
    a.sll_family = AF_PACKET;
    a.sll_protocol = htons(ETHERTYPE_ECAT);
    a.sll_ifindex = (int)if_nametoindex(argv[1]);
    a.sll_halen = ETH_ALEN;
    memset(a.sll_addr, 0xFF, 6);
    if (bind(s, (struct sockaddr *)&a, sizeof a) < 0) { perror("bind"); return 1; }

    struct ifreq ifr;
    memset(&ifr, 0, sizeof ifr);
    strncpy(ifr.ifr_name, argv[1], IFNAMSIZ - 1);
    if (ioctl(s, SIOCGIFHWADDR, &ifr) < 0) { perror("SIOCGIFHWADDR"); return 1; }

    struct timeval esp = { 0, 100000 };               /* esperar la vuelta 100 ms     */
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &esp, sizeof esp);

    uint8_t t[60];
    memset(t, 0, sizeof t);
    memset(t, 0xFF, 6);                               /* destino: broadcast           */
    memcpy(t + 6, ifr.ifr_hwaddr.sa_data, 6);         /* origen: mi MAC               */
    t[12] = 0x88; t[13] = 0xA4;                       /* EtherType EtherCAT           */
    /* Desde aquí todo es little-endian (capítulo 2).                                 */
    t[14] = 14;   t[15] = 0x10;                       /* encabezado EtherCAT: largo 14,
                                                         tipo 1 en los 4 bits de arriba */
    t[16] = 0x07;                                     /* comando 7 = BRD, lectura a todos */
    t[17] = 0x00;                                     /* índice: número de este pedido */
    t[18] = 0; t[19] = 0;                             /* posición: BRD no elige equipo */
    t[20] = 0x00; t[21] = 0x00;                       /* registro 0x0000 de cada equipo */
    t[22] = 2; t[23] = 0;                             /* leer 2 bytes; último datagrama */
    t[24] = 0; t[25] = 0;                             /* interrupciones: no           */
    /* t[26], t[27]: los 2 bytes de datos, en 0. t[28], t[29]: el contador, en 0.     */

    if (sendto(s, t, sizeof t, 0, (struct sockaddr *)&a, sizeof a) < 0) { perror("sendto"); return 1; }

    for (;;) {
        uint8_t r[1514];
        struct sockaddr_ll de; socklen_t l = sizeof de;
        ssize_t n = recvfrom(s, r, sizeof r, 0, (struct sockaddr *)&de, &l);
        if (n < 0) { printf("no volvió ninguna trama: no hay SubDevices conectados\n"); break; }
        if (de.sll_pkttype == PACKET_OUTGOING) continue;   /* otro socket, con ETH_P_ALL, sí la ve */
        if (n < 30) continue;
        unsigned wkc = (unsigned)(r[28] | r[29] << 8);     /* contador, little-endian */
        printf("volvió la trama: %u SubDevice(s) contestaron; registro 0x0000 = 0x%02x%02x\n",
               wkc, r[27], r[26]);
        break;
    }
    close(s);
    return 0;
}

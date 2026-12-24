/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: mc_recibir.c - anotarse en un grupo multicast y mostrar lo que llega */
#define _DEFAULT_SOURCE   /* pedir también las definiciones de red que no son de C estándar */
/* Las cabeceras de tcp_servidor.c (sin string.h), más la comentada.                 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>  /* struct ip_mreq, IP_ADD_MEMBERSHIP                       */
#include <sys/socket.h>

int main(int argc, char *argv[])
{
    if (argc != 4) {
        fprintf(stderr, "uso: %s GRUPO PUERTO IP_DE_MI_TARJETA\n", argv[0]);
        return 1;
    }
    int s = socket(AF_INET, SOCK_DGRAM, 0), uno = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);  /* varios receptores */

    struct sockaddr_in d = { .sin_family = AF_INET, .sin_port = htons((uint16_t)atoi(argv[2])),
                             .sin_addr.s_addr = htonl(INADDR_ANY) };
    if (bind(s, (struct sockaddr *)&d, sizeof d) < 0) { perror("bind"); return 1; }

    /* Anotarse: el sistema manda el IGMP del capítulo 4 y le pide a la tarjeta que
       acepte la MAC 01:00:5e:... del grupo. */
    struct ip_mreq m;
    inet_pton(AF_INET, argv[1], &m.imr_multiaddr);    /* el grupo, ej. 239.192.1.10   */
    inet_pton(AF_INET, argv[3], &m.imr_interface);    /* por cuál de mis tarjetas     */
    if (setsockopt(s, IPPROTO_IP, IP_ADD_MEMBERSHIP, &m, sizeof m) < 0) {
        perror("IP_ADD_MEMBERSHIP"); return 1;
    }
    printf("anotado en %s\n", argv[1]);

    for (;;) {
        char buf[1500];
        struct sockaddr_in de; socklen_t l = sizeof de;
        ssize_t n = recvfrom(s, buf, sizeof buf, 0, (struct sockaddr *)&de, &l);
        if (n < 0) { perror("recvfrom"); break; }
        char ip[INET_ADDRSTRLEN];
        printf("%zd bytes de %s\n", n, inet_ntop(AF_INET, &de.sin_addr, ip, sizeof ip));
    }
    return 0;                         /* al terminar el programa, el sistema se desanota */
}

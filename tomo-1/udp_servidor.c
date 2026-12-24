/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: udp_servidor.c - devuelve cada datagrama a quien lo mandó */
/* Las mismas cabeceras de tcp_servidor.c.                                           */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

int main(int argc, char *argv[])
{
    int puerto = (argc > 1) ? atoi(argv[1]) : 5001;
    int s = socket(AF_INET, SOCK_DGRAM, 0);           /* SOCK_DGRAM = UDP             */
    if (s < 0) { perror("socket"); return 1; }

    struct sockaddr_in d = { .sin_family = AF_INET, .sin_port = htons((uint16_t)puerto),
                             .sin_addr.s_addr = htonl(INADDR_ANY) };
    if (bind(s, (struct sockaddr *)&d, sizeof d) < 0) { perror("bind"); return 1; }
    printf("UDP: escuchando en el puerto %d\n", puerto);

    for (;;) {                                        /* sin listen ni accept: buzón  */
        char buf[1500];
        struct sockaddr_in de;                        /* recvfrom anota el remitente  */
        socklen_t largo = sizeof de;
        ssize_t n = recvfrom(s, buf, sizeof buf, 0, (struct sockaddr *)&de, &largo);
        if (n < 0) { perror("recvfrom"); continue; }
        /* Contestar a la misma dirección y puerto de donde vino. */
        if (sendto(s, buf, (size_t)n, 0, (struct sockaddr *)&de, largo) < 0) perror("sendto");
    }
}

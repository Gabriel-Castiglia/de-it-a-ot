/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 25_mcast.c - Qué direcciones multicast usa por defecto un equipo EtherNet/IP.
 *
 * El algoritmo de la especificación (EtherNet/IP, objeto TCP/IP, atributo 9) parte de
 * la dirección base 239.192.1.0 y reparte bloques de 32 direcciones según el número
 * de host (la parte de la IP que no cubre la máscara).
 *
 * Uso:  ./25_mcast <ip> <mascara>        ej.: ./25_mcast 192.0.2.10 255.255.255.0
 * Compilar: gcc -std=c11 -Wall -Wextra -O2 25_mcast.c -o 25_mcast
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <arpa/inet.h>

#define CIP_MCAST_BASE 0xEFC00100u   /* 239.192.1.0 */
#define CIP_MCAST_NUM  32u           /* direcciones por equipo, por defecto */

static void imprimir(const char *rotulo, uint32_t ip)   /* ip en orden de host */
{
    struct in_addr a = { .s_addr = htonl(ip) };          /* inet_ntop quiere orden de red */
    char txt[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &a, txt, sizeof txt);
    printf("%s %s (0x%08X)\n", rotulo, txt, (unsigned)ip);
}

int main(int argc, char **argv)
{
    struct in_addr ip, masc;
    if (argc != 3 || inet_pton(AF_INET, argv[1], &ip) != 1 || inet_pton(AF_INET, argv[2], &masc) != 1) {
        fprintf(stderr, "uso: %s <ip> <mascara>\n", argv[0]);
        return 2;
    }
    uint32_t h_ip = ntohl(ip.s_addr), h_m = ntohl(masc.s_addr);
    uint32_t host = h_ip & ~h_m;                  /* número de host dentro de la subred */
    uint32_t indice = (host - 1) & 0x3FF;         /* solo 10 bits: 1024 bloques posibles */
    uint32_t inicio = CIP_MCAST_BASE + indice * CIP_MCAST_NUM;

    printf("número de host         %u\n", (unsigned)host);
    printf("índice de bloque       %u (de 0 a 1023)\n", (unsigned)indice);
    imprimir("primera multicast     ", inicio);     /* rótulos con el mismo ancho */
    imprimir("última multicast      ", inicio + CIP_MCAST_NUM - 1);
    return 0;
}

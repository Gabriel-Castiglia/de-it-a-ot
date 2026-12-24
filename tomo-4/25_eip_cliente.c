/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 25_eip_cliente.c - Un originador EtherNet/IP mínimo: ListIdentity por UDP y
 * mensajería explícita no conectada (RegisterSession + SendRRData) por TCP.
 *
 * Uso:  ./25_eip_cliente <ip> [puerto] [prefijo]
 *       Con prefijo, deja <prefijo>_udp.txt y <prefijo>_tcp.txt con cada mensaje en el
 *       formato que lee text2pcap -D (I = entrante, O = saliente), para abrirlos en Wireshark.
 *       Escribe un atributo y manda un servicio que no existe: solo contra 25_eip_target o
 *       un equipo de banco, nunca contra uno que gobierna una máquina.
 * Compilar: gcc -std=c11 -Wall -Wextra -O2 25_eip_cliente.c -o 25_eip_cliente
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <poll.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t le32(const uint8_t *p) { return (uint32_t)le16(p) | ((uint32_t)le16(p + 2) << 16); }
static void pon16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void pon32(uint8_t *p, uint32_t v) { pon16(p, (uint16_t)v); pon16(p + 2, (uint16_t)(v >> 16)); }

static FILE *f_udp, *f_tcp;      /* volcados para text2pcap (pueden ser NULL) */
static uint32_t contexto = 0;    /* Sender Context: uno distinto por pedido */

static void volcar(FILE *f, char dir, const uint8_t *b, size_t n)
{
    if (!f) return;
    fprintf(f, "%c\n", dir);                     /* I u O antes de cada paquete */
    for (size_t i = 0; i < n; i++) {
        if (i % 16 == 0)                         /* cada renglón empieza con su offset */
            fprintf(f, "%s%06zx", i ? "\n" : "", i);
        fprintf(f, " %02x", b[i]);
    }
    fprintf(f, "\n");
}

/* Encabezado de encapsulación: 24 bytes, siempre los mismos campos. */
static void encabezado(uint8_t *m, uint16_t cmd, uint16_t largo, uint32_t sesion)
{
    memset(m, 0, 24);
    pon16(m, cmd);                               /* comando */
    pon16(m + 2, largo);                         /* largo de lo que sigue al encabezado */
    pon32(m + 4, sesion);                        /* session handle */
    /* m+8: estado (0 en los pedidos) */
    pon32(m + 12, ++contexto);                   /* sender context: el target lo devuelve igual */
    /* m+20: opciones (0) */
}

static int leer_exacto(int s, uint8_t *b, size_t n)
{
    for (size_t h = 0; h < n; ) {
        ssize_t k = recv(s, b + h, n - h, 0);
        if (k <= 0) return -1;
        h += (size_t)k;
    }
    return 0;
}

/* Manda un mensaje por TCP y espera la respuesta completa; devuelve su largo total. */
static int ida_y_vuelta(int s, const uint8_t *m, size_t n, uint8_t *r, size_t max)
{
    volcar(f_tcp, 'O', m, n);
    if (send(s, m, n, MSG_NOSIGNAL) != (ssize_t)n) return -1;
    if (leer_exacto(s, r, 24) < 0 || 24u + le16(r + 2) > max || leer_exacto(s, r + 24, le16(r + 2)) < 0)
        return -1;
    volcar(f_tcp, 'I', r, 24u + le16(r + 2));
    return 24 + le16(r + 2);
}

static void list_identity(const struct sockaddr_in *dst)
{
    uint8_t m[24], r[600];
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    encabezado(m, 0x0063, 0, 0);                 /* ListIdentity: sin datos, sin sesión */
    volcar(f_udp, 'O', m, 24);
    sendto(s, m, 24, 0, (const struct sockaddr *)dst, sizeof *dst);
    struct pollfd pf = { s, POLLIN, 0 };
    if (poll(&pf, 1, 1000) <= 0) { printf("ListIdentity: nadie contestó en 1 s\n"); close(s); return; }
    ssize_t k = recv(s, r, sizeof r, 0);
    close(s);
    if (k < 24 + 6 + 34) { printf("ListIdentity: respuesta corta\n"); return; }
    volcar(f_udp, 'I', r, (size_t)k);
    const uint8_t *d = r + 24 + 6;               /* tras el encabezado, cuenta, tipo y largo */
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, d + 6, ip, sizeof ip);    /* sockaddr: big-endian, como en un socket */
    printf("ListIdentity: ítem 0x%04X, %u bytes\n", le16(r + 26), le16(r + 28));
    printf("  socket anunciado  %s:%u\n", ip, (unsigned)((d[4] << 8) | d[5]));
    printf("  fabricante 0x%04X  tipo 0x%04X  producto 0x%04X  revisión %u.%u\n",
           le16(d + 18), le16(d + 20), le16(d + 22), d[24], d[25]);
    printf("  estado 0x%04X  serie 0x%08X  nombre \"%.*s\"  estado del equipo %u\n",
           le16(d + 26), (unsigned)le32(d + 28), d[32], (const char *)(d + 33), d[33 + d[32]]);
}

/* Un pedido CIP por SendRRData: ítem de dirección nula + ítem de datos no conectados. */
static void pedido(int s, uint32_t ses, const uint8_t *cip, size_t n)
{
    uint8_t m[128], r[600];
    encabezado(m, 0x006F, (uint16_t)(16 + n), ses);
    memset(m + 24, 0, 6); pon16(m + 30, 2);      /* interface handle (0 = CIP), timeout, dos ítems */
    pon16(m + 32, 0x0000); pon16(m + 34, 0);     /* dirección nula: no hay conexión */
    pon16(m + 36, 0x00B2); pon16(m + 38, (uint16_t)n);   /* datos no conectados */
    memcpy(m + 40, cip, n);
    printf("> ctx %u  CIP:", (unsigned)contexto);
    for (size_t i = 0; i < n; i++) printf(" %02X", cip[i]);
    int k = ida_y_vuelta(s, m, 40 + n, r, sizeof r);
    if (k < 24) { printf("\n  sin respuesta\n"); return; }
    if (le32(r + 8) != 0) {                      /* falló la ENCAPSULACIÓN, no CIP */
        printf("\n< estado de encapsulación 0x%04X (no llegó a CIP)\n", (unsigned)le32(r + 8));
        return;
    }
    if (k < 44) { printf("\n  respuesta CIP cortada\n"); return; }
    const uint8_t *c = r + 40;                   /* la respuesta CIP del Message Router */
    printf("\n< ctx %u  CIP:", (unsigned)le32(r + 12));
    for (int i = 0; i < k - 40 && i < 24; i++) printf(" %02X", c[i]);
    printf("   -> estado general 0x%02X\n", c[2]);
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "uso: %s <ip> [puerto] [prefijo]\n", argv[0]); return 2; }
    struct sockaddr_in dst = { .sin_family = AF_INET,
                               .sin_port = htons((uint16_t)(argc > 2 ? atoi(argv[2]) : 44818)) };
    if (inet_pton(AF_INET, argv[1], &dst.sin_addr) != 1) { fprintf(stderr, "ip inválida\n"); return 2; }
    if (argc > 3) {
        char n[256];
        snprintf(n, sizeof n, "%s_udp.txt", argv[3]); f_udp = fopen(n, "w");
        snprintf(n, sizeof n, "%s_tcp.txt", argv[3]); f_tcp = fopen(n, "w");
    }

    list_identity(&dst);                         /* 1. ¿quién eres? (UDP, sin sesión) */

    int s = socket(AF_INET, SOCK_STREAM, 0);     /* 2. sesión TCP */
    if (connect(s, (struct sockaddr *)&dst, sizeof dst) < 0) { perror("connect"); return 1; }
    uint8_t m[28], r[600];
    encabezado(m, 0x0065, 4, 0);
    pon16(m + 24, 1); pon16(m + 26, 0);          /* versión de protocolo 1, opciones 0 */
    if (ida_y_vuelta(s, m, 28, r, sizeof r) < 0 || le32(r + 8)) { printf("RegisterSession falló\n"); return 1; }
    uint32_t ses = le32(r + 4);
    printf("RegisterSession: sesión 0x%08X\n", (unsigned)ses);

    static const uint8_t p1[] = { 0x0E, 0x03, 0x20, 0x01, 0x24, 0x01, 0x30, 0x01 };  /* attr 1 */
    static const uint8_t p2[] = { 0x0E, 0x03, 0x20, 0x01, 0x24, 0x01, 0x30, 0x07 };  /* attr 7 */
    static const uint8_t p3[] = { 0x0E, 0x03, 0x20, 0x01, 0x24, 0x01, 0x30, 0x19 };  /* attr 25 */
    static const uint8_t p4[] = { 0x0E, 0x03, 0x20, 0xF5, 0x24, 0x01, 0x30, 0x08 };  /* TCP/IP */
    static const uint8_t p5[] = { 0x10, 0x03, 0x20, 0x01, 0x24, 0x01, 0x30, 0x07, 0x01, 0x41 };
    static const uint8_t p6[] = { 0x4B, 0x02, 0x20, 0x01, 0x24, 0x01 };              /* 0x4B */
    pedido(s, ses, p1, sizeof p1);
    pedido(s, ses, p2, sizeof p2);
    pedido(s, ses, p3, sizeof p3);
    pedido(s, ses, p4, sizeof p4);
    pedido(s, ses, p5, sizeof p5);
    pedido(s, ses, p6, sizeof p6);
    pedido(s, ses + 1, p1, sizeof p1);           /* a propósito: sesión equivocada */

    encabezado(m, 0x0066, 0, ses);               /* 3. cerrar la sesión (sin respuesta) */
    volcar(f_tcp, 'O', m, 24);
    send(s, m, 24, MSG_NOSIGNAL);
    close(s);
    if (f_udp) fclose(f_udp);
    if (f_tcp) fclose(f_tcp);
    return 0;
}

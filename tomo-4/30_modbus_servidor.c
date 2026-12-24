/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 30_modbus_servidor.c
 * Un servidor Modbus TCP mínimo, sin bibliotecas: 100 coils y 100 holding registers en
 * memoria, funciones 01, 03, 05, 06 y 16, y las excepciones 01, 02 y 03 (sección 7.4).
 * Atiende hasta 8 clientes a la vez con poll() (sección 5.7 del tomo 1).
 *
 * Uso:   ./30_modbus_servidor <puerto>       (502 necesita privilegios; para probar, 1502)
 * Compilar: gcc -std=c11 -Wall -Wextra -Wpedantic -O2 30_modbus_servidor.c -o 30_modbus_servidor
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <poll.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>                       /* struct timeval */

#define N_COILS 100
#define N_REGS  100
#define MAX_CLIENTES 8

static uint8_t  coils[N_COILS];             /* un byte por coil: simple, aunque gaste memoria */
static uint16_t regs[N_REGS];               /* holding registers: 16 bits cada uno */

static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }

/* TCP es un flujo (sección 5.5 del tomo 1): hay que insistir hasta tener 'len' bytes */
static int recv_todo(int fd, uint8_t *buf, size_t len)
{
    for (size_t hecho = 0; hecho < len; ) {
        ssize_t r = recv(fd, buf + hecho, len - hecho, 0);
        if (r <= 0) return -1;              /* 0: el cliente cerró; -1: error o plazo vencido */
        hecho += (size_t)r;
    }
    return 0;
}

/* Procesa un PDU (función + datos) y escribe la respuesta en 'res'. Devuelve su largo. */
static size_t atender(const uint8_t *pdu, size_t len, uint8_t *res)
{
    uint8_t fc = pdu[0];
    uint8_t exc = 0;                        /* código de excepción, 0 = sin error */
    size_t n = 0;
    uint16_t dir = len >= 3 ? be16(pdu + 1) : 0;
    uint16_t cant = len >= 5 ? be16(pdu + 3) : 0;

    switch (fc) {
    case 0x01:                              /* Read Coils */
        if (len != 5 || cant < 1 || cant > 2000) { exc = 3; break; }
        if ((uint32_t)dir + cant > N_COILS)      { exc = 2; break; }
        res[n++] = fc;
        res[n++] = (uint8_t)((cant + 7) / 8);   /* bytes que siguen: 8 coils por byte */
        memset(res + n, 0, res[1]);
        for (uint16_t i = 0; i < cant; i++)     /* el primer coil va en el bit 0 */
            if (coils[dir + i]) res[n + i / 8] |= (uint8_t)(1u << (i % 8));
        n += res[1];
        break;
    case 0x03:                              /* Read Holding Registers */
        if (len != 5 || cant < 1 || cant > 125) { exc = 3; break; }
        if ((uint32_t)dir + cant > N_REGS)      { exc = 2; break; }
        res[n++] = fc;
        res[n++] = (uint8_t)(cant * 2);
        for (uint16_t i = 0; i < cant; i++, n += 2) put16(res + n, regs[dir + i]);
        break;
    case 0x05:                              /* Write Single Coil: FF00 = 1, 0000 = 0 */
        if (len != 5 || (cant != 0xFF00 && cant != 0x0000)) { exc = 3; break; }
        if (dir >= N_COILS) { exc = 2; break; }
        coils[dir] = cant == 0xFF00;
        memcpy(res, pdu, 5); n = 5;         /* la respuesta es eco del pedido */
        break;
    case 0x06:                              /* Write Single Register */
        if (len != 5) { exc = 3; break; }
        if (dir >= N_REGS) { exc = 2; break; }
        regs[dir] = cant;                   /* aquí "cant" es el valor a escribir */
        memcpy(res, pdu, 5); n = 5;
        break;
    case 0x10: {                            /* Write Multiple Registers */
        if (len < 6 || cant < 1 || cant > 123 || pdu[5] != cant * 2 || len != 6u + pdu[5]) { exc = 3; break; }
        if ((uint32_t)dir + cant > N_REGS) { exc = 2; break; }
        for (uint16_t i = 0; i < cant; i++) regs[dir + i] = be16(pdu + 6 + 2 * i);
        memcpy(res, pdu, 5); n = 5;         /* responde función, dirección y cantidad */
        break;
    }
    default:
        exc = 1;                            /* Illegal Function */
    }
    if (exc) {                              /* respuesta de excepción: función | 0x80 */
        res[0] = (uint8_t)(fc | 0x80);
        res[1] = exc;
        n = 2;
    }
    return n;
}

/* Lee un pedido completo (MBAP + PDU) de un cliente y contesta. -1 si hay que cerrarlo. */
static int un_pedido(int fd)
{
    uint8_t adu[260], res[260];             /* 260 bytes: el ADU más largo de Modbus TCP */
    if (recv_todo(fd, adu, 7) < 0) return -1;           /* el encabezado MBAP */
    uint16_t largo = be16(adu + 4);         /* bytes que siguen: unidad + PDU */
    if (be16(adu + 2) != 0 || largo < 2 || largo > 254) return -1;  /* no es Modbus: cortar */
    if (recv_todo(fd, adu + 7, largo - 1u) < 0) return -1;
    size_t n = atender(adu + 7, largo - 1u, res + 7);
    memcpy(res, adu, 4);                    /* misma transacción y protocolo que el pedido */
    put16(res + 4, (uint16_t)(n + 1));      /* largo = unidad + PDU de respuesta */
    res[6] = adu[6];                        /* misma unidad */
    printf("pedido: transacción %u, unidad %u, función 0x%02X -> %s\n", be16(adu), adu[6],
           adu[7], (res[7] & 0x80) ? "excepción" : "ok");
    fflush(stdout);
    return send(fd, res, 7 + n, MSG_NOSIGNAL) == (ssize_t)(7 + n) ? 0 : -1;
}

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "uso: %s <puerto>\n", argv[0]); return 2; }
    for (int i = 0; i < N_REGS; i++) regs[i] = (uint16_t)(i * 10);   /* valores reconocibles */

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    int uno = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);     /* reiniciar sin esperar */
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)atoi(argv[1]));
    a.sin_addr.s_addr = htonl(INADDR_ANY);  /* todas las interfaces */
    if (bind(srv, (struct sockaddr *)&a, sizeof a) < 0 || listen(srv, 4) < 0) {
        perror("bind/listen"); return 1;
    }
    printf("escuchando en el puerto %s\n", argv[1]); fflush(stdout);

    struct pollfd fds[1 + MAX_CLIENTES];
    int nfds = 1;
    fds[0].fd = srv; fds[0].events = POLLIN;
    for (;;) {
        if (poll(fds, (nfds_t)nfds, -1) < 0) { perror("poll"); return 1; }
        if (fds[0].revents & POLLIN) {      /* un cliente nuevo */
            int c = accept(srv, NULL, NULL);
            if (c >= 0 && nfds < 1 + MAX_CLIENTES) {
                struct timeval plazo = { .tv_sec = 2 };   /* medio pedido no frena a los demás para siempre */
                setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &plazo, sizeof plazo);
                fds[nfds++] = (struct pollfd){.fd = c, .events = POLLIN};
            } else if (c >= 0) close(c);      /* sin lugar: se rechaza */
        }
        for (int i = 1; i < nfds; i++) {
            if (!(fds[i].revents & (POLLIN | POLLHUP | POLLERR))) continue;
            if (un_pedido(fds[i].fd) < 0) { /* cerró o mandó basura: se libera el lugar */
                close(fds[i].fd);
                fds[i] = fds[--nfds];
                i--;
            }
        }
    }
}

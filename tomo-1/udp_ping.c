/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: udp_ping.c - mide ida y vuelta de datagramas UDP: mínimo, promedio y máximo */
#define _POSIX_C_SOURCE 200809L   /* pedir las funciones POSIX de tiempo (clock_gettime) */
/* Las cabeceras de tcp_servidor.c, más las tres nuevas.                             */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>      /* también memcmp                                          */
#include <stdint.h>      /* uint8_t, uint32_t                                       */
#include <time.h>       /* clock_gettime, nanosleep                                */
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>    /* struct timeval, para el tiempo de espera                */

/* Tiempo actual en microsegundos, de un reloj que nunca va para atrás. */
static double ahora_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);               /* MONOTONIC: no lo cambia la hora */
    return t.tv_sec * 1e6 + t.tv_nsec / 1e3;          /* segundos y nanos -> micros    */
}

int main(int argc, char *argv[])
{
    if (argc != 4) { fprintf(stderr, "uso: %s IP PUERTO CANTIDAD\n", argv[0]); return 1; }
    int cantidad = atoi(argv[3]);

    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in d = { .sin_family = AF_INET, .sin_port = htons((uint16_t)atoi(argv[2])) };
    if (s < 0) { perror("socket"); return 1; }
    if (inet_pton(AF_INET, argv[1], &d.sin_addr) != 1) {      /* 0: no es una IP (no toca errno) */
        fprintf(stderr, "dirección inválida: %s\n", argv[1]); return 1;
    }

    /* connect() en UDP no manda nada: solo fija el destino y filtra lo que se recibe. */
    if (connect(s, (struct sockaddr *)&d, sizeof d) < 0) { perror("connect"); return 1; }

    struct timeval espera = { .tv_sec = 0, .tv_usec = 200000 };    /* 200 ms como máximo */
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &espera, sizeof espera);

    double min = 1e9, max = 0, suma = 0;
    int ok = 0, perdidos = 0;
    for (uint32_t i = 0; i < (uint32_t)cantidad; i++) {
        uint8_t msg[4] = { (uint8_t)(i >> 24), (uint8_t)(i >> 16),  /* número de envío,  */
                           (uint8_t)(i >> 8), (uint8_t)i };          /* en big-endian      */
        double t0 = ahora_us();
        send(s, msg, sizeof msg, 0);                  /* con connect, send alcanza    */
        uint8_t r[4];
        ssize_t n;
        do n = recv(s, r, sizeof r, 0);               /* espera hasta 200 ms...       */
        while (n == 4 && memcmp(r, msg, 4) != 0);     /* ...y salta respuestas viejas  */
        double dt = ahora_us() - t0;
        if (n == 4) {                                 /* llegó la respuesta a ESTE    */
            ok++; suma += dt;
            if (dt < min) min = dt;
            if (dt > max) max = dt;
        } else {
            perdidos++;                               /* venció el plazo: perdido     */
        }
        struct timespec pausa = { 0, 10 * 1000 * 1000 };   /* 10 ms entre envíos     */
        nanosleep(&pausa, NULL);
    }
    if (ok) printf("%d respuestas, %d perdidas: min %.1f us, prom %.1f us, max %.1f us\n",
                   ok, perdidos, min, suma / ok, max);
    else    printf("ninguna respuesta (%d perdidas)\n", perdidos);
    close(s);
    return 0;
}

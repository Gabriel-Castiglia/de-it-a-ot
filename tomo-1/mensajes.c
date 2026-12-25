/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: mensajes.c - mensajes con largo delante sobre TCP (servidor y cliente) */
/* Las cabeceras de tcp_servidor.c, más las tres nuevas.                             */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>       /* también memcpy y strcmp                                */
#include <stdint.h>       /* uint8_t: un byte sin signo                             */
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>   /* IPPROTO_TCP                                            */
#include <netinet/tcp.h>  /* TCP_NODELAY                                            */
#include <sys/socket.h>

/* Leer EXACTAMENTE n bytes: recv() puede devolver menos, así que se repite.
   Devuelve 1 si los juntó, 0 si el otro cerró antes, -1 si hubo error. */
static int recibir_exacto(int s, uint8_t *buf, size_t n)
{
    size_t total = 0;
    while (total < n) {
        ssize_t k = recv(s, buf + total, n - total, 0);   /* pedir lo que falta       */
        if (k == 0) return 0;                             /* cerró a mitad de mensaje */
        if (k < 0) return -1;
        total += (size_t)k;
    }
    return 1;
}

static int enviar_todo(int s, const uint8_t *buf, size_t n)
{
    while (n > 0) {
        ssize_t k = send(s, buf, n, MSG_NOSIGNAL);
        if (k < 0) return -1;
        buf += k; n -= (size_t)k;
    }
    return 0;
}

/* Un mensaje = 2 bytes de largo en big-endian + el contenido. Se arma en UN solo
   búfer y se manda con UNA llamada, para no partirlo (Nagle, capítulo 4). */
static int enviar_mensaje(int s, const char *txt)
{
    uint8_t buf[2 + 512];
    size_t n = strlen(txt);
    if (n > 512) return -1;                           /* este protocolo no admite más */
    buf[0] = (uint8_t)(n >> 8);                       /* largo, byte alto             */
    buf[1] = (uint8_t)n;                              /* largo, byte bajo             */
    memcpy(buf + 2, txt, n);                          /* el contenido detrás          */
    return enviar_todo(s, buf, 2 + n);
}

/* Recibir un mensaje completo en 'txt' (de 'cap' bytes de capacidad). */
static int recibir_mensaje(int s, char *txt, size_t cap)
{
    uint8_t cab[2];
    int r = recibir_exacto(s, cab, 2);                /* primero, los 2 bytes de largo */
    if (r <= 0) return r;
    size_t n = ((size_t)cab[0] << 8) | cab[1];        /* armar el largo (capítulo 2)  */
    if (n >= cap) return -1;                          /* no entra: mensaje inválido   */
    r = recibir_exacto(s, (uint8_t *)txt, n);         /* después, exactamente n bytes */
    if (r <= 0) return r;
    txt[n] = '\0';
    return 1;
}

int main(int argc, char *argv[])
{
    if (argc < 3) {
        fprintf(stderr, "uso: %s servidor PUERTO | %s cliente IP PUERTO\n", argv[0], argv[0]);
        return 1;
    }
    char txt[600];

    if (strcmp(argv[1], "servidor") == 0) {           /* strcmp == 0: textos iguales  */
        int srv = socket(AF_INET, SOCK_STREAM, 0), uno = 1;
        setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);
        /* Inicializador con nombres de campo: los campos que no se nombran quedan en 0. */
        struct sockaddr_in d = { .sin_family = AF_INET,
                                 .sin_port = htons((uint16_t)atoi(argv[2])),
                                 .sin_addr.s_addr = htonl(INADDR_ANY) };
        if (bind(srv, (struct sockaddr *)&d, sizeof d) < 0 || listen(srv, 4) < 0) {
            perror("bind/listen"); return 1;
        }
        int con = accept(srv, NULL, NULL);            /* NULL: no nos interesa quién es */
        if (con < 0) { perror("accept"); return 1; }
        while (recibir_mensaje(con, txt, sizeof txt) == 1) {
            printf("mensaje: \"%s\"\n", txt);
            char resp[64];
            snprintf(resp, sizeof resp, "recibí %zu bytes", strlen(txt)); /* armar texto */
            if (enviar_mensaje(con, resp) < 0) break;
        }
        close(con); close(srv);
    } else if (argc == 4) {                           /* modo cliente                 */
        int s = socket(AF_INET, SOCK_STREAM, 0), uno = 1;
        setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &uno, sizeof uno);   /* sin Nagle      */
        struct sockaddr_in d = { .sin_family = AF_INET, .sin_port = htons((uint16_t)atoi(argv[3])) };
        if (inet_pton(AF_INET, argv[2], &d.sin_addr) != 1) {
            fprintf(stderr, "dirección inválida: %s\n", argv[2]); return 1;
        }
        if (connect(s, (struct sockaddr *)&d, sizeof d) < 0) { perror("connect"); return 1; }
        const char *pedidos[] = { "leer 0 2", "escribir 5 100", "leer 5 1" };
        for (int i = 0; i < 3; i++)                   /* tres mensajes, uno tras otro, */
            enviar_mensaje(s, pedidos[i]);            /* sin esperar respuesta         */
        for (int i = 0; i < 3; i++)                   /* y después las tres respuestas */
            if (recibir_mensaje(s, txt, sizeof txt) == 1) printf("respuesta: %s\n", txt);
        close(s);
    }
    return 0;
}

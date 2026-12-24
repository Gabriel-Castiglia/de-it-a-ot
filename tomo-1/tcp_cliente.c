/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: tcp_cliente.c - manda un texto a un servidor TCP y muestra la respuesta */
#include <stdio.h>       /* printf, fprintf, perror                                 */
#include <stdlib.h>      /* atoi                                                    */
#include <string.h>      /* strlen, memset                                          */
#include <unistd.h>      /* close                                                   */
#include <arpa/inet.h>   /* inet_pton: texto -> dirección binaria                   */
#include <sys/socket.h>  /* socket, connect, send, recv                             */

int main(int argc, char *argv[])
{
    if (argc != 4) {                                  /* programa, IP, puerto, texto  */
        fprintf(stderr, "uso: %s IP PUERTO TEXTO\n", argv[0]);  /* stderr: los errores */
        return 1;
    }

    int s = socket(AF_INET, SOCK_STREAM, 0);          /* la misma clase de ventanilla */
    if (s < 0) { perror("socket"); return 1; }

    struct sockaddr_in srv;                           /* a dónde queremos ir          */
    memset(&srv, 0, sizeof srv);
    srv.sin_family = AF_INET;
    srv.sin_port = htons((uint16_t)atoi(argv[2]));
    if (inet_pton(AF_INET, argv[1], &srv.sin_addr) != 1) {   /* "192.0.2.10" -> 4 bytes */
        fprintf(stderr, "dirección inválida: %s\n", argv[1]);
        return 1;
    }

    /* connect() hace el saludo de tres pasos del capítulo 4. Bloquea hasta que
       termina: bien, rechazado (RST) o sin respuesta (tiempo agotado). */
    if (connect(s, (struct sockaddr *)&srv, sizeof srv) < 0) { perror("connect"); return 1; }

    size_t largo = strlen(argv[3]);                   /* bytes del texto, sin el 0    */
    if (send(s, argv[3], largo, 0) != (ssize_t)largo) { perror("send"); return 1; }

    /* El eco puede llegar en varios pedazos: leer hasta juntar 'largo' bytes. */
    char buf[1024];
    size_t recibidos = 0;
    while (recibidos < largo && recibidos < sizeof buf - 1) {
        ssize_t n = recv(s, buf + recibidos, sizeof buf - 1 - recibidos, 0);
        if (n <= 0) { if (n < 0) perror("recv"); break; }   /* 0 = el servidor cerró */
        recibidos += (size_t)n;
    }
    buf[recibidos] = '\0';                            /* terminar el texto para printf */
    printf("respuesta (%zu bytes): %s\n", recibidos, buf);   /* %zu: un size_t        */

    close(s);                                         /* manda FIN: cierre ordenado   */
    return 0;
}

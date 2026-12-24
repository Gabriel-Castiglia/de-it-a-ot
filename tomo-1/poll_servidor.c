/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: poll_servidor.c - servidor de eco que atiende muchos clientes con un hilo */
/* Las cabeceras de tcp_servidor.c, más poll.h.                                      */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <poll.h>        /* poll, struct pollfd                                     */
#include <arpa/inet.h>
#include <sys/socket.h>

#define MAX 64                                        /* clientes como máximo         */

int main(int argc, char *argv[])
{
    int puerto = (argc > 1) ? atoi(argv[1]) : 5000, uno = 1;
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);
    struct sockaddr_in d = { .sin_family = AF_INET, .sin_port = htons((uint16_t)puerto),
                             .sin_addr.s_addr = htonl(INADDR_ANY) };
    if (bind(srv, (struct sockaddr *)&d, sizeof d) < 0 || listen(srv, 16) < 0) {
        perror("bind/listen"); return 1;
    }

    /* La lista que mira poll(): cada elemento es un socket y qué eventos interesan.
       El elemento 0 es siempre el socket que escucha. */
    struct pollfd fds[MAX + 1];
    int n = 1;                                        /* cuántos elementos se usan    */
    fds[0].fd = srv;
    fds[0].events = POLLIN;                           /* POLLIN: "hay algo para leer" */

    for (;;) {
        /* Dormir hasta que algún socket tenga algo. -1 = sin límite de tiempo. */
        if (poll(fds, (nfds_t)n, -1) < 0) { perror("poll"); return 1; }

        if (fds[0].revents & POLLIN) {                /* revents: lo que pasó de verdad */
            int c = accept(srv, NULL, NULL);          /* en el que escucha, "algo para
                                                         leer" es un cliente nuevo     */
            if (c >= 0 && n <= MAX) {
                fds[n].fd = c; fds[n].events = POLLIN; fds[n].revents = 0; n++;
                printf("cliente nuevo (%d conectados)\n", n - 1);
            } else if (c >= 0) {
                close(c);                             /* lleno: se lo rechaza         */
            }
        }
        for (int i = 1; i < n; i++) {                 /* revisar cada cliente         */
            if (!(fds[i].revents & (POLLIN | POLLERR | POLLHUP))) continue;
            char buf[1024];
            ssize_t k = recv(fds[i].fd, buf, sizeof buf, 0);  /* no bloquea: hay datos  */
            if (k > 0) {
                send(fds[i].fd, buf, (size_t)k, MSG_NOSIGNAL);  /* eco (sección 5.7)  */
            } else {                                  /* 0 = cerró; <0 = error        */
                close(fds[i].fd);
                fds[i] = fds[n - 1];                  /* tapar el hueco con el último */
                n--; i--;                             /* y revisar de nuevo esta posición */
                printf("cliente cerró (%d conectados)\n", n - 1);
            }
        }
    }
}

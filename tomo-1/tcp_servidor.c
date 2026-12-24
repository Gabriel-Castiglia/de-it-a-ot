/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: tcp_servidor.c - servidor TCP de eco: devuelve todo lo que recibe */
#include <stdio.h>       /* printf, perror                                          */
#include <stdlib.h>      /* atoi: texto a número                                    */
#include <string.h>      /* memset: llenar memoria con un valor                     */
#include <unistd.h>      /* close                                                   */
#include <arpa/inet.h>   /* htons, htonl, ntohs, inet_ntop, struct sockaddr_in      */
#include <sys/socket.h>  /* socket, bind, listen, accept, recv, send                */

/* Manda los 'n' bytes de 'buf' por el socket 's', aunque send() los acepte por
   partes. Devuelve 0 si salió todo, -1 si hubo error. Los tres parámetros los
   pone quien la llama: el socket de la conexión, el búfer y cuántos bytes tiene. */
static int enviar_todo(int s, const char *buf, size_t n)
{
    while (n > 0) {                                   /* mientras falte mandar algo   */
        ssize_t k = send(s, buf, n, MSG_NOSIGNAL);    /* k = cuántos aceptó esta vez  */
        if (k < 0) return -1;                         /* error: la conexión se cayó   */
        buf += k;                                     /* avanzar en el búfer...       */
        n -= (size_t)k;                               /* ...y descontar lo mandado    */
    }
    return 0;
}

int main(int argc, char *argv[])
{
    int puerto = (argc > 1) ? atoi(argv[1]) : 5000;   /* puerto por argumento, o 5000 */

    /* 1. Abrir la ventanilla: un socket IPv4 (AF_INET) de flujo (SOCK_STREAM = TCP). */
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) { perror("socket"); return 1; }      /* perror explica el error      */

    /* Permitir reusar el puerto enseguida al reiniciar el programa (sección 5.9). */
    int uno = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);

    /* 2. Poner el cartel: en qué dirección y puerto atiende. */
    struct sockaddr_in dir;                           /* dirección IPv4 + puerto      */
    memset(&dir, 0, sizeof dir);                      /* todo en cero primero         */
    dir.sin_family = AF_INET;                         /* es una dirección IPv4        */
    dir.sin_addr.s_addr = htonl(INADDR_ANY);          /* cualquier IP de este equipo  */
    dir.sin_port = htons((uint16_t)puerto);           /* el puerto, en orden de red   */
    if (bind(srv, (struct sockaddr *)&dir, sizeof dir) < 0) { perror("bind"); return 1; }

    /* 3. Empezar a atender: hasta 8 clientes pueden esperar en la fila. */
    if (listen(srv, 8) < 0) { perror("listen"); return 1; }
    printf("escuchando en el puerto %d\n", puerto);

    for (;;) {                                        /* atender clientes para siempre */
        /* 4. Esperar a un cliente. accept() devuelve un socket NUEVO para él. */
        struct sockaddr_in cli;                       /* aquí accept() anota quién es */
        socklen_t largo = sizeof cli;                 /* cuánto lugar le damos        */
        int con = accept(srv, (struct sockaddr *)&cli, &largo);
        if (con < 0) { perror("accept"); continue; }

        char ip[INET_ADDRSTRLEN];                     /* lugar para "255.255.255.255" */
        inet_ntop(AF_INET, &cli.sin_addr, ip, sizeof ip);  /* binario -> texto        */
        unsigned p = ntohs(cli.sin_port);             /* puerto del cliente, al revés */
        printf("conexión de %s:%u\n", ip, p);

        /* 5. Leer y devolver hasta que el cliente cierre. */
        char buf[1024];
        ssize_t n;
        while ((n = recv(con, buf, sizeof buf, 0)) > 0)   /* n = bytes que llegaron    */
            if (enviar_todo(con, buf, (size_t)n) < 0) { perror("send"); break; }
        if (n < 0) perror("recv");                    /* n == 0: el cliente cerró     */

        printf("%s:%u cerró\n", ip, p);
        close(con);                                   /* 6. Cerrar SU socket, no srv  */
    }
}

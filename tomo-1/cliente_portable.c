/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: cliente_portable.c - el mismo cliente TCP para Linux y para Windows */
#ifdef _WIN32                                  /* lo define el compilador en Windows  */
  #include <winsock2.h>                        /* la API de sockets de Windows        */
  #include <ws2tcpip.h>                        /* inet_pton en Windows                */
  typedef SOCKET sock_t;                       /* en Windows un socket no es un int   */
  #define CERRAR(s)    closesocket(s)
  #define ULTIMO_ERROR WSAGetLastError()       /* el errno de los sockets de Windows  */
  #define ES_INVALIDO(s) ((s) == INVALID_SOCKET)
#else                                          /* Linux: las de tcp_servidor.c, y...  */
  #include <unistd.h>
  #include <errno.h>                           /* ...errno, el número del último error */
  #include <arpa/inet.h>
  #include <sys/socket.h>
  typedef int sock_t;
  #define CERRAR(s)    close(s)
  #define ULTIMO_ERROR errno
  #define ES_INVALIDO(s) ((s) < 0)
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[])
{
    if (argc != 3) { fprintf(stderr, "uso: %s IP PUERTO\n", argv[0]); return 1; }
#ifdef _WIN32
    WSADATA w;                                 /* Windows exige iniciar la biblioteca */
    if (WSAStartup(MAKEWORD(2, 2), &w) != 0) { fprintf(stderr, "WSAStartup\n"); return 1; }
#endif
    sock_t s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (ES_INVALIDO(s)) { fprintf(stderr, "socket: error %d\n", ULTIMO_ERROR); return 1; }

    struct sockaddr_in d;
    memset(&d, 0, sizeof d);
    d.sin_family = AF_INET;
    d.sin_port = htons((unsigned short)atoi(argv[2]));
    if (inet_pton(AF_INET, argv[1], &d.sin_addr) != 1) { fprintf(stderr, "IP inválida\n"); return 1; }

    if (connect(s, (struct sockaddr *)&d, sizeof d) != 0) {
        fprintf(stderr, "connect: error %d\n", ULTIMO_ERROR);   /* 10061 en Windows y
                                                   111 en Linux: conexión rechazada   */
        CERRAR(s);
        return 1;
    }
    const char *msg = "hola\n";
    send(s, msg, (int)strlen(msg), 0);         /* en Windows el largo es int          */
    char buf[256];
    int n = (int)recv(s, buf, (int)sizeof buf - 1, 0);
    if (n > 0) { buf[n] = '\0'; printf("respuesta: %s", buf); }
    CERRAR(s);
#ifdef _WIN32
    WSACleanup();                              /* y terminarla al final               */
#endif
    return 0;
}

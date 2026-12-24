/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: hola.c - leer un archivo y mostrarlo, con llamadas al sistema directas */
#include <fcntl.h>               /* open y sus opciones (O_RDONLY)                   */
#include <unistd.h>              /* read, write, close                               */

int main(void)
{
    char buf[64];                                    /* lugar para lo que se lea      */
    int fd = open("saludo.txt", O_RDONLY);           /* pedir el archivo, solo lectura */
    if (fd < 0) return 1;                            /* -1: no existe o no hay permiso */
    ssize_t n = read(fd, buf, sizeof buf);           /* traer hasta 64 bytes          */
    if (n > 0 && write(1, buf, (size_t)n) < 0)       /* mandarlos a la salida (fd 1)  */
        return 1;
    close(fd);                                       /* devolver el descriptor        */
    return 0;
}

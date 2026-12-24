/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 12_analizador.c - dos errores que -Wall -Wextra -O0 deja pasar sin aviso */
#include <stdlib.h>      /* malloc, free                                            */
#include <string.h>      /* memset                                                  */

int *pedir_bufer(size_t n)
{
    int *b = malloc(n * sizeof *b);
    memset(b, 0, n * sizeof *b);     /* ERROR 1: no miró si malloc devolvió NULL    */
    return b;
}

static void soltar(int *b)           /* libera en otra función: -Wall -O0 no lo sigue */
{
    free(b);
}

int ultimo_valor(int *b)
{
    soltar(b);
    return b[0];                     /* ERROR 2: lee memoria ya liberada            */
}

/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 14_fecha.c - un binario que cambia en cada compilación (sección 9.7) */
#include <stdio.h>

int main(void)
{
    /* __DATE__ y __TIME__: el compilador escribe la fecha y la hora en que compila */
    printf("compilado el %s a las %s\n", __DATE__, __TIME__);
    return 0;
}

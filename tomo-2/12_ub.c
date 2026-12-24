/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 12_ub.c - un control de desborde que el optimizador tiene derecho a borrar */
#include <stdio.h>
#include <stdlib.h>      /* atoi                                                    */
#include <limits.h>      /* INT_MAX                                                 */

/* MAL: pregunta DESPUÉS de sumar. Si a + 1 desborda, el comportamiento ya es
   indefinido; el compilador razona que "a + 1 < a" nunca puede ser cierto. */
__attribute__((noinline))            /* que no la mezcle con main: verla sola       */
static int se_pasa_mal(int a)
{
    return a + 1 < a;
}

/* BIEN: pregunta ANTES de sumar, con una cuenta que nunca desborda. */
__attribute__((noinline))
static int se_pasa_bien(int a)
{
    return a > INT_MAX - 1;
}

int main(int argc, char *argv[])
{
    int a = (argc > 1) ? atoi(argv[1]) : INT_MAX;   /* por argumento: que el        */
                                                    /* compilador no lo sepa antes  */
    printf("a = %d\n", a);
    printf("se_pasa_mal:  %d\n", se_pasa_mal(a));
    printf("se_pasa_bien: %d\n", se_pasa_bien(a));
    return 0;
}

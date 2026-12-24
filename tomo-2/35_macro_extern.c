/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 35_macro_extern.c — Caso 10.5: la función que el stack dejó de exportar.
 *
 * La versión vieja del stack exportaba una función de espera sin documentar, y la
 * aplicación la declaraba por su cuenta con un extern. La versión nueva la quitó y
 * el proveedor sugirió reemplazarla por una macro. Este archivo muestra las dos
 * maneras de aplicar ese consejo:
 *   gcc -std=c11 -Wall -Wextra -O2 -DMAL 35_macro_extern.c   -> no compila (macro + extern)
 *   gcc -std=c11 -Wall -Wextra -O2       35_macro_extern.c   -> compila (la macro REEMPLAZA al extern)
 */
#define _DEFAULT_SOURCE        /* usleep() en glibc */
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>            /* usleep(): antes no hacía falta, la función venía del stack */

/* La macro de reemplazo que sugirió el proveedor; el argumento sigue en milisegundos. */
#define stack_dormir_ms(n)  usleep((n) * 1000)

#ifdef MAL
/* Se agregó la macro arriba y se dejó la declaración vieja en el medio del archivo:
 * el preprocesador también la expande, y el compilador ve basura. */
extern void stack_dormir_ms(uint32_t ms);
#endif

int main(void)
{
    stack_dormir_ms(10);       /* las llamadas existentes no cambian */
    puts("durmió 10 ms");
    return 0;
}

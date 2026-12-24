/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 35_acumulador.c — Caso 9.5: la corrección de espera que desborda.
 *
 * Reproduce, sin hardware, la aritmética de un hilo de recepción que corrige
 * su espera con un acumulador de nanosegundos en un entero de 32 bits con signo.
 * El acumulador baja 1000 ns por vuelta (la corrección se aplica siempre) y:
 *   1. a las pocas vueltas la espera pedida a nanosleep es negativa: devuelve EINVAL
 *      y NO duerme, pero el hilo sigue vaciando la cola;
 *   2. en algún momento cruza INT32_MIN y "da la vuelta" a un valor positivo enorme:
 *      tv_nsec >= 1e9, otra vez EINVAL y sin dormir (ventana de gracia);
 *   3. cuando el valor baja de 1e9 - base, la espera vuelve a ser válida y dura
 *      casi un segundo por vuelta: el hilo deja de vaciar la cola de recepción.
 * Después muestra el arreglo: acumulador de 64 bits con un piso.
 *
 * Compilar:  gcc -std=c11 -Wall -Wextra -O2 35_acumulador.c -o 35_acumulador
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define BASE_NS   103480LL    /* espera base por vuelta; en el caso, unos 103 µs     */
#define INICIO    9000LL      /* valor del acumulador cuando empieza la deriva       */
#define PASO      (-1000LL)   /* lo que la corrección le resta en cada vuelta        */
#define PISO      0LL         /* el arreglo: el acumulador nunca baja de aquí        */

/* Guarda un valor en 32 bits con signo como lo haría el hardware: módulo 2^32.
 * Se hace con aritmética sin signo para no caer en desborde con signo (UB). */
static int32_t a_int32(int64_t v)
{
    uint32_t u = (uint32_t)(uint64_t)v;              /* se queda con los 32 bits bajos */
    return (u <= INT32_MAX) ? (int32_t)u : (int32_t)(u - 2147483648u) + INT32_MIN;
}

int main(void)
{
    /* --- 1. ¿Cuándo deja de dormir y cuándo da la vuelta el acumulador? --------- */
    int32_t acum = (int32_t)INICIO;
    int64_t vuelta = 0;
    int negativa = 0;                                    /* ¿ya se avisó?              */
    for (;;) {
        int32_t nuevo = a_int32((int64_t)acum + PASO);   /* lo que guarda el int32_t   */
        vuelta++;
        if (!negativa && BASE_NS + nuevo < 0) {          /* la espera ya es negativa   */
            struct timespec n = { 0, (long)(BASE_NS + nuevo) };
            int e = nanosleep(&n, NULL);
            printf("vuelta %" PRId64 ": nanosleep(tv_nsec=%ld) -> %d (%s)\n",
                   vuelta, n.tv_nsec, e, e ? strerror(errno) : "durmió");
            negativa = 1;
        }
        if (nuevo > acum) {                              /* bajó y apareció más grande */
            printf("desborde en la vuelta %" PRId64 ": %" PRId32 " -> %" PRId32 "\n",
                   vuelta, acum, nuevo);
            acum = nuevo;
            break;
        }
        acum = nuevo;
    }

    /* --- 2. La ventana de gracia: nanosleep rechaza la espera ------------------- */
    struct timespec t = { 0, (long)(BASE_NS + acum) };   /* tv_nsec fuera de rango    */
    int r = nanosleep(&t, NULL);
    printf("nanosleep(tv_nsec=%ld) -> %d (%s)\n",
           t.tv_nsec, r, r ? strerror(errno) : "durmió");

    int64_t gracia = 0;
    while (BASE_NS + acum > 999999999LL) {               /* mientras siga siendo EINVAL */
        acum = a_int32((int64_t)acum + PASO);
        gracia++;
    }
    printf("vueltas de gracia (EINVAL, sin dormir): %" PRId64 "\n", gracia);
    printf("primera espera válida: %.3f s por vuelta\n", (BASE_NS + acum) / 1e9);

    /* --- 3. El arreglo: 64 bits y un piso ---------------------------------------- */
    int64_t acum64 = INICIO;
    int64_t topes = 0;
    for (int64_t v = 0; v < 5000000; v++) {              /* más vueltas que el desborde */
        acum64 += PASO;
        if (acum64 < PISO) { acum64 = PISO; topes++; }   /* cada tope = un decremento   */
    }                                                    /* que sin el piso se aplica   */
    printf("con piso: acumulador final %" PRId64 " ns, %" PRId64 " decrementos bloqueados\n",
           acum64, topes);
    return 0;
}

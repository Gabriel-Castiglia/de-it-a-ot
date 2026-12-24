/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: lazo.c - un lazo periódico que mide cuán tarde lo despierta el kernel */
#define _GNU_SOURCE              /* para las extensiones de glibc (sched_*, clock_*)  */
#include <stdio.h>               /* printf, perror                                   */
#include <stdlib.h>              /* atol, atoi                                       */
#include <time.h>                /* clock_gettime, clock_nanosleep                   */
#include <sched.h>               /* sched_setscheduler, SCHED_FIFO                   */
#include <sys/mman.h>            /* mlockall                                         */

#define NS_POR_S 1000000000LL    /* nanosegundos en un segundo                       */
#define CASILLAS 1000            /* histograma de 0 a 999 µs; lo que pase, al último */

static long histo[CASILLAS];     /* histo[u] = cuántos ciclos llegaron u µs tarde    */

/* Suma 'ns' nanosegundos a un instante, acomodando el acarreo a los segundos. */
static void sumar_ns(struct timespec *t, long long ns)
{
    t->tv_nsec += ns;
    while (t->tv_nsec >= NS_POR_S) { t->tv_nsec -= NS_POR_S; t->tv_sec++; }
}

/* Diferencia a - b en nanosegundos (con signo). */
static long long dif_ns(const struct timespec *a, const struct timespec *b)
{
    return (a->tv_sec - b->tv_sec) * NS_POR_S + (a->tv_nsec - b->tv_nsec);
}

int main(int argc, char *argv[])
{
    long ciclo_us = (argc > 1) ? atol(argv[1]) : 250;    /* período del lazo          */
    long ciclos   = (argc > 2) ? atol(argv[2]) : 40000;  /* 40 000 × 250 µs = 10 s   */
    int  prio     = (argc > 3) ? atoi(argv[3]) : 80;     /* 0 = política normal       */

    /* 1. Clavar toda la memoria en RAM: ningún fallo de página dentro del lazo. */
    if (mlockall(MCL_CURRENT | MCL_FUTURE) != 0) perror("mlockall");

    /* 2. Pedir prioridad de tiempo real (hace falta permiso: sudo o LimitRTPRIO). */
    if (prio > 0) {
        struct sched_param sp = { .sched_priority = prio };
        if (sched_setscheduler(0, SCHED_FIFO, &sp) != 0) perror("sched_setscheduler");
    }

    struct timespec prox, ahora;                  /* el instante objetivo y el real   */
    long long minimo = NS_POR_S, maximo = 0, suma = 0;
    clock_gettime(CLOCK_MONOTONIC, &prox);        /* punto de partida                 */

    for (long i = 0; i < ciclos; i++) {
        sumar_ns(&prox, ciclo_us * 1000LL);       /* 3. el próximo objetivo ABSOLUTO  */
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &prox, NULL);   /* dormir     */
        clock_gettime(CLOCK_MONOTONIC, &ahora);   /* 4. ¿a qué hora me despertaron?   */
        long long lat = dif_ns(&ahora, &prox);    /* cuán tarde: ahora - objetivo     */

        if (lat < minimo) minimo = lat;
        if (lat > maximo) maximo = lat;
        suma += lat;
        long u = lat / 1000;                      /* a microsegundos, para el histograma */
        histo[u < CASILLAS ? u : CASILLAS - 1]++;
        /* Aquí iría el trabajo del ciclo. Nada de printf dentro del lazo. */
    }

    /* 5. Solo al final, con el lazo terminado, se imprime.   */
    printf("ciclos %ld de %ld us, prioridad %d\n", ciclos, ciclo_us, prio);
    printf("latencia min %.1f us, prom %.1f us, max %.1f us\n",
           minimo / 1e3, (double)suma / ciclos / 1e3, maximo / 1e3);
    for (int u = 0; u < CASILLAS; u++)
        if (histo[u]) printf("%4d us: %ld\n", u, histo[u]);
    return 0;
}

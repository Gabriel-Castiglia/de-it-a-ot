/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 13_ciclico.c - un hilo cíclico "como se debe": memoria bloqueada, núcleo
   fijo, prioridad de tiempo real y despertador absoluto. Mide cuán tarde despierta. */
#define _GNU_SOURCE      /* pthread_setaffinity_np, CPU_SET: extensiones de Linux   */
#include <stdio.h>
#include <stdlib.h>      /* atoi                                                    */
#include <string.h>      /* strerror                                                */
#include <errno.h>
#include <time.h>        /* clock_gettime, clock_nanosleep                          */
#include <sched.h>       /* SCHED_FIFO, cpu_set_t, sched_getcpu                     */
#include <pthread.h>
#include <sys/mman.h>    /* mlockall                                                */

static int periodo_us, ciclos, cpu, prioridad;

static long long ns(const struct timespec *t) { return t->tv_sec * 1000000000LL + t->tv_nsec; }

static void sumar_ns(struct timespec *t, long d)          /* t += d nanosegundos    */
{
    t->tv_nsec += d;
    while (t->tv_nsec >= 1000000000L) { t->tv_nsec -= 1000000000L; t->tv_sec++; }
}

static void *ciclo(void *arg)
{
    (void)arg;
    /* 1. Fijarse a un núcleo. Falla si el núcleo no está en la máscara permitida. */
    cpu_set_t m;
    CPU_ZERO(&m);
    CPU_SET(cpu, &m);
    int r = pthread_setaffinity_np(pthread_self(), sizeof m, &m);
    if (r != 0) printf("afinidad a la CPU %d: %s\n", cpu, strerror(r));  /* devuelve el error, no errno */

    /* 2. Tocar de antemano la pila que vamos a usar: que no haya fallos de página después. */
    volatile char pila[64 * 1024];
    for (size_t k = 0; k < sizeof pila; k += 4096) pila[k] = 0;   /* una escritura por página */

    long long peor = 0, suma = 0, mejor = 1LL << 60;
    struct timespec prox, ahora;
    clock_gettime(CLOCK_MONOTONIC, &prox);                 /* punto de partida      */
    for (int i = 0; i < ciclos; i++) {
        sumar_ns(&prox, periodo_us * 1000L);               /* próximo despertar     */
        /* ABSTIME: dormir HASTA un instante, no "durante" un rato: no acumula error */
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &prox, NULL);
        clock_gettime(CLOCK_MONOTONIC, &ahora);
        long long tarde = ns(&ahora) - ns(&prox);          /* latencia de despertar */
        if (tarde > peor) peor = tarde;
        if (tarde < mejor) mejor = tarde;
        suma += tarde;
        /* ... aquí iría el trabajo del ciclo ... */
    }
    printf("CPU %d, %d ciclos de %d us: tarde min %lld us, prom %lld us, max %lld us\n",
           sched_getcpu(), ciclos, periodo_us, mejor / 1000, suma / ciclos / 1000, peor / 1000);
    return NULL;
}

int main(int argc, char *argv[])
{
    periodo_us = (argc > 1) ? atoi(argv[1]) : 1000;
    ciclos     = (argc > 2) ? atoi(argv[2]) : 10000;
    cpu        = (argc > 3) ? atoi(argv[3]) : 1;
    prioridad  = (argc > 4) ? atoi(argv[4]) : 80;          /* 0 = sin tiempo real   */

    /* Bloquear en RAM todo lo que el proceso tiene y lo que pida en el futuro. */
    if (mlockall(MCL_CURRENT | MCL_FUTURE) != 0)
        printf("mlockall: %s (sigue sin bloquear la memoria)\n", strerror(errno));

    pthread_attr_t at;
    pthread_attr_init(&at);
    /* Pila de 256 KiB. La de fábrica es de 8 MiB, y con la memoria bloqueada no entra
       en el límite de un usuario común (ulimit -l): pthread_create falla con EAGAIN. */
    pthread_attr_setstacksize(&at, 256 * 1024);
    if (prioridad > 0) {
        struct sched_param sp = { .sched_priority = prioridad };
        pthread_attr_setschedpolicy(&at, SCHED_FIFO);      /* política de tiempo real */
        pthread_attr_setschedparam(&at, &sp);              /* y su prioridad (1-99)  */
        /* Sin esto el hilo HEREDA la política del que lo crea y lo anterior se ignora. */
        pthread_attr_setinheritsched(&at, PTHREAD_EXPLICIT_SCHED);
    }
    pthread_t h;
    int r = pthread_create(&h, &at, ciclo, NULL);
    if (r == EPERM) {                                      /* sin permiso para RT    */
        printf("SCHED_FIFO %d: %s; se sigue con la política normal\n", prioridad, strerror(r));
        pthread_attr_destroy(&at);
        pthread_attr_init(&at);
        pthread_attr_setstacksize(&at, 256 * 1024);        /* la misma pila          */
        r = pthread_create(&h, &at, ciclo, NULL);
    }
    if (r != 0) { printf("pthread_create: %s\n", strerror(r)); return 1; }
    pthread_join(h, NULL);
    pthread_attr_destroy(&at);
    return 0;
}

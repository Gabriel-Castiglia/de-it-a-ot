/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 13_carrera.c - dos hilos suman en el mismo contador: sin protección,
   con mutex y con una operación atómica */
#include <stdio.h>
#include <string.h>      /* strcmp                                                  */
#include <pthread.h>
#include <stdatomic.h>   /* atomic_long, atomic_fetch_add (C11)                     */

#define VUELTAS 1000000

static long contador;                          /* el dato compartido               */
static atomic_long contador_atomico;           /* el mismo, en versión atómica     */
static pthread_mutex_t candado = PTHREAD_MUTEX_INITIALIZER;
static int modo;                               /* 0 nada, 1 mutex, 2 atómico       */

static void *sumar(void *arg)
{
    (void)arg;
    for (int i = 0; i < VUELTAS; i++) {
        if (modo == 0) {
            contador++;                        /* leer, sumar, escribir: 3 pasos   */
        } else if (modo == 1) {
            pthread_mutex_lock(&candado);      /* uno por vez                      */
            contador++;
            pthread_mutex_unlock(&candado);
        } else {
            atomic_fetch_add(&contador_atomico, 1);   /* los 3 pasos, indivisibles */
        }
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    if (argc > 1 && strcmp(argv[1], "mutex") == 0)   modo = 1;
    if (argc > 1 && strcmp(argv[1], "atomico") == 0) modo = 2;

    pthread_t a, b;
    pthread_create(&a, NULL, sumar, NULL);
    pthread_create(&b, NULL, sumar, NULL);
    pthread_join(a, NULL);                     /* esperar a los dos                */
    pthread_join(b, NULL);

    long total = (modo == 2) ? atomic_load(&contador_atomico) : contador;
    printf("esperado %d, obtenido %ld\n", 2 * VUELTAS, total);
    return 0;
}

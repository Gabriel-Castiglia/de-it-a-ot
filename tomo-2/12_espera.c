/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 12_espera.c - una bandera que otro hilo cambia: con y sin volatile */
#include <stdio.h>       /* printf                                                  */
#include <pthread.h>     /* pthread_create, pthread_join                            */
#include <unistd.h>      /* sleep                                                   */

#ifdef CON_VOLATILE                  /* se elige al compilar con -DCON_VOLATILE     */
static volatile int listo = 0;       /* "puede cambiar por fuera de este código"    */
#else
static int listo = 0;                /* una variable común                          */
#endif

/* El hilo ayudante: espera un segundo y levanta la bandera. */
static void *ayudante(void *arg)
{
    (void)arg;                       /* no usamos el argumento: evita el aviso      */
    sleep(1);
    listo = 1;                       /* el OTRO hilo escribe la bandera             */
    printf("ayudante: bandera puesta en 1\n");
    return NULL;
}

int main(void)
{
    pthread_t h;
    pthread_create(&h, NULL, ayudante, NULL);   /* arranca el segundo hilo          */

    while (listo == 0)               /* espera activa: mirar la bandera sin parar   */
        ;

    printf("main: la vi cambiar\n");
    pthread_join(h, NULL);           /* esperar a que el ayudante termine           */
    return 0;
}

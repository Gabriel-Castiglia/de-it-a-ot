/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 20_app_nueva.c - la misma lógica, corriendo en un hilo propio de la
   aplicación (capítulo 8 del tomo 2). El MainDevice la despierta en cada ciclo llamando a
   app_inicio_ciclo, un punto de entrada que solo conoce la versión 2. Ahí se pasan
   las salidas ya calculadas a la imagen y las entradas nuevas al hilo.
   gcc -shared -fPIC -pthread 20_app_nueva.c -o libapp_nueva.so                    */
#include <stdint.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>

struct imagen { volatile uint32_t entradas, salidas; };
extern struct imagen *md_imagen(void);
static struct imagen *im;

static sem_t despertar;                  /* lo levanta app_inicio_ciclo, una vez por ciclo */
static pthread_t hilo;
static atomic_int seguir = 1;
static atomic_uint ent_copia, sal_calculada;   /* el "pase" entre los dos hilos     */

static void *control(void *arg)
{
    (void)arg;
    for (;;) {
        sem_wait(&despertar);                     /* sin el aviso, se queda aquí para siempre */
        if (!atomic_load(&seguir)) break;
        atomic_store(&sal_calculada, atomic_load(&ent_copia));   /* la lógica: espejo */
    }
    return 0;
}

int app_init(void)
{
    im = md_imagen();
    if (sem_init(&despertar, 0, 0) != 0) return -1;
    return pthread_create(&hilo, 0, control, 0) == 0 ? 0 : -1;
}
void app_inicio_ciclo(void)
{
    im->salidas = atomic_load(&sal_calculada);    /* lo que calculó el hilo, a la imagen */
    atomic_store(&ent_copia, im->entradas);       /* las entradas nuevas, al hilo        */
    sem_post(&despertar);
}
void app_ciclo(void) { }                          /* nada: el trabajo es del hilo        */
void app_fin(void)
{
    atomic_store(&seguir, 0);
    sem_post(&despertar);
    pthread_join(hilo, 0);
}

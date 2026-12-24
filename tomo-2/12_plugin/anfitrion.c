/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: anfitrion.c - carga un plugin con dlopen y busca sus funciones por nombre,
   como hace un MainDevice que carga la aplicación del usuario desde un .so */
#include <stdio.h>
#include <dlfcn.h>       /* dlopen, dlsym, dlerror, dlclose                         */

int main(int argc, char *argv[])
{
    const char *ruta = (argc > 1) ? argv[1] : "./libplugin.so";
    void *h = dlopen(ruta, RTLD_NOW);                 /* NOW: resolver todo ya      */
    if (!h) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 1; }

    /* dlsym devuelve void*; se convierte al tipo de función que esperamos. El C
       estándar no garantiza esa conversión (-Wpedantic la avisa); POSIX, que es
       donde existe dlsym, sí la garantiza. */
    int  (*iniciar)(void) = (int (*)(void))dlsym(h, "app_iniciar");
    void (*ciclo)(void)   = (void (*)(void))dlsym(h, "app_ciclo");
    int  (*contar)(void)  = (int (*)(void))dlsym(h, "app_ciclos");
    if (!iniciar || !ciclo || !contar) {
        fprintf(stderr, "dlsym: %s\n", dlerror());    /* el .so cargó, pero...      */
        return 1;
    }
    iniciar();
    for (int i = 0; i < 1000; i++) ciclo();           /* el "lazo cíclico"          */
    printf("anfitrión: el plugin contó %d ciclos\n", contar());
    dlclose(h);
    return 0;
}

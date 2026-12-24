/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: plugin.c - una aplicación que otro programa carga en tiempo de ejecución */
#include <stdio.h>

#ifdef SIN_EXPORTAR
#define APP_EXPORT                                    /* para ver la falla          */
#else
#define APP_EXPORT __attribute__((visibility("default")))   /* "esto se ve fuera"   */
#endif

static int ciclos;                                    /* privado del plugin         */

void ayudante_interno(void)                           /* no es static, pero con     */
{                                                     /* -fvisibility=hidden queda  */
    ciclos = 0;                                       /* oculto igual               */
}

APP_EXPORT int app_iniciar(void)                      /* los puntos de entrada que  */
{                                                     /* el anfitrión busca por     */
    ayudante_interno();                               /* nombre                     */
    printf("plugin: iniciado\n");
    return 0;
}

APP_EXPORT void app_ciclo(void)
{
    ciclos++;
}

APP_EXPORT int app_ciclos(void)
{
    return ciclos;
}

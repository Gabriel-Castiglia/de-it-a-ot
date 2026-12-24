/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* app_api.h - los puntos de entrada que el stack busca por nombre */
#define APP_EXPORT __attribute__((visibility("default")))

APP_EXPORT int  app_iniciar(void);
APP_EXPORT void app_ciclo(void);
APP_EXPORT void app_terminar(void);

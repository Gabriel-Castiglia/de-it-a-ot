/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 12_asan.c - un error de memoria que no da ningún síntoma... hasta que se mide */
#include <stdio.h>

int main(void)
{
    int canales[5] = { 0 };          /* índices válidos: 0 a 4                      */
    for (int i = 0; i <= 5; i++)     /* <= : un error de uno, escribe canales[5]    */
        canales[i] = i * 10;
    printf("canal 0 = %d\n", canales[0]);
    return 0;
}

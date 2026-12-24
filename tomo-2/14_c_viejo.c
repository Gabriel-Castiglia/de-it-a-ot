/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 14_c_viejo.c - C de antes de C23: compila con -std=gnu17, no con el defecto de GCC 15 */
typedef int bool;                  /* en C23, bool ya es una palabra clave               */
#define true 1
#define false 0
int sumar();                       /* antes de C23: "sin decir los parámetros"           */
int main(void)
{
    bool ok = true;
    return sumar(2, 3) + (ok ? 0 : 1);
}
int sumar(int a, int b) { return a + b; }

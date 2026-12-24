#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
"""26_pila_tests.py - En qué test estaba la herramienta de conformidad en una línea de su log.

Uso:  python3 26_pila_tests.py <archivo.log> <número>    la pila de bloques Start: abiertos
      python3 26_pila_tests.py <archivo.log> --errores   cada línea con *** y su pila

Cada línea del log empieza con <número><TAB>. Ese número (no la línea física del archivo)
es el que citan el resumen y los informes. La jerarquía de los tests la da la sangría
que sigue al TAB, y hay bloques Start: que nunca se cierran con End:.
"""
import re
import sys

MARCA = re.compile(r"^(\d+)\t(\s*)(Start|End):\s*(.+?)\s*-*\s*$")   # n, sangría, tipo, nombre
NUMERADA = re.compile(r"^(\d+)\t(.*)$")


def leer(ruta):
    # errors="replace": un byte raro en un volcado no debe frenar la búsqueda
    with open(ruta, encoding="utf-8", errors="replace") as f:
        return f.read().splitlines()


def pila(lineas, hasta):
    """Bloques abiertos en la línea numerada 'hasta': lista de (número, nombre)."""
    abiertos = []                                   # (número, nombre, sangría)
    for l in lineas:
        m = MARCA.match(l)
        if not m:
            continue
        n, sangria, tipo, nombre = int(m[1]), len(m[2]), m[3], m[4]
        if n > hasta:
            break
        if tipo == "Start":
            # poda por sangría: un Start al mismo nivel o más externo cierra los que
            # quedaron abiertos (los bloques sin End no ensucian la pila)
            while abiertos and abiertos[-1][2] >= sangria:
                abiertos.pop()
            abiertos.append((n, nombre, sangria))
        else:
            # End: se cierra el último bloque con ese nombre y todo lo que tenga dentro
            for k in range(len(abiertos) - 1, -1, -1):
                if abiertos[k][1] == nombre:
                    del abiertos[k:]
                    break
    return [(n, nombre) for n, nombre, _ in abiertos]


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    lineas = leer(sys.argv[1])
    if sys.argv[2] == "--errores":
        for l in lineas:
            m = NUMERADA.match(l)
            if m and "***" in m[2]:
                n = int(m[1])
                camino = " > ".join(nombre for _, nombre in pila(lineas, n))
                print(f"{n:>7}  {m[2].strip()}\n         en: {camino}")
        return 0
    for nivel, (n, nombre) in enumerate(pila(lineas, int(sys.argv[2]))):
        print("  " * nivel + f"> {nombre}   (L{n})")
    return 0


if __name__ == "__main__":
    sys.exit(main())

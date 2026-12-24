#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# 34_scan_puertos.py - Un escáner de puertos TCP mínimo, para entender qué hace
# nmap por dentro. Para CADA puerto de la lista intenta abrir una conexión TCP
# (el saludo de tres vías del capítulo 4): si conecta, el puerto está ABIERTO;
# si lo rechazan en seguida, está CERRADO; si no contesta nadie, está FILTRADO.
#
# No reemplaza a nmap: no manda SYN crudos, no detecta versión ni sistema
# operativo, y abre la conexión entera. Sirve para ver el principio y para un
# chequeo rápido sin instalar nada (usa solo la biblioteca estándar de Python).
#
# Escanear puede colgar un equipo o mover una máquina: solo en un banco, contra un
# equipo propio y sin nada conectado a sus salidas.
#
# Uso:  python3 34_scan_puertos.py <host> <puerto|desde-hasta> ...
# Ej.:  python3 34_scan_puertos.py 127.0.0.1 22 80 440-450
import socket
import sys
import time


def estado(ip, puerto, timeout):
    """Devuelve 'abierto', 'cerrado' o 'filtrado' para un puerto TCP."""
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.settimeout(timeout)
    try:
        s.connect((ip, puerto))        # intenta el saludo TCP de tres vías
        return "abierto"               # conectó: alguien escucha
    except ConnectionRefusedError:
        return "cerrado"               # RST inmediato: nadie escucha, pero el host responde
    except (socket.timeout, OSError):
        return "filtrado"              # silencio, o error de red: firewall, host ausente o sin ruta
    finally:
        s.close()                      # cerrar siempre, haya conectado o no


def expandir(args):
    """Convierte '22 80 440-450' en una lista de números de puerto."""
    puertos = []
    for a in args:
        if "-" in a:
            desde, hasta = a.split("-", 1)
            puertos.extend(range(int(desde), int(hasta) + 1))
        else:
            puertos.append(int(a))
    return puertos


def main():
    if len(sys.argv) < 3:
        print("uso: python3 34_scan_puertos.py <host> <puerto|desde-hasta> ...")
        return 2
    host = sys.argv[1]
    try:
        ip = socket.gethostbyname(host)          # nombre -> IP, una sola vez
    except OSError as e:
        print(f"no se pudo resolver el nombre {host}: {e}")
        return 1
    try:
        puertos = expandir(sys.argv[2:])
    except ValueError:                           # algo que no es un número
        puertos = []
    if not puertos or not all(0 < p < 65536 for p in puertos):
        print("cada puerto es un número de 1 a 65535, o un rango desde-hasta")
        return 2
    t0 = time.monotonic()
    abiertos = 0
    for p in puertos:
        e = estado(ip, p, timeout=0.5)
        if e != "cerrado":                       # callar los cerrados (nmap los resume si son muchos)
            print(f"{host}:{p:<6} {e}")
        if e == "abierto":
            abiertos += 1
    dt = time.monotonic() - t0
    print(f"# {len(puertos)} puertos en {dt:.2f} s; {abiertos} abierto(s)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

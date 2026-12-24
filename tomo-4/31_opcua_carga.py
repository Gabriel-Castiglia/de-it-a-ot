#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
"""31_opcua_carga.py - prueba de carga de un servidor OPC UA, en tres modos (sección 8.3).

  conexiones N S       abre N sesiones a la vez y las sostiene S segundos
  lecturas   N S       N clientes leen el mismo nodo sin pausa durante S segundos
  items      N S       una suscripción con N monitored items del mismo nodo, S segundos

Uso:  python3 31_opcua_carga.py <url> <nodeid> <modo> <N> <S>
      ej.: python3 31_opcua_carga.py opc.tcp://127.0.0.1:4840/produccion/ \
               "ns=2;s=Linea1.Temperatura" lecturas 10 5
Solo en un banco y sin la máquina conectada; si el equipo es de otro, con autorización escrita:
una prueba de carga puede dejar fuera de servicio al controlador de una máquina.
"""
import asyncio
import sys
import time

from asyncua import Client as _Client


def Client(url, timeout):
    """Un cliente con una sesión de 10 min (lo que acepta el servidor de práctica)."""
    c = _Client(url, timeout=timeout)
    c.session_timeout = 600000
    return c


async def conexiones(url, nodeid, n, seg):
    abiertas = []
    for i in range(n):
        c = Client(url, timeout=4)
        try:
            await c.connect()
            abiertas.append(c)
        except Exception as e:              # el límite del servidor aparece aquí
            print("falla en la conexión %d: %s" % (i + 1, type(e).__name__))
            break
    print("sesiones abiertas: %d; sosteniendo %d s" % (len(abiertas), seg))
    await asyncio.sleep(seg)
    for c in abiertas:
        await c.disconnect()


async def lecturas(url, nodeid, n, seg):
    cuenta = [0] * n

    async def lector(i):
        async with Client(url, timeout=4) as c:
            nodo = c.get_node(nodeid)
            fin = time.monotonic() + seg
            while time.monotonic() < fin:
                await nodo.read_value()
                cuenta[i] += 1

    await asyncio.gather(*(lector(i) for i in range(n)))
    total = sum(cuenta)
    print("%d clientes, %d lecturas en %d s: %.0f lecturas/s (mín. %d, máx. %d por cliente)"
          % (n, total, seg, total / seg, min(cuenta), max(cuenta)))


async def items(url, nodeid, n, seg):
    class Avisos:
        recibidos = 0

        def datachange_notification(self, node, val, data):
            Avisos.recibidos += 1

    async with Client(url, timeout=4) as c:
        sub = await c.create_subscription(100, Avisos())     # publicar cada 100 ms
        nodo = c.get_node(nodeid)
        await sub.subscribe_data_change([nodo] * n)          # N items del mismo nodo
        await asyncio.sleep(seg)
        print("%d items, %d avisos en %d s (%.0f por segundo)"
              % (n, Avisos.recibidos, seg, Avisos.recibidos / seg))
        await sub.delete()


if __name__ == "__main__":
    if len(sys.argv) != 6:
        sys.exit(__doc__)
    url, nodeid, modo, n, seg = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5])
    asyncio.run({"conexiones": conexiones, "lecturas": lecturas, "items": items}[modo](url, nodeid, n, seg))

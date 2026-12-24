#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
"""31_opcua_servidor.py - servidor OPC UA de práctica con asyncua (biblioteca libre, LGPL).

Publica un objeto Linea1 con tres nodos: Temperatura (cambia sola), Consigna (escribible)
y el método Reiniciar. Sin seguridad: SOLO para practicar en 127.0.0.1 (sección 8.4).

Uso:  python3 31_opcua_servidor.py [puerto]        (por defecto 4840)
"""
import asyncio
import math
import sys

from asyncua import Server, ua
from asyncua.common.methods import uamethod

PUERTO = int(sys.argv[1]) if len(sys.argv) > 1 else 4840


async def main():
    server = Server()
    await server.init()
    server.set_endpoint("opc.tcp://127.0.0.1:%d/produccion/" % PUERTO)
    server.set_server_name("Servidor de practica")
    server.set_security_policy([ua.SecurityPolicyType.NoSecurity])   # solo para el laboratorio

    # El espacio de nombres propio: la URI es un nombre único; el índice lo asigna el servidor
    ns = await server.register_namespace("urn:ejemplo:produccion:linea")

    linea = await server.nodes.objects.add_object(ua.NodeId("Linea1", ns), "Linea1")
    temp = await linea.add_variable(ua.NodeId("Linea1.Temperatura", ns), "Temperatura", 20.0)
    consigna = await linea.add_variable(ua.NodeId("Linea1.Consigna", ns), "Consigna", 25.0)
    await consigna.set_writable()           # sin esto, el servidor rechaza las escrituras

    @uamethod
    def reiniciar(parent):
        print("método Reiniciar llamado")
        return True

    await linea.add_method(ua.NodeId("Linea1.Reiniciar", ns), "Reiniciar", reiniciar,
                           [], [ua.VariantType.Boolean])

    print("namespace %d; escuchando en opc.tcp://127.0.0.1:%d/produccion/" % (ns, PUERTO), flush=True)
    async with server:
        t = 0.0
        while True:                         # la "medición": una senoidal lenta alrededor de 20
            await asyncio.sleep(0.2)
            t += 0.2
            await temp.write_value(round(20.0 + 2.0 * math.sin(t), 2))


if __name__ == "__main__":
    asyncio.run(main())

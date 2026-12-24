#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
"""31_opcua_cliente.py - cliente OPC UA con asyncua: endpoints, navegar, leer, escribir,
llamar a un método y suscribirse a cambios (sección 8.2).

Uso:  python3 31_opcua_cliente.py [url]   (por defecto opc.tcp://127.0.0.1:4840/produccion/)
ESCRIBE Consigna y llama a Reiniciar: solo contra el servidor de práctica o un equipo de banco.
"""
import asyncio
import sys

from asyncua import Client, ua

URL = sys.argv[1] if len(sys.argv) > 1 else "opc.tcp://127.0.0.1:4840/produccion/"


class Avisos:
    """El servidor llama a esto (a través de la biblioteca) cada vez que un valor cambia."""
    def datachange_notification(self, node, val, data):
        print("  cambio: %s = %s" % (node.nodeid.to_string(), val))


async def main():
    client = Client(URL, timeout=4)
    client.session_timeout = 600000         # 10 min, en ms: lo que acepta este servidor

    # 1. Qué ofrece el servidor: cada endpoint es una combinación de política y modo de seguridad
    for ep in await client.connect_and_get_server_endpoints():
        print("endpoint:", ep.EndpointUrl, ep.SecurityPolicyUri.split("#")[-1], ep.SecurityMode.name)

    async with client:                      # abre el canal seguro y la sesión; los cierra al salir
        # 2. El índice del namespace se busca por su URI: nunca se escribe "ns=2" a ciegas
        ns = await client.get_namespace_index("urn:ejemplo:produccion:linea")
        print("namespace de la línea:", ns)

        # 3. Navegar: los hijos de Linea1, con su clase de nodo
        linea = client.get_node(ua.NodeId("Linea1", ns))
        for hijo in await linea.get_children():
            nombre = (await hijo.read_browse_name()).Name
            clase = (await hijo.read_node_class()).name
            print("  %-12s %-9s %s" % (nombre, clase, hijo.nodeid.to_string()))

        # 4. Leer y escribir. El tipo del Variant tiene que ser el del nodo (Double)
        temp = client.get_node(ua.NodeId("Linea1.Temperatura", ns))
        consigna = client.get_node(ua.NodeId("Linea1.Consigna", ns))
        dv = await temp.read_data_value()
        print("Temperatura =", dv.Value.Value, "calidad:", dv.StatusCode.name)
        await consigna.write_value(ua.DataValue(ua.Variant(27.5, ua.VariantType.Double)))
        print("Consigna =", await consigna.read_value())
        try:                                # escribir un nodo de solo lectura
            await temp.write_value(ua.DataValue(ua.Variant(99.0, ua.VariantType.Double)))
        except ua.UaStatusCodeError as e:
            print("escribir Temperatura:", type(e).__name__)

        # 5. Llamar a un método: se llama sobre el objeto que lo contiene
        r = await linea.call_method(ua.NodeId("Linea1.Reiniciar", ns))
        print("Reiniciar devolvió", r)

        # 6. Suscripción: el servidor avisa los cambios; el cliente no pregunta
        sub = await client.create_subscription(500, Avisos())   # intervalo de publicación, ms
        await sub.subscribe_data_change(temp)
        await asyncio.sleep(1.6)
        await sub.delete()


if __name__ == "__main__":
    asyncio.run(main())

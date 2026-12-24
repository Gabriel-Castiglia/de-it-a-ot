# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# archivo: 29_slmp_leer.py - leer palabras de un equipo con SLMP (trama 3E binaria, 0x0401).
# Uso: python3 29_slmp_leer.py <ip> <puerto> <D|W> <primera> <cantidad>
#      python3 29_slmp_leer.py demo    levanta un servidor SLMP de juguete en la PC y le pregunta
# Solo usa la biblioteca estándar. Es un modelo escrito para este libro (sección 6.5).
import socket, struct, sys, threading

CODIGO = {"D": 0xA8, "W": 0xB4}      # código de dispositivo: D (datos), W (registro de enlace)


def pedido(disp, primera, cantidad):
    """Arma la trama de pedido. Todos los números van en little-endian."""
    cuerpo = struct.pack("<HHH", 0x0010, 0x0401, 0x0000)  # temporizador, comando, subcomando
    cuerpo += struct.pack("<I", primera)[:3]              # dispositivo inicial: 3 bytes
    cuerpo += bytes([CODIGO[disp]]) + struct.pack("<H", cantidad)
    # 50 00: pedido 3E. Red 00, estación FF, módulo 03FF, multipunto 00: «el equipo al que hablo»
    return bytes.fromhex("5000 00 ff ff03 00") + struct.pack("<H", len(cuerpo)) + cuerpo


def respuesta(trama):
    """Devuelve (código de fin, palabras). Código 0 = sin error."""
    if trama[:2] != b"\xd0\x00":                          # D0 00: respuesta 3E
        raise ValueError("no es una respuesta 3E")
    largo, fin = struct.unpack_from("<HH", trama, 7)      # el largo cuenta desde el código de fin
    datos = trama[11:9 + largo]
    if fin:
        return fin, []
    return fin, list(struct.unpack("<%dH" % (len(datos) // 2), datos))


def servidor_juguete(sock):
    """Un equipo con D100 = 1000, D101 = 2000, D102 = 3000 y nada más allá de D199."""
    memoria = {100: 1000, 101: 2000, 102: 3000}
    while True:
        q, origen = sock.recvfrom(1500)
        primera = int.from_bytes(q[15:18], "little")
        n = struct.unpack_from("<H", q, 19)[0]
        if primera + n > 200:                             # fuera de rango: código de fin C056
            r = struct.pack("<H", 0xC056)
        else:
            valores = [memoria.get(primera + i, 0) for i in range(n)]
            r = struct.pack("<H%dH" % n, 0, *valores)     # código de fin 0 y las palabras
        cab = bytes.fromhex("d000 00 ff ff03 00") + struct.pack("<H", len(r))
        sock.sendto(cab + r, origen)


def leer(ip, puerto, disp, primera, cantidad):
    q = pedido(disp, primera, cantidad)
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.settimeout(5.0)                                 # UDP no avisa si se pierde algo
        s.sendto(q, (ip, puerto))
        r, _ = s.recvfrom(1500)
    print("pedido   :", q.hex(" "))
    print("respuesta:", r.hex(" "))
    fin, palabras = respuesta(r)
    if fin:
        print("código de fin 0x%04X: el equipo rechazó el pedido" % fin)
    for i, v in enumerate(palabras):
        print(("W%X = %d" if disp == "W" else "D%d = %d") % (primera + i, v))   # W va en hexadecimal


if sys.argv[1:] == ["demo"]:
    srv = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    srv.bind(("127.0.0.1", 0))                            # cualquier puerto libre
    threading.Thread(target=servidor_juguete, args=(srv,), daemon=True).start()
    leer("127.0.0.1", srv.getsockname()[1], "D", 100, 3)
    leer("127.0.0.1", srv.getsockname()[1], "D", 198, 4)
else:
    leer(sys.argv[1], int(sys.argv[2]), sys.argv[3], int(sys.argv[4]), int(sys.argv[5]))

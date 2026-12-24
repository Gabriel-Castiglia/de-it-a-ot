#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
"""30_modbus_cliente.py - cliente Modbus TCP mínimo, solo con la biblioteca estándar.

Manda una serie de pedidos (lecturas, escrituras y tres errores a propósito), muestra cada
pedido y su respuesta en hexadecimal, y deja todo en un volcado para text2pcap (sección 7.3).

Uso:  python3 30_modbus_cliente.py <ip> [puerto] [archivo_volcado]
ESCRIBE los registros 5, 10 y 11 y enciende el coil 3, que en un equipo real puede arrancar un
motor: solo contra el servidor de la sección 7.4 o un equipo de banco.
"""
import socket
import struct
import sys

ip = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1"
puerto = int(sys.argv[2]) if len(sys.argv) > 2 else 502
volcado = open(sys.argv[3], "w") if len(sys.argv) > 3 else None


def anotar(direccion, datos):
    """Escribe un paquete en el formato de text2pcap -D: 'O' saliente, 'I' entrante."""
    if not volcado:
        return
    volcado.write(direccion + "\n")
    for i in range(0, len(datos), 16):
        volcado.write("%06x " % i + " ".join("%02x" % b for b in datos[i:i + 16]) + "\n")


def recibir(s, n):
    """TCP es un flujo: insistir hasta tener n bytes (sección 5.5 del tomo 1)."""
    buf = b""
    while len(buf) < n:
        parte = s.recv(n - len(buf))
        if not parte:
            raise ConnectionError("el servidor cerró la conexión")
        buf += parte
    return buf


transaccion = 0


def pedir(s, unidad, pdu, que):
    global transaccion
    transaccion += 1
    # MBAP: transacción, protocolo (siempre 0), largo (unidad + PDU), unidad. Big-endian (">").
    adu = struct.pack(">HHHB", transaccion, 0, len(pdu) + 1, unidad) + pdu
    s.sendall(adu)
    anotar("O", adu)
    cab = recibir(s, 7)
    t, p, largo, u = struct.unpack(">HHHB", cab)
    resto = recibir(s, largo - 1)
    anotar("I", cab + resto)
    print("%-36s -> %s" % (que, adu.hex(" ")))
    print("%-36s <- %s" % ("", (cab + resto).hex(" ")))
    if t != transaccion:
        print("   (!) la transacción de la respuesta no coincide con la del pedido")
    if resto[0] & 0x80:
        print("   excepción %02X en la función %02X" % (resto[1], resto[0] & 0x7F))
    return resto


with socket.create_connection((ip, puerto), timeout=2) as s:
    # 03: leer 2 holding registers desde la dirección 0 (los "40001" y "40002" de un manual)
    r = pedir(s, 1, struct.pack(">BHH", 0x03, 0, 2), "03 leer 2 registros desde 0")
    print("   valores:", struct.unpack(">%dH" % (r[1] // 2), r[2:]))
    # 06: escribir 230 en el registro 5
    pedir(s, 1, struct.pack(">BHH", 0x06, 5, 230), "06 escribir 230 en el registro 5")
    # 16 (0x10): escribir un valor de 32 bits (100000) en dos registros, mitad alta primero
    hi, lo = 100000 >> 16, 100000 & 0xFFFF
    pedir(s, 1, struct.pack(">BHHBHH", 0x10, 10, 2, 4, hi, lo), "10 escribir 100000 en 10 y 11")
    r = pedir(s, 1, struct.pack(">BHH", 0x03, 10, 2), "03 leer los registros 10 y 11")
    a, b = struct.unpack(">HH", r[2:])
    print("   como 32 bits: alta primero = %d, baja primero = %d" % (a << 16 | b, b << 16 | a))
    # 05: encender el coil 3 (FF00), y 01: leer 8 coils
    pedir(s, 1, struct.pack(">BHH", 0x05, 3, 0xFF00), "05 encender el coil 3")
    r = pedir(s, 1, struct.pack(">BHH", 0x01, 0, 8), "01 leer 8 coils desde 0")
    print("   coils 7..0 (coil 0 a la derecha): {:08b}".format(r[2]))
    # Tres errores a propósito
    pedir(s, 1, struct.pack(">BHH", 0x03, 99, 2), "03 leer 2 desde 99 (fuera de rango)")
    pedir(s, 1, struct.pack(">BHH", 0x03, 0, 200), "03 leer 200 registros (demasiados)")
    pedir(s, 1, struct.pack(">BHH", 0x04, 0, 1), "04 input registers (no implementada)")

if volcado:
    volcado.close()

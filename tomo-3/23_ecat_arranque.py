#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
"""23_ecat_arranque.py - Fabrica la captura de un arranque EtherCAT, de Init a Op (sección 8.2).
Red imaginaria: un solo SubDevice con 4 bytes de salidas y 4 de entradas. La identidad es
inventada (Vendor ID 0x12345678). Usa las piezas de 23_ecat_pcap.py, que tiene que estar
en la misma carpeta. Cada trama sale (WKC 0, bit U/L en 0) y vuelve (WKC sumado, bit U/L en 1).

Uso:  python3 23_ecat_arranque.py arranque.pcap
"""
import importlib, struct, sys

pc = importlib.import_module("23_ecat_pcap")          # el nombre empieza con un número
DIR = 0x03E9                                          # dirección fija que se le asigna: 1001
paquetes, t, idx = [], 0.0, 0


def ida_y_vuelta(cmd, adp, ado, datos, wkc, datos_vuelta=None):
    """Agrega la ida y la vuelta de una trama con un datagrama; avanza el reloj 100 µs.
    En APWR (2) y BRD (7), el SubDevice suma 1 al ADP: la vuelta trae uno más que la ida."""
    global t, idx
    paquetes.append((t, pc.trama([pc.datagrama(cmd, idx, adp, ado, datos, 0)], False)))
    vuelta = datos_vuelta if datos_vuelta is not None else datos
    adp_vuelta = adp + 1 if cmd in (2, 7) else adp
    paquetes.append((t + 12e-6, pc.trama([pc.datagrama(cmd, idx, adp_vuelta, ado, vuelta, wkc)], True)))
    t += 100e-6; idx = (idx + 1) & 0xFF


def u16(v): return struct.pack("<H", v)
def u32(v): return struct.pack("<I", v)
def sm(inicio, largo, control): return struct.pack("<HHBBBB", inicio, largo, control, 0, 1, 0)
def fmmu(logica, fisica, tipo): return struct.pack("<IHBBHBBB3x", logica, 4, 0, 7, fisica, 0, tipo, 1)


def sdo_escribir(indice, sub, valor, tam, contador):
    """Pedido SDO expedito (valor en la misma trama) a SM0 y su respuesta, leída de SM1."""
    mbx = struct.pack("<HHBB", 10, 0, 0, 0x03 | contador << 4)       # tipo 3 = CoE
    orden = 0x23 | (4 - tam) << 2                                     # descarga expedita, n = 4 - tamaño
    pedido = mbx + u16(2 << 12) + struct.pack("<BHB", orden, indice, sub) + valor.ljust(4, b"\0")
    ida_y_vuelta(5, DIR, 0x1000, pedido.ljust(128, b"\0"), 1)        # FPWR al buzón de salida
    resp = mbx + u16(3 << 12) + struct.pack("<BHB", 0x60, indice, sub) + bytes(4)
    ida_y_vuelta(4, DIR, 0x1080, bytes(128), 1, resp.ljust(128, b"\0"))  # FPRD del buzón de entrada


def main():
    ida_y_vuelta(7, 0, 0x0000, bytes(2), 1)                          # BRD: cuántos SubDevices hay
    ida_y_vuelta(2, 0, 0x0010, u16(DIR), 1)                          # APWR: dirección fija 1001
    for palabra, valor in ((0x08, 0x12345678), (0x0A, 0x00000001), (0x0C, 0x00010000)):
        ida_y_vuelta(5, DIR, 0x0502, u16(0x0100) + u32(palabra), 1)  # FPWR: leer esa palabra de la SII
        ida_y_vuelta(4, DIR, 0x0508, bytes(4), 1, u32(valor))        # FPRD: el dato leído
    ida_y_vuelta(5, DIR, 0x0800, sm(0x1000, 128, 0x26) + sm(0x1080, 128, 0x22), 1)   # SM0 y SM1
    ida_y_vuelta(5, DIR, 0x0120, u16(0x0002), 1)                     # FPWR control AL: Pre-Op
    ida_y_vuelta(4, DIR, 0x0130, bytes(2), 1, u16(0x0002))           # FPRD estado AL: Pre-Op
    c = 1
    for indice, pdo in ((0x1C12, 0x1600), (0x1C13, 0x1A00)):         # asignación de PDO por SDO
        for sub, valor, tam in ((0, b"\0", 1), (1, u16(pdo), 2), (0, b"\1", 1)):
            sdo_escribir(indice, sub, valor, tam, c); c = c % 7 + 1
    ida_y_vuelta(5, DIR, 0x0810, sm(0x1100, 4, 0x64) + sm(0x1180, 4, 0x20), 1)       # SM2 y SM3
    ida_y_vuelta(5, DIR, 0x0600, fmmu(0x00010000, 0x1100, 2) + fmmu(0x00010004, 0x1180, 1), 1)
    ida_y_vuelta(5, DIR, 0x0120, u16(0x0004), 1)                     # pedir Safe-Op
    ida_y_vuelta(4, DIR, 0x0130, bytes(2), 1, u16(0x0004))
    for _ in range(2):                                               # Safe-Op: recibe salidas, no las aplica
        ida_y_vuelta(12, 0, 0x0001, bytes(8), 3, bytes(4) + u32(0x00001237))
    ida_y_vuelta(5, DIR, 0x0120, u16(0x0008), 1)                     # pedir Op
    ida_y_vuelta(4, DIR, 0x0130, bytes(2), 1, u16(0x0008))
    for _ in range(2):                                               # Op: además aplica las salidas
        ida_y_vuelta(12, 0, 0x0001, bytes(8), 3, bytes(4) + u32(0x00001237))
    pc.escribir_pcap(sys.argv[1], paquetes)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main()

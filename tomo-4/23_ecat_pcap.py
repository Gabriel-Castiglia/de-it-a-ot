#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
"""23_ecat_pcap.py - Fabrica una captura EtherCAT (.pcap) para practicar filtros sin una red real.
Sección 8.2 del tomo 3. Imita lo que se captura en la tarjeta de un MainDevice: cada trama
aparece dos veces, cuando sale (WKC en 0) y cuando vuelve (WKC sumado por los SubDevices).

Red imaginaria: 3 SubDevices; dos con entradas y salidas y uno solo de entradas, así que el
LRW cíclico vuelve con WKC = 3 + 3 + 1 = 7 y el BRD del estado AL con WKC = 3. En un BRD cada
SubDevice suma además 1 al ADP: sale con 0 y vuelve con 3.
En el ciclo 6 uno de los de entradas y salidas cae a Safe-Op con error: sigue entregando entradas
pero deshabilita su SyncManager de salidas (suma 1 en vez de 3), así que el LRW vuelve con WKC 5 y el BRD con
0x001C (el OR de 0x0008 y 0x0014). Además hay un SDO de lectura de 0x6041 por el buzón.

Uso:  python3 23_ecat_pcap.py salida.pcap
"""
import struct, sys

MAC_MD = bytes.fromhex("00005e005301")         # MAC del MainDevice: rango de documentación, bit U/L en 0
BCAST = b"\xff" * 6                            # EtherCAT suele mandar a broadcast


def datagrama(cmd, idx, adp, ado, datos, wkc, hay_mas=False):
    """Cabecera de 10 bytes + datos + WKC de 2 bytes (sección 1.2 del tomo 3)."""
    largo = len(datos) | (0x8000 if hay_mas else 0)       # bit 15 = "sigue otro datagrama"
    return struct.pack("<BBHHHH", cmd, idx, adp, ado, largo, 0) + datos + struct.pack("<H", wkc)


def trama(datagramas, vuelta):
    """Trama Ethernet con EtherType 0x88A4. En la vuelta, el primer SubDevice ya puso en 1
    el bit U/L (0x02 del primer byte) de la MAC de origen: así se distingue de la ida."""
    cuerpo = b"".join(datagramas)
    cab_ecat = struct.pack("<H", len(cuerpo) | (1 << 12))  # 11 bits de largo, tipo 1 = comandos
    origen = bytes([MAC_MD[0] | 0x02]) + MAC_MD[1:] if vuelta else MAC_MD
    t = BCAST + origen + b"\x88\xa4" + cab_ecat + cuerpo
    return t + b"\x00" * max(0, 60 - len(t))                 # relleno al mínimo de Ethernet


def escribir_pcap(nombre, paquetes):
    """paquetes: lista de (segundos desde el inicio, bytes de la trama)."""
    with open(nombre, "wb") as f:
        f.write(struct.pack("<IHHiIII", 0xA1B2C3D4, 2, 4, 0, 0, 65535, 1))   # cabecera pcap, Ethernet
        for ts, p in paquetes:
            seg = int(ts); us = int(round((ts - seg) * 1e6))
            f.write(struct.pack("<IIII", 1_700_000_000 + seg, us, len(p), len(p)) + p)
    print("%s: %d tramas" % (nombre, len(paquetes)))


def lrw_brd(idx, salidas, entradas, wkc_lrw, al, wkc_brd, vuelta):
    lrw = datagrama(12, idx, 0x0000, 0x0001, salidas + entradas, wkc_lrw, True)  # dir. lógica 0x00010000
    adp = 3 if vuelta else 0                               # cada SubDevice sumó 1 al ADP
    brd = datagrama(7, idx + 1, adp, 0x0130, struct.pack("<H", al), wkc_brd)
    return trama([lrw, brd], vuelta)


def sdo_lectura(idx, adp, vuelta):
    """FPWR al buzón de salida (SM0 en 0x1000): pedido de lectura (upload) de 0x6041:00."""
    mbx = struct.pack("<HHBB", 10, 0, 0, 0x13)            # largo 10, prioridad 0, tipo 3 = CoE, contador 1
    coe = struct.pack("<H", 2 << 12)                      # servicio 2 = pedido SDO
    sdo = struct.pack("<BHB", 0x40, 0x6041, 0) + b"\x00" * 4   # 0x40 = iniciar lectura
    datos = (mbx + coe + sdo).ljust(32, b"\x00")
    return trama([datagrama(5, idx, adp, 0x1000, datos, 1 if vuelta else 0)], vuelta)


def main():
    paquetes, t = [], 0.0
    sal = bytes(4)
    for ciclo in range(10):
        ent = struct.pack("<HH", 0x1237, ciclo * 10)       # una palabra de estado y una posición
        error = (ciclo == 6)
        paquetes.append((t, lrw_brd(2 * ciclo, sal, bytes(8), 0, 0, 0, False)))          # sale
        paquetes.append((t + 18e-6, lrw_brd(2 * ciclo, sal, ent + bytes(4),
                                            5 if error else 7, 0x001C if error else 0x0008, 3,
                                            True)))                                         # vuelve
        if ciclo == 3:                                    # un SDO entre dos ciclos
            paquetes.append((t + 400e-6, sdo_lectura(0x40, 0x03E9, False)))
            paquetes.append((t + 420e-6, sdo_lectura(0x40, 0x03E9, True)))
        t += 0.001
    escribir_pcap(sys.argv[1], paquetes)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main()

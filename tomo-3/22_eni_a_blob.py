#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
"""22_eni_a_blob.py - Convierte un ENI (XML) en un bloque binario plano para un MainDevice embebido.
Capítulo 7, sección 7.4. El formato es propio de este libro (no es el de ningún producto):

  cabecera, 32 bytes, little-endian:
    'ENIP' | versión u16 | banderas u16 (bit 0 = DC activo) | SubDevices u16 | comandos u16 |
    ciclo_us u32 | dc_ns u32 | largo_carga u32 | crc32_carga u32 | reservado u32
  carga: por cada SubDevice, un registro de 16 bytes
    dir_fija u16 | fabricante u32 | producto u32 | bits_salida u16 | bits_entrada u16 | n_cmd u16
  seguido de sus n_cmd comandos, cada uno de 8 bytes más sus datos:
    tipo u8 (0 registro, 1 SDO) | transición u8 | dirección u16 (registro o índice) |
    subíndice u8 | relleno u8 | largo u16 | datos
  En cada SubDevice van primero los comandos a registros y después los SDO. No es el orden de
  ejecución: en cada transición, los SDO van antes de escribir 0x0120 (pedir el estado nuevo).

Uso:  python3 22_eni_a_blob.py <eni.xml> <salida> [--sin-dc]
      Escribe <salida>.bin y <salida>.h (un arreglo de C para compilar dentro del firmware).
Antes de escribir, vuelve a leer el bloque con un lector independiente y compara los hechos
contra el XML; si no coinciden, NO escribe nada.
"""
import struct, sys, zlib
import xml.etree.ElementTree as ET

TRANS = {"IP": 1, "PS": 2, "SO": 3, "SP": 4, "OP": 5, "PI": 6, "SI": 7, "OI": 8, "IB": 9, "BI": 10,
         "OS": 11}
REG_DC = {0x0980, 0x0990, 0x09A0}          # activación de SYNC, arranque y período de SYNC0


def leer_eni(ruta, sin_dc):
    """Devuelve (ciclo_us, dc_ns, [SubDevices]) con lo que el MainDevice necesita, nada más."""
    cfg = ET.parse(ruta).getroot().find("Config")
    ciclo = int(cfg.findtext("Cyclic/CycleTime"))
    subs, dc_ns = [], 0
    for s in cfg.findall("Slave"):
        info = s.find("Info")
        cmds = []
        for c in s.findall("InitCmds/InitCmd"):
            ado = int(c.findtext("Ado"))
            if sin_dc and ado in REG_DC:
                continue                                   # se saca la configuración de DC
            for t in c.findall("Transition") or sys.exit("InitCmd sin Transition"):   # puede traer varias
                cmds.append((0, TRANS[t.text], ado, 0, bytes.fromhex(c.findtext("Data"))))
        for c in s.findall("Mailbox/CoE/InitCmds/InitCmd"):
            for t in c.findall("Transition") or sys.exit("InitCmd sin Transition"):
                cmds.append((1, TRANS[t.text], int(c.findtext("Index")),
                             int(c.findtext("SubIndex")), bytes.fromhex(c.findtext("Data"))))
        if s.findtext("DC/CycleTime0") and not sin_dc:
            dc_ns = int(s.findtext("DC/CycleTime0"))
        subs.append(dict(dir=int(info.findtext("PhysAddr")), fab=int(info.findtext("VendorId")),
                         prod=int(info.findtext("ProductCode")),
                         sal=int(s.findtext("ProcessData/Send/BitLength")),
                         ent=int(s.findtext("ProcessData/Recv/BitLength")), cmds=cmds))
    return ciclo, dc_ns, subs


def armar(ciclo, dc_ns, subs):
    carga = b""
    for s in subs:
        carga += struct.pack("<HIIHHH", s["dir"], s["fab"], s["prod"], s["sal"], s["ent"], len(s["cmds"]))
        for tipo, tr, dirr, sub, datos in s["cmds"]:
            carga += struct.pack("<BBHBBH", tipo, tr, dirr, sub, 0, len(datos)) + datos
    ncmd = sum(len(s["cmds"]) for s in subs)
    cab = struct.pack("<4sHHHHIIIII", b"ENIP", 1, 1 if dc_ns else 0, len(subs), ncmd,
                      ciclo, dc_ns, len(carga), zlib.crc32(carga), 0)
    return cab + carga


def releer(blob):
    """Lector independiente: no usa nada de armar(). Devuelve los hechos que dice el bloque."""
    mag, ver, band, nsub, ncmd, ciclo, dc, largo, crc, _ = struct.unpack_from("<4sHHHHIIIII", blob, 0)
    assert mag == b"ENIP" and largo == len(blob) - 32 and zlib.crc32(blob[32:]) == crc
    hechos = {"subdevices": nsub, "comandos": ncmd, "ciclo_us": ciclo, "dc_ns": dc, "dc_activo": band & 1}
    p = 32
    for k in range(nsub):
        d, f, pr, sa, en, n = struct.unpack_from("<HIIHHH", blob, p); p += 16
        hechos["sub%d" % k] = (d, f, pr, sa, en, n)
        for _ in range(n):
            ln = struct.unpack_from("<H", blob, p + 6)[0]; p += 8 + ln
    assert p == len(blob), "sobran o faltan bytes"
    return hechos


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    sin_dc = "--sin-dc" in sys.argv
    ciclo, dc_ns, subs = leer_eni(sys.argv[1], sin_dc)
    blob = armar(ciclo, dc_ns, subs)
    esperado = {"subdevices": len(subs), "comandos": sum(len(s["cmds"]) for s in subs),
                "ciclo_us": ciclo, "dc_ns": dc_ns, "dc_activo": 1 if dc_ns else 0}
    for k, s in enumerate(subs):
        esperado["sub%d" % k] = (s["dir"], s["fab"], s["prod"], s["sal"], s["ent"], len(s["cmds"]))
    leido = releer(blob)
    malos = [k for k in esperado if esperado[k] != leido.get(k)]
    print("hechos comparados: %d, distintos: %d" % (len(esperado), len(malos)))
    if malos:
        sys.exit("NO SE ESCRIBE: el bloque no dice lo mismo que el XML en %s" % malos)
    open(sys.argv[2] + ".bin", "wb").write(blob)
    with open(sys.argv[2] + ".h", "w") as h:
        h.write("/* generado por 22_eni_a_blob.py desde %s; no editar */\n" % sys.argv[1])
        h.write("static const unsigned char eni_blob[%d] = {\n" % len(blob))
        for i in range(0, len(blob), 16):
            h.write("  " + ", ".join("0x%02x" % b for b in blob[i:i + 16]) + ",\n")
        h.write("};\n")
    print("%s.bin: %d bytes (cabecera 32 + carga %d), ciclo %d us, DC %s" %
          (sys.argv[2], len(blob), len(blob) - 32, ciclo, "%d ns" % dc_ns if dc_ns else "apagado"))


if __name__ == "__main__":
    main()

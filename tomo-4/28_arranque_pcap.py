#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
"""28_arranque_pcap.py - Fabrica la captura (.pcap) del arranque de un IO-Device PROFINET.
Capítulo 5, sección 5.1. Imita lo que ve una PC en el puerto espejo del equipo: el nombre
(DCP), la conexión (Connect, Write, PrmEnd, ApplicationReady), la E/S cíclica, un LLDP y una
alarma de diagnóstico con su confirmación.

Es una captura para aprender a leer y a filtrar, no la de un equipo real:
  - el Connect lleva solo el bloque de la AR (uno real trae además las IO CR, la Alarm CR
    y la lista de submódulos esperados, sección 4.5);
  - las MAC son del bloque de documentación (00:00:5E:00:53:xx), las IP de 192.0.2.0/24,
    el VendorID 0x0000 y el DeviceID 0x0001;
  - la E/S va cada 1 ms y solo se escriben unas pocas tramas de cada tramo.

Uso:  python3 28_arranque_pcap.py arranque.pcap
"""
import struct, sys, uuid

MAC_PLC = bytes.fromhex("00005e005301")      # controlador
MAC_DEV = bytes.fromhex("00005e005310")      # IO-Device (puerto de interfaz)
MAC_P1 = bytes.fromhex("00005e005311")       # IO-Device, puerto 1 (LLDP sale con la MAC del puerto)
IP_PLC, IP_DEV = bytes([192, 0, 2, 1]), bytes([192, 0, 2, 10])
NOMBRE = b"io-izq-01"
AR_UUID = uuid.UUID("6a2c6f00-0000-4000-8000-000000000001")
ACTIVIDAD = uuid.UUID("6a2c6f00-0000-4000-8000-0000000000a1")
IF_DEVICE = uuid.UUID("dea00001-6c97-11d1-8271-00a02442df7d")     # interfaz RPC del IO-Device
IF_CONTROLLER = uuid.UUID("dea00002-6c97-11d1-8271-00a02442df7d")  # interfaz RPC del controlador
OBJ_DEVICE = uuid.UUID("dea00000-6c97-11d1-8271-000100010000")    # instancia 1, DeviceID 1, VendorID 0
OBJ_PLC = uuid.UUID("dea00000-6c97-11d1-8271-000100020000")
PUERTO_PLC = 0xC001                                               # puerto UDP efímero del controlador


def eth(dst, src, tipo, cuerpo, vlan=False, prio=6):
    """Trama Ethernet; con vlan=True agrega la etiqueta 802.1Q con prioridad 6, o la de prio (sección 4.1)."""
    cab = dst + src + (struct.pack(">HH", 0x8100, prio << 13) if vlan else b"") + struct.pack(">H", tipo)
    t = cab + cuerpo
    return t + b"\x00" * max(0, 60 - len(t))                       # relleno al mínimo de Ethernet


def ipv4_udp(src, dst, sport, dport, datos):
    udp = struct.pack(">HHHH", sport, dport, 8 + len(datos), 0) + datos       # suma UDP 0 = sin suma
    cab = struct.pack(">BBHHHBBH4s4s", 0x45, 0, 20 + len(udp), 1, 0, 64, 17, 0, src, dst)
    s = sum(struct.unpack(">10H", cab))
    s = (s & 0xFFFF) + (s >> 16); s = (s & 0xFFFF) + (s >> 16)
    return cab[:10] + struct.pack(">H", ~s & 0xFFFF) + cab[12:] + udp


def bloque(tipo, contenido):
    """Bloque PNIO: tipo, largo (cuenta desde la versión) y versión 1.0. Big endian."""
    return struct.pack(">HHBB", tipo, len(contenido) + 2, 1, 0) + contenido


def rpc(ptype, interfaz, objeto, opnum, seq, cuerpo):
    """Encabezado DCE/RPC sin conexión (80 bytes), con representación little endian."""
    return (struct.pack("<BBBB3sB", 4, ptype, 0x20, 0, b"\x10\x00\x00", 0)
            + objeto.bytes_le + interfaz.bytes_le + ACTIVIDAD.bytes_le
            + struct.pack("<IIIHHHHHBB", 0, 1, seq, opnum, 0xFFFF, 0xFFFF, len(cuerpo), 0, 0, 0)
            + cuerpo)


def ndr_pedido(datos):
    """Argumentos NDR de un pedido: ArgsMaximum, ArgsLength y el arreglo de bytes."""
    return struct.pack("<IIIII", 1024, len(datos), 1024, 0, len(datos)) + datos


def ndr_respuesta(datos):
    """Respuesta: PNIOStatus (0 = bien), ArgsLength y el arreglo."""
    return b"\x00\x00\x00\x00" + struct.pack("<IIII", len(datos), 1024, 0, len(datos)) + datos


def pedido(opnum, seq, datos, del_equipo=False):
    """Pedido RPC. Los del controlador van a la interfaz del equipo; ApplicationReady, al revés."""
    if del_equipo:
        r = rpc(0, IF_CONTROLLER, OBJ_PLC, opnum, seq, ndr_pedido(datos))
        return eth(MAC_PLC, MAC_DEV, 0x0800, ipv4_udp(IP_DEV, IP_PLC, 0xC002, 34964, r))
    r = rpc(0, IF_DEVICE, OBJ_DEVICE, opnum, seq, ndr_pedido(datos))
    return eth(MAC_DEV, MAC_PLC, 0x0800, ipv4_udp(IP_PLC, IP_DEV, PUERTO_PLC, 34964, r))


def respuesta(opnum, seq, datos, del_equipo=False):
    if del_equipo:
        r = rpc(2, IF_CONTROLLER, OBJ_PLC, opnum, seq, ndr_respuesta(datos))
        return eth(MAC_DEV, MAC_PLC, 0x0800, ipv4_udp(IP_PLC, IP_DEV, 34964, 0xC002, r))
    r = rpc(2, IF_DEVICE, OBJ_DEVICE, opnum, seq, ndr_respuesta(datos))
    return eth(MAC_PLC, MAC_DEV, 0x0800, ipv4_udp(IP_DEV, IP_PLC, 34964, PUERTO_PLC, r))


def dcp_identify_nombre():
    bloque_nombre = struct.pack(">BBH", 2, 2, len(NOMBRE)) + NOMBRE + b"\x00"   # opción 2/2 + relleno
    cuerpo = struct.pack(">HBBIHH", 0xFEFE, 5, 0, 0x1001, 1, len(bloque_nombre)) + bloque_nombre
    return eth(bytes.fromhex("010ecf000000"), MAC_PLC, 0x8892, cuerpo)


def dcp_identify_ok():
    b_nombre = struct.pack(">BBHH", 2, 2, 2 + len(NOMBRE), 0) + NOMBRE + b"\x00"
    b_ip = struct.pack(">BBHH", 1, 2, 14, 1) + IP_DEV + bytes([255, 255, 255, 0]) + IP_PLC
    b_id = struct.pack(">BBHHHH", 2, 3, 6, 0, 0x0000, 0x0001)
    b_rol = struct.pack(">BBHHBB", 2, 4, 4, 0, 0x01, 0)
    bloques = b_nombre + b_ip + b_id + b_rol
    cuerpo = struct.pack(">HBBIHH", 0xFEFF, 5, 1, 0x1001, 0, len(bloques)) + bloques
    return eth(MAC_PLC, MAC_DEV, 0x8892, cuerpo)


def ar_req():
    nombre_plc = b"plc-linea-1"
    c = (struct.pack(">H", 0x0001) + AR_UUID.bytes + struct.pack(">H", 1) + MAC_PLC + OBJ_PLC.bytes
         + struct.pack(">IHHH", 0x00000011, 600, 0x8892, len(nombre_plc)) + nombre_plc)
    return bloque(0x0101, c)


def ar_res():
    return bloque(0x8101, struct.pack(">H", 0x0001) + AR_UUID.bytes + struct.pack(">H", 1) + MAC_DEV
                  + struct.pack(">H", 0x8892))


def write_req(indice, datos):
    c = (struct.pack(">H", 1) + AR_UUID.bytes + struct.pack(">IHHHHI", 0, 1, 1, 0, indice, len(datos))
         + b"\x00" * 24)
    return bloque(0x0008, c) + datos


def write_res(indice, largo):
    c = (struct.pack(">H", 1) + AR_UUID.bytes + struct.pack(">IHHHHIHH", 0, 1, 1, 0, indice, largo, 0, 0)
         + b"\x00\x00\x00\x00" + b"\x00" * 16)
    return bloque(0x8008, c)


def control(tipo, comando):
    """IODControlReq/Res (PrmEnd) e IOXControlReq/Res (ApplicationReady)."""
    return bloque(tipo, struct.pack(">H", 0) + AR_UUID.bytes + struct.pack(">HHHH", 1, 0, comando, 0))


def ciclica(frame_id, src, dst, contador, data_status, valor=0x00):
    """Trama RT: FrameID, 1 byte de dato + IOPS (0x80 = bueno) + IOCS, relleno a 40 bytes, APDU status."""
    datos = bytes([valor, 0x80, 0x80]).ljust(40, b"\x00")
    return eth(dst, src, 0x8892, struct.pack(">H", frame_id) + datos
               + struct.pack(">HBB", contador & 0xFFFF, data_status, 0), vlan=True)


def alarma(src, dst, pdu, envio, acuse, var=b""):
    """Trama de alarma de prioridad baja (FrameID 0xFE01): encabezado RTA y, si hay, el bloque."""
    flags = 0x01 if pdu == 0x13 else 0x11     # ventana 1; TACK (pedir acuse) solo en los datos
    cuerpo = struct.pack(">HHHBBHHH", 0xFE01, 1, 1, pdu, flags, envio, acuse, len(var)) + var
    return eth(dst, src, 0x8892, cuerpo, vlan=True, prio=5)      # alarma baja: prioridad 5


def alarma_diagnostico():
    """Diagnosis (tipo 0x0001) del slot 1, subslot 1: canal 3, cortocircuito (0x0001), aparece."""
    c = (struct.pack(">HIHHIIH", 0x0001, 0, 1, 1, 0x00000020, 0x00000001, 0xA801)
         + struct.pack(">HHHH", 0x8000, 0x0003, 0x2800, 0x0001))
    return bloque(0x0002, c)


def alarma_acuse():
    return bloque(0x8002, struct.pack(">HIHHH", 0x0001, 0, 1, 1, 0xA801) + b"\x00\x00\x00\x00")


def lldp():
    def tlv(t, v):
        return struct.pack(">H", (t << 9) | len(v)) + v
    pn = b"\x00\x0e\xcf"                       # OUI de PROFINET
    return eth(bytes.fromhex("0180c200000e"), MAC_P1, 0x88CC,
               tlv(1, b"\x07" + NOMBRE)                                    # Chassis ID: el nombre
               + tlv(2, b"\x07port-001")                                   # Port ID
               + tlv(3, struct.pack(">H", 20))                             # TTL en segundos
               + tlv(127, pn + b"\x02" + struct.pack(">HH", 0, 0))         # estado del puerto (RT clases 2/3)
               + tlv(127, pn + b"\x05" + MAC_DEV)                          # MAC de la interfaz
               + tlv(127, b"\x00\x12\x0f\x01" + struct.pack(">BHH", 0x03, 0x6C00, 0x0010))  # 100BASE-TX FD
               + tlv(0, b""))


def escribir_pcap(nombre, paquetes):
    """paquetes: lista de (segundos desde el inicio, bytes de la trama)."""
    with open(nombre, "wb") as f:
        f.write(struct.pack("<IHHiIII", 0xA1B2C3D4, 2, 4, 0, 0, 65535, 1))   # cabecera pcap, Ethernet
        for ts, p in paquetes:
            seg = int(ts); us = int(round((ts - seg) * 1e6))
            f.write(struct.pack("<IIII", 1_700_000_000 + seg, us, len(p), len(p)) + p)
    print("%s: %d tramas" % (nombre, len(paquetes)))


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    p = []
    # CycleCounter: unidades de 31,25 µs desde el Connect (0,031 s); con ciclo de 1 ms avanza de 32 en 32
    cc = lambda t: int(round((t - 0.031) / 31.25e-6)) & 0xFFFF
    p.append((0.000, dcp_identify_nombre()))                     # 1. ¿quién se llama io-izq-01?
    p.append((0.004, dcp_identify_ok()))
    p.append((0.020, pedido(0, 0, ar_req())))                    # 2. Connect
    p.append((0.031, respuesta(0, 0, ar_res())))
    for k in range(2):                                           # E/S desde el Connect, con DataValid en 0
        t = 0.032 + k * 0.001
        p.append((t, ciclica(0x8001, MAC_PLC, MAC_DEV, cc(t), 0x31)))
        p.append((t + 0.0002, ciclica(0x8000, MAC_DEV, MAC_PLC, cc(t), 0x31)))
    p.append((0.035, pedido(3, 1, write_req(0x0010, b"\x00\x00\x00\x0a"))))   # 3. Write de un parámetro
    p.append((0.038, respuesta(3, 1, write_res(0x0010, 4))))
    p.append((0.040, pedido(4, 2, control(0x0110, 0x0001))))     # 4. PrmEnd
    p.append((0.042, respuesta(4, 2, control(0x8110, 0x0008))))
    p.append((0.060, pedido(4, 0, control(0x0112, 0x0002), del_equipo=True)))  # 5. ApplicationReady
    p.append((0.062, respuesta(4, 0, control(0x8112, 0x0008), del_equipo=True)))
    for k in range(3):                                           # 6. E/S válida: DataStatus 0x35
        t = 0.063 + k * 0.001
        p.append((t, ciclica(0x8001, MAC_PLC, MAC_DEV, cc(t), 0x35)))
        p.append((t + 0.0002, ciclica(0x8000, MAC_DEV, MAC_PLC, cc(t), 0x35, 0x01)))
    p.append((0.500, lldp()))                                    # LLDP del puerto 1, cada 5 s
    p.append((1.200, alarma(MAC_DEV, MAC_PLC, 0x11, 0, 0xFFFF, alarma_diagnostico())))  # 7. alarma
    p.append((1.201, alarma(MAC_PLC, MAC_DEV, 0x13, 0xFFFF, 0)))                         # ACK de transporte
    p.append((1.203, alarma(MAC_PLC, MAC_DEV, 0x11, 0, 0, alarma_acuse())))              # AlarmAck
    p.append((1.204, alarma(MAC_DEV, MAC_PLC, 0x13, 0, 0)))
    p.append((1.205, ciclica(0x8000, MAC_DEV, MAC_PLC, cc(1.205), 0x15, 0x01)))  # bit 5 en 0: hay diagnóstico
    escribir_pcap(sys.argv[1], p)


if __name__ == "__main__":
    main()

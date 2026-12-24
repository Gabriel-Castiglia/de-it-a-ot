# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# archivo: 17_leer_esi.py - lo primero que se mira de un ESI, en una pantalla.
# Uso: python3 17_leer_esi.py <archivo-esi.xml>
# Solo usa la biblioteca estándar de Python (xml.etree), sin instalar nada.
import sys
import xml.etree.ElementTree as ET


def hexa(txt):
    """El ESI escribe los hexadecimales como #x1234; se pasan a 0x1234."""
    return txt.replace("#x", "0x") if txt else "-"


raiz = ET.parse(sys.argv[1]).getroot()                  # falla aquí si el XML está mal formado
print("Fabricante :", hexa(raiz.findtext("Vendor/Id")), raiz.findtext("Vendor/Name"))
for dev in raiz.iter("Device"):                          # un ESI puede describir varios equipos
    t = dev.find("Type")
    print("Equipo     :", t.text, "ProductCode", hexa(t.get("ProductCode")),
          "Revision", hexa(t.get("RevisionNo")))
    for i, sm in enumerate(dev.findall("Sm")):           # el orden de los Sm es su número
        print("  SM%d %-8s inicio %s  control %s  tamaño %s" % (
            i, sm.text, hexa(sm.get("StartAddress")), hexa(sm.get("ControlByte")),
            sm.get("DefaultSize", "(lo fija el mapeo)")))
    for tipo in ("RxPdo", "TxPdo"):                      # Rx: el equipo recibe; Tx: el equipo manda
        for pdo in dev.findall(tipo):
            print("  %s %s -> SM%s%s" % (tipo, hexa(pdo.findtext("Index")), pdo.get("Sm", "?"),
                                          "  (fijo)" if pdo.get("Fixed") == "1" else ""))
            for e in pdo.findall("Entry"):
                print("     %s:%s  %2s bits  %s" % (hexa(e.findtext("Index")), e.findtext("SubIndex"),
                                                   e.findtext("BitLen"), e.findtext("Name")))
    mb = dev.find("Mailbox")
    print("  Buzón    :", " ".join(x.tag for x in mb) if mb is not None else "no tiene")
    for op in dev.findall("Dc/OpMode"):                  # los modos de sincronización que acepta
        print("  Modo     : %-12s AssignActivate %s"
              % (op.findtext("Name"), hexa(op.findtext("AssignActivate"))))

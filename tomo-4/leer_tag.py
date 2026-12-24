# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# leer_tag.py: lee y escribe tags de un PLC Logix (instalar con: pip install pycomm3)
# ESCRIBE en el PLC: solo con un PLC de banco, nunca con el de una máquina en servicio.
from pycomm3 import LogixDriver

with LogixDriver("192.0.2.10/0") as plc:   # IP de documentación; /0 = procesador en la ranura 0
    print(plc.read("Nivel"))               # Read_Tag (0x4C)
    plc.write("Consigna", 500)             # Write_Tag (0x4D); el tipo lo toma de la lista de tags del PLC

# Salida (de ejemplo, no medida):
# Tag(tag='Nivel', value=1234, type='DINT', error=None)

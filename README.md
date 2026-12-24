# De IT a OT: los programas de los libros

Aquí están los programas completos de la colección «De IT a OT», de M. Gabriel Castiglia: cuatro libros sobre comunicaciones industriales para quien viene de la informática y empieza a programar para la industria.

Cada archivo tiene el mismo nombre que en el libro. Donde el libro imprime un programa entero, el código y los comentarios son los mismos; se agregan dos renglones de licencia al principio.

## Las carpetas

| Carpeta | Tomo | Tema |
|---|---|---|
| [`tomo-1`](tomo-1/) | 1. Redes industriales desde cero | De los bits al Ethernet industrial |
| [`tomo-2`](tomo-2/) | 2. Linux de tiempo real y C embebido | Del kernel a la máquina |
| [`tomo-3`](tomo-3/) | 3. EtherCAT en la práctica | Del primer SubDevice al MainDevice |
| [`tomo-4`](tomo-4/) | 4. Protocolos industriales en la práctica | EtherNet/IP, PROFINET, CC-Link IE TSN, Modbus y OPC UA |

El `README.md` de cada carpeta dice en qué sección del libro está cada archivo, qué hace y cómo se compila. Si dos tomos usan el mismo programa, está en las dos carpetas.

## Qué hace falta

- Linux con `gcc`, `make` y Python 3. Sirve la WSL de Windows. Se probaron en Ubuntu 24.04 con gcc 13.3 y Python 3.12.
- Para algunos ejemplos, una biblioteca aparte: SOEM 2.x en el tomo 3, y `asyncua` 2.1.0 y `pycomm3` en el tomo 4.
- Para leer las capturas, Wireshark o `tshark`. Es opcional.

## Cómo se compila y se prueba

Entra en la carpeta de tu tomo y corre su guion de prueba:

```bash
cd tomo-1
bash probar.sh
```

El guion compila los programas en una carpeta temporal, corre los que funcionan sin equipos y avisa si algo falla. No cambia la configuración de tu PC. Para compilar uno solo, usa la orden de la tabla de su tomo.

## Antes de usarlos con equipos

Son programas para aprender, no para controlar una máquina. Los que mandan tramas o cambian salidas se prueban en un banco, sin nada que pueda moverse. Las direcciones `192.0.2.x` son de documentación: cámbialas por las tuyas.

## Licencia

GPL-2.0-only: la versión 2 de la Licencia Pública General de GNU, sin la opción de usar versiones posteriores. El texto completo está en [LICENSE](LICENSE).

Copyright (C) 2026 M. Gabriel Castiglia

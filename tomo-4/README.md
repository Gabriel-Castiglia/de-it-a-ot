# Tomo 4: Protocolos industriales en la práctica

EtherNet/IP, PROFINET, CC-Link IE TSN, Modbus y OPC UA.

Programas del tomo 4 de la colección «De IT a OT», con el mismo nombre que en el libro.

## Qué hace falta

Hace falta Linux con `gcc` y Python 3. Solo dos grupos de programas piden bibliotecas:

- Los de OPC UA usan `asyncua`. Instala la versión fija, en un entorno virtual: `pip install asyncua==2.1.0`. Con la 3.0.0 el servidor de este tomo no arranca. Es un servidor sin seguridad: úsalo solo en 127.0.0.1.
- `leer_tag.py` usa `pycomm3` y necesita un PLC Logix. También escribe un tag: úsalo solo con un PLC de banco, nunca con el de una máquina en servicio.

Otros programas también escriben en el equipo que se les indica: `30_modbus_cliente.py` (tres registros y un coil), `31_opcua_cliente.py` (una consigna y un método) y `25_eip_cliente.c` (un atributo que un equipo normal rechaza). `31_opcua_carga.py` lo carga hasta el límite. Córrelos contra los servidores de esta carpeta o en un banco, con equipos propios y sin nada conectado a las salidas.

`30_modbus_servidor.c` escucha en todas las tarjetas de red de la PC y no pide clave: córrelo en una red de prueba.

Los `.bat` reemplazan la dirección IP de una tarjeta de Windows, y la PC pierde la conexión que tenía por ella: anota antes la que tiene. Cambia también el nombre de la tarjeta y las direcciones por los tuyos.

## Cómo se prueba

```bash
python3 -m venv .venv && . .venv/bin/activate
pip install asyncua==2.1.0
bash probar.sh             # compila todo y corre los programas en 127.0.0.1
```

Sin `asyncua`, `probar.sh` se salta los de OPC UA y prueba el resto.

## Los archivos

El número con que empiezan algunos nombres es parte del nombre: no es el capítulo de este tomo. La sección está en la segunda columna.

Cada archivo lleva dos renglones de licencia que el libro no imprime. Si el libro cita un número de renglón de un programa, en el archivo es ese número más dos.

| Archivo | Sección | Qué hace | Cómo se compila |
|---|---|---|---|
| `24_epath.c` | 1.4 y 1.8 | Arma y desarma mensajes CIP explícitos | `gcc -std=c11 -Wall -Wextra -O2 24_epath.c -o 24_epath` |
| `leer_tag.py` | 1.8 | Lee y escribe tags de un PLC Logix | no se compila |
| `25_eip_target.c` | 2.1 | Target EtherNet/IP mínimo, para probar clientes | `gcc -std=c11 -Wall -Wextra -O2 25_eip_target.c -o 25_eip_target` |
| `25_eip_cliente.c` | 2.1 | Originador EtherNet/IP mínimo: identidad y mensajería explícita | `gcc -std=c11 -Wall -Wextra -O2 25_eip_cliente.c -o 25_eip_cliente` |
| `25_mcast.c` | 2.2 | Qué direcciones multicast usa por defecto un equipo EtherNet/IP | `gcc -std=c11 -Wall -Wextra -O2 25_mcast.c -o 25_mcast` |
| `sistema/campo.conf` | 2.3 | Configuración de dnsmasq que da la primera IP a un equipo | se instala en la ruta que dice el archivo |
| `ip_banco.bat` | 3.2 | Pone la IP fija de la PC de pruebas | no se compila |
| `ip_gateway_inexistente.bat` | 3.2 | Pone una puerta de enlace que no existe | no se compila |
| `26_pila_tests.py` | 3.4 | Dice en qué test estaba la herramienta de conformidad en una línea del log | no se compila |
| `26_ejemplo.log` | 3.4 | Log de ejemplo, inventado | dato para `26_pila_tests.py` |
| `probar_eip.sh` | 3.6 | Prueba los programas de EtherNet/IP y deja los volcados para `text2pcap` | no se compila |
| `27_dcp.c` | 4.3 | Arma tramas PROFINET DCP y valida nombres de estación | `gcc -std=c11 -Wall -Wextra -Wpedantic -O2 27_dcp.c -o 27_dcp` |
| `28_arranque_pcap.py` | 5.1 | Fabrica la captura del arranque de un IO-Device PROFINET | no se compila |
| `23_ecat_pcap.py` | 5.1 | Fabrica una captura EtherCAT; se explica en el tomo 3 | no se compila |
| `29_clasificar.c` | 6.4 | Reparte tramas entre la pila industrial y la pila IP | `gcc -std=c11 -Wall -Wextra -Wpedantic -O2 29_clasificar.c -o 29_clasificar` |
| `29_slmp_leer.py` | 6.5 | Lee palabras de un equipo con SLMP; trae un servidor de juguete | no se compila |
| `30_modbus_rtu.c` | 7.2 | Arma y verifica tramas Modbus RTU y ASCII, sin puerto serie | `gcc -std=c11 -Wall -Wextra -Wpedantic -O2 30_modbus_rtu.c -o 30_modbus_rtu` |
| `30_modbus_servidor.c` | 7.4 | Servidor Modbus TCP mínimo | `gcc -std=c11 -Wall -Wextra -Wpedantic -O2 30_modbus_servidor.c -o 30_modbus_servidor` |
| `30_modbus_cliente.py` | 7.4 | Cliente Modbus TCP mínimo | no se compila |
| `31_opcua_servidor.py` | 8.2 | Servidor OPC UA de práctica | no se compila |
| `31_opcua_cliente.py` | 8.2 | Cliente OPC UA: navega, lee, escribe, llama y se suscribe | no se compila |
| `31_opcua_carga.py` | 8.3 | Prueba de carga de un servidor OPC UA | no se compila |
| `32_ptp_cuentas.c` | 9.2 | Las cuentas de PTP y de una ventana de TSN | `gcc -std=c11 -Wall -Wextra -Wpedantic -O2 32_ptp_cuentas.c -o 32_ptp_cuentas` |
| `33_scan.c` | 10.4 | Un ciclo de PLC escrito en C | `gcc -std=c11 -Wall -Wextra -Wpedantic -O2 33_scan.c -o 33_scan` |
| `probar.sh` | — | Compila y prueba los programas de esta carpeta | no se compila |

Licencia: GPL-2.0-only. El texto está en [LICENSE](../LICENSE).

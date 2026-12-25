# Tomo 1: Redes industriales desde cero

De los bits al Ethernet industrial.

Programas del tomo 1 de la colección «De IT a OT», con el mismo nombre que en el libro.

## Qué hace falta

Hace falta Linux con `gcc`. El escáner de puertos usa Python 3, sin bibliotecas aparte. `raw_enviar`, `raw_capturar` y `ecat_contar` abren sockets crudos: se corren con `sudo` y mandan o leen tramas en la tarjeta que indiques.

## Antes de probarlos

Se prueban en un banco, con equipos propios y sin nada conectado a sus salidas, nunca contra una máquina en marcha: una trama, un escaneo o un servidor DHCP de más pueden colgar un equipo, cortar su red o moverla. `raw_enviar`, `ecat_contar` y `34_scan_puertos.py` no se usan en la red de la oficina ni en la de una máquina; `sistema/maquina.conf` reparte direcciones en la tarjeta que dice `interface`: cámbiala por la de tu banco antes de instalarlo.

## Cómo se prueba

```bash
bash probar.sh             # compila todo y corre en 127.0.0.1 lo que no pide permisos
sudo bash probar_raw.sh    # los tres de sockets crudos, entre dos tarjetas virtuales
```

`probar_raw.sh` crea las dos tarjetas virtuales en un espacio de red aparte, que desaparece al terminar: no toca las tarjetas de tu PC.

## Los archivos

El número con que empiezan algunos nombres es parte del nombre: no es el capítulo de este tomo. La sección está en la segunda columna.

Cada archivo lleva dos renglones de licencia que el libro no imprime. Si el libro cita un número de renglón de un programa, en el archivo es ese número más dos.

| Archivo | Sección | Qué hace | Cómo se compila |
|---|---|---|---|
| `endian.c` | 2.5 | Lee y escribe valores de 16 y 32 bits sin depender del orden de bytes de la CPU | `gcc -Wall -Wextra -O2 -o endian endian.c` |
| `crc32.c` | 3.9 | Calcula y verifica el FCS de una trama Ethernet | `gcc -Wall -Wextra -O2 -o crc32 crc32.c` |
| `subred.c` | 4.3 | Calcula red, broadcast y rango de equipos de una dirección con prefijo | `gcc -Wall -Wextra -O2 -o subred subred.c` |
| `ipsum.c` | 4.5 | Suma de verificación del encabezado IPv4 | `gcc -Wall -Wextra -O2 -o ipsum ipsum.c` |
| `sistema/maquina.conf` | 4.8 | Configuración de dnsmasq para una red de banco | se instala en la ruta que dice el archivo |
| `tcp_servidor.c` | 5.3 | Servidor TCP de eco | `gcc -Wall -Wextra -O2 -o tcp_servidor tcp_servidor.c` |
| `tcp_cliente.c` | 5.4 | Cliente TCP: manda un texto y muestra la respuesta | `gcc -Wall -Wextra -O2 -o tcp_cliente tcp_cliente.c` |
| `mensajes.c` | 5.5 | Mensajes con el largo delante sobre TCP, servidor y cliente | `gcc -Wall -Wextra -O2 -o mensajes mensajes.c` |
| `udp_servidor.c` | 5.6 | Devuelve cada datagrama a quien lo mandó | `gcc -Wall -Wextra -O2 -o udp_servidor udp_servidor.c` |
| `udp_ping.c` | 5.6 | Mide la ida y vuelta de datagramas UDP: mínimo, promedio y máximo | `gcc -Wall -Wextra -O2 -o udp_ping udp_ping.c` |
| `mc_recibir.c` | 5.6 | Se anota en un grupo multicast y muestra lo que llega | `gcc -Wall -Wextra -O2 -o mc_recibir mc_recibir.c` |
| `poll_servidor.c` | 5.7 | Servidor de eco que atiende muchos clientes con un solo hilo | `gcc -Wall -Wextra -O2 -o poll_servidor poll_servidor.c` |
| `cliente_portable.c` | 5.10 | El mismo cliente TCP para Linux y para Windows | `gcc -Wall -Wextra -O2 -o cliente_portable cliente_portable.c`; en Windows, `gcc -Wall -Wextra -O2 -o cliente_portable.exe cliente_portable.c -lws2_32` |
| `raw_enviar.c` | 5.11 | Arma una trama Ethernet entera y la manda | `gcc -Wall -Wextra -O2 -o raw_enviar raw_enviar.c` |
| `raw_capturar.c` | 5.11 | Capturador mínimo: muestra las tramas de una tarjeta | `gcc -Wall -Wextra -O2 -o raw_capturar raw_capturar.c` |
| `ecat_contar.c` | 5.12 | Cuenta los SubDevices EtherCAT con una lectura a todos | `gcc -Wall -Wextra -O2 -o ecat_contar ecat_contar.c` |
| `34_scan_puertos.py` | 7.4 | Escáner de puertos TCP mínimo | no se compila |
| `probar.sh` | — | Compila y prueba los programas de esta carpeta | no se compila |
| `probar_raw.sh` | — | Prueba los tres programas de sockets crudos | no se compila |

Licencia: GPL-2.0-only. El texto está en [LICENSE](../LICENSE).

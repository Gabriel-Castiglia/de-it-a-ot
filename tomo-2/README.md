# Tomo 2: Linux de tiempo real y C embebido

Del kernel a la máquina.

Programas del tomo 2 de la colección «De IT a OT», con el mismo nombre que en el libro.

## Qué hace falta

Hace falta Linux con `gcc` y `make`; `probar.sh` pide además dos CPU o más. Las latencias que midas dependen de tu PC: solo se parecen a las del libro en un equipo con el kernel y el ajuste que el libro describe.

- **En banco y sin potencia.** Lo que toca la tarjeta del bus, las interrupciones o el MainDevice (`10_rt_aplicar.sh`, `ecat_contar`, `14_compilar_y_desplegar.sh` y todo `sistema/`) se usa con el MainDevice parado, la máquina detenida y la potencia de los accionamientos cortada. `sistema/maindevice.service` arranca el bus solo en cada encendido.
- `lazo`, `13_ciclico` y `09_inversion` piden prioridad de tiempo real: no se corren en la PC de una máquina en marcha.
- `10_rt_aplicar.sh` cambia el ajuste de la máquina y pide `sudo`. Léelo antes de correrlo. `10_rt_revisar.sh` y `11_ver_nic.sh` solo leen.
- Los archivos de `sistema/` son para un equipo de tiempo real. La ruta de cada uno está en su primer comentario o en la tabla. Cambia `<usuario>`, las direcciones y los nombres de las tarjetas por los tuyos.
- `12_asan.c`, `12_ub.c`, `12_analizador.c` y `13_carrera.c` tienen errores a propósito: son el tema de su sección. Con `-Wall -Wextra -O2`, `12_asan.c` da dos avisos, los mismos que muestra el libro.

## Cómo se prueba

```bash
bash probar.sh             # compila todo y corre lo que no cambia nada en la máquina
```

## Los archivos

El número con que empiezan algunos nombres es parte del nombre: no es el capítulo de este tomo. La sección está en la segunda columna.

Cada archivo lleva dos renglones de licencia que el libro no imprime. Si el libro cita un número de renglón de un programa, en el archivo es ese número más dos.

| Archivo | Sección | Qué hace | Cómo se compila |
|---|---|---|---|
| `ecat_contar.c` | Lo esencial para este tomo | Cuenta los SubDevices EtherCAT con una lectura a todos | `gcc -Wall -Wextra -O2 -o ecat_contar ecat_contar.c` |
| `hola.c` | 1.4 | Lee un archivo y lo muestra con llamadas al sistema directas | `gcc -Wall -Wextra -O2 -o hola hola.c` |
| `costos.c` | 1.4 | Mide cuánto cuesta cruzar al kernel y tocar memoria nueva | `gcc -Wall -Wextra -O2 -o costos costos.c` |
| `sistema/run-service.sh` | 2.8 | Lanzador del MainDevice para systemd | se copia a `/opt/maindevice/` |
| `sistema/maindevice.service` | 2.8 | Servicio de systemd del MainDevice | se instala en `/etc/systemd/system/` |
| `sistema/99-banco.yaml` | 2.9 | Direcciones fijas con netplan | se instala en la ruta que dice el archivo |
| `sistema/99-bus.conf` | 2.9 | Tarjetas que NetworkManager no maneja | se instala en la ruta que dice el archivo |
| `sistema/nftables.conf` | 2.9 | Cortafuegos mínimo de una máquina de banco | se instala en la ruta que dice el archivo |
| `lazo.c` | 3.6 | Lazo periódico que mide cuán tarde lo despierta el kernel | `gcc -Wall -Wextra -O2 -o lazo lazo.c` |
| `09_inversion.c` | 4.3 y 4.7 | Inversión de prioridad con tres hilos en una CPU | `gcc -Wall -Wextra -O2 -pthread -o 09_inversion 09_inversion.c` |
| `09_cola.c` | 4.7 | Cola de mensajes por copia, y la trampa de pasar punteros | `gcc -Wall -Wextra -O2 -pthread -o 09_cola 09_cola.c` |
| `10_rt_aplicar.sh` | 5.6 | Aplica el ajuste de tiempo real que se pierde al reiniciar | no se compila |
| `10_rt_revisar.sh` | 5.6 | Revisa el ajuste de tiempo real sin cambiar nada | no se compila |
| `10_sostener_latencia.c` | 5.6 | Mantiene abierto `/dev/cpu_dma_latency` | `gcc -Wall -Wextra -O2 -o 10_sostener_latencia 10_sostener_latencia.c` |
| `sistema/rt-ajuste.conf` | 5.6 | Qué CPU hace qué; lo leen `10_rt_aplicar.sh` y `rt-ajuste.service` | se instala en la ruta que dice el archivo |
| `sistema/rt-ajuste.service` | 5.6 | Aplica el ajuste en cada arranque | se instala en la ruta que dice el archivo |
| `sistema/rt-cpu-dma-latency.service` | 5.6 | Corre `10_sostener_latencia` como servicio | se instala en la ruta que dice el archivo |
| `sistema/sysctl.d/90-rt.conf` | 5.6 | Parámetros del kernel para tiempo real | se instala en la ruta que dice el archivo |
| `sistema/limits.d/90-rt.conf` | 5.6 | Límites de prioridad y de memoria bloqueada | se instala en la ruta que dice el archivo |
| `11_pagemap.c` | 6.2 | Muestra los marcos físicos que hay detrás de un búfer | `gcc -Wall -Wextra -O2 -o 11_pagemap 11_pagemap.c` |
| `11_ver_nic.sh` | 6.3 | Recorre BIOS, DMAR, grupos y driver de cada tarjeta de red | no se compila |
| `sistema/nic-sin-retencion@.service` | 6.4 | Quita la espera de interrupciones de una interfaz | se instala en la ruta que dice el archivo |
| `sistema/dpdk-bind.sh` | 6.5 | Pasa una tarjeta al driver que usa DPDK | se instala en la ruta que dice el archivo |
| `sistema/dpdk-bind.service` | 6.5 | Corre `dpdk-bind.sh` en cada arranque | se instala en la ruta que dice el archivo |
| `12_trama.c` | 7.3 | Lee el encabezado de un datagrama EtherCAT de tres maneras | `gcc -std=c11 -Wall -Wextra -O2 -o trama 12_trama.c` |
| `12_registros.c` | 7.3 | Mapea los registros de un periférico con una `struct` | `gcc -std=c11 -Wall -Wextra -O2 -o reg 12_registros.c` |
| `12_espera.c` | 7.4 | Una bandera que cambia otro hilo, con y sin `volatile` | `gcc -O2 -pthread 12_espera.c -o espera`; con `volatile`, agrega `-DCON_VOLATILE` |
| `12_ub.c` | 7.5 | Un control de desborde que el optimizador puede borrar | `gcc -O0 -Wall -Wextra 12_ub.c -o ub`; con el detector, `gcc -O1 -g -fsanitize=undefined 12_ub.c -o ub_san` |
| `12_modulos/main.c` | 7.6 | Programa que usa el módulo `sensor` | `make`, dentro de `12_modulos` |
| `12_modulos/sensor.c` | 7.6 | Implementación del módulo | lo compila `make` |
| `12_modulos/sensor.h` | 7.6 | Lo que el resto del programa ve del módulo | lo incluyen `main.c` y `sensor.c` |
| `12_modulos/Makefile` | 7.6 | Compila solo lo que cambió | `make` |
| `12_asan.c` | 7.7 | Un error de memoria sin síntomas, hasta que se mide | `gcc -std=c11 -g -O1 -fsanitize=address -fno-omit-frame-pointer 12_asan.c -o asan` |
| `12_plugin/plugin.c` | 7.8 | Aplicación que otro programa carga mientras corre | `gcc -O2 -fPIC -fvisibility=hidden -shared plugin.c -o libplugin.so` |
| `12_plugin/anfitrion.c` | 7.8 | Carga el plugin con `dlopen` y busca sus funciones por nombre | `gcc -O2 anfitrion.c -o anfitrion -ldl` |
| `app_api.h` | 7.8 | Puntos de entrada que el stack busca por nombre | se incluye desde una aplicación |
| `12_analizador.c` | 7.9 | Dos errores que `-Wall -Wextra -O0` deja pasar | `gcc -std=c11 -Wall -Wextra -O0 -fanalyzer -c 12_analizador.c` |
| `13_carrera.c` | 8.1 | Dos hilos suman en el mismo contador: sin protección, con mutex y con atómica | `gcc -std=c11 -Wall -Wextra -O2 13_carrera.c -o 13_carrera -pthread` |
| `13_ciclico.c` | 8.1 | Hilo cíclico de tiempo real que mide cuán tarde despierta | `gcc -std=c11 -Wall -Wextra -O2 13_ciclico.c -o 13_ciclico -pthread` |
| `13_doble_bufer.c` | 8.4 | Pasa la imagen de proceso entre dos hilos de tres maneras | `gcc -std=c11 -Wall -Wextra -O2 13_doble_bufer.c -o 13_doble_bufer -pthread` |
| `14_memoria.c` | 9.1 | A qué sección de memoria va cada variable | `gcc -O2 14_memoria.c -o app -Wl,-Map=app.map` |
| `14_c_viejo.c` | 9.2 | C anterior a C23 | `gcc -std=gnu17 -Wall -c 14_c_viejo.c` |
| `14_compilar_y_desplegar.sh` | 9.3 | Compila en la WSL y copia el `.so` al equipo. Cambia antes la dirección de destino | no se compila |
| `compilar.bat` | 9.3 | Llama desde Eclipse, en Windows, a la compilación en la WSL | no se compila |
| `sistema/depurar.socket` | 9.3 | Espera la conexión del depurador | se instala en la ruta que dice el archivo |
| `sistema/depurar@.service` | 9.3 | Arranca `gdbserver` con cada conexión | se instala en la ruta que dice el archivo |
| `14_fecha.c` | 9.7 | Un binario que cambia en cada compilación | `gcc -O2 14_fecha.c -o fecha` |
| `35_macro_extern.c` | 10.5 | La función que el stack dejó de exportar | `gcc -std=c11 -Wall -Wextra -O2 35_macro_extern.c -o 35_macro_extern`. Con `-DMAL` no compila, a propósito |
| `probar.sh` | — | Compila y prueba los programas de esta carpeta | no se compila |

Licencia: GPL-2.0-only. El texto está en [LICENSE](../LICENSE).

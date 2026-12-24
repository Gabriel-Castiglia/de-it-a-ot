# Tomo 3: EtherCAT en la práctica

Del primer SubDevice al MainDevice.

Programas del tomo 3 de la colección «De IT a OT», con el mismo nombre que en el libro.

## Qué hace falta

Hace falta Linux con `gcc` y Python 3, sin bibliotecas aparte. Con `tshark` instalado, `probar.sh` también lee las capturas que fabrican los programas.

- `16_contadores.c` y `20_soem_maindevice.c` hablan con una red EtherCAT real y se corren con `sudo`. Los demás simulan la red o el servo.
- `20_soem_maindevice.c` usa la biblioteca SOEM 2.x, que se baja y se compila aparte (sección 5.2).
- Los archivos de `sistema/` son para el equipo que corre el MainDevice. Cambia `<usuario>` y las rutas por las tuyas.

## Antes de correrlos en un equipo real

Estos programas son para un banco de pruebas, no para una máquina en servicio.

- `16_contadores.c` y `20_soem_maindevice.c` hablan con todos los SubDevices de la red. Se corren sin otro MainDevice en el bus, con las salidas sin nada conectado y los drives sin potencia. `20_soem_maindevice.c` lleva la red a Op y escribe salidas.
- Los programas `21_*` mueven un servo simulado y dan solos las órdenes de habilitar y de mover, para que la simulación corra. En un equipo real las da una persona: `21_pp_1eje.c` marca el lugar con `orden_operador()`. Antes de probar con un motor, lee la sección 6.5.
- `sistema/maindevice.service` arranca el MainDevice solo, también después de un corte de luz o de una caída. Tiene que terminar en Op, con los ejes sin habilitar (sección 5.5).
- `sistema/dpdk-bind.sh` le quita la tarjeta a Linux. No pongas ahí la dirección de la tarjeta por la que entras por SSH.
- Ninguno es una función de seguridad. La parada de emergencia y el STO van por su propio circuito.

## Cómo se prueba

```bash
bash probar.sh                                           # todo menos SOEM
SOEM=~/SOEM SOEM_BUILD=~/build bash probar.sh            # compila también 20_soem_maindevice.c
```

## Los archivos

El número con que empiezan algunos nombres es parte del nombre: no es el capítulo de este tomo. La sección está en la segunda columna.

Cada archivo lleva dos renglones de licencia que el libro no imprime. Si el libro cita un número de renglón de un programa, en el archivo es ese número más dos.

| Archivo | Sección | Qué hace | Cómo se compila |
|---|---|---|---|
| `16_datagramas.c` | 1.2 | Una trama EtherCAT recorre tres SubDevices simulados | `gcc -std=c11 -Wall -Wextra -O2 16_datagramas.c -o 16_datagramas` |
| `16_contadores.c` | 1.5 | Lee los contadores de error de todos los SubDevices con una trama | `gcc -std=c11 -Wall -Wextra -O2 16_contadores.c -o 16_contadores` |
| `17_pdo_mapeo.c` | 2.2 | Lee una lista de mapeo de PDO como la lee un MainDevice | `gcc -std=c11 -Wall -Wextra -O2 17_pdo_mapeo.c -o 17_pdo_mapeo` |
| `17_esi_ejemplo.xml` | 2.3 | ESI mínimo, de un fabricante y un equipo inventados | dato para `17_leer_esi.py` |
| `17_leer_esi.py` | 2.3 | Muestra en una pantalla lo primero que se mira de un ESI | no se compila |
| `18_dc_retardos.c` | 3.3 | Las tres cuentas de Distributed Clocks | `gcc -std=c11 -Wall -Wextra -O2 18_dc_retardos.c -o 18_dc_retardos` |
| `19_sii.c` | 4.2 | Lee el contenido de la EEPROM (SII) de un SubDevice | `gcc -std=c11 -Wall -Wextra -O2 19_sii.c -o 19_sii` |
| `19_subdevice_eventos.c` | 4.4 | Esqueleto de una aplicación de SubDevice, con la pila simulada | `gcc -std=c11 -Wall -Wextra -O2 19_subdevice_eventos.c -o 19_subdevice_eventos -pthread` |
| `19_presupuesto_trama.c` | 4.6 | Cuántas tramas por ciclo pide una imagen de proceso | `gcc -std=c11 -Wall -Wextra -O2 19_presupuesto_trama.c -o 19_presupuesto_trama` |
| `20_soem_maindevice.c` | 5.2 | MainDevice completo con SOEM | `gcc -Wall -Wextra -O2` con las rutas de SOEM y `-lsoem -lpthread -lrt`; la orden entera está en `probar.sh` |
| `20_maindevice_sim.c` | 5.4 | El contrato entre un MainDevice y su aplicación, sin red | `gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -rdynamic -DVERSION_MD=2 20_maindevice_sim.c -o md_v2 -ldl`; la versión vieja, con `-DVERSION_MD=1` |
| `20_app_vieja.c` | 5.4 | Aplicación que trabaja en el hilo del MainDevice | `gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -shared -fPIC 20_app_vieja.c -o libapp_vieja.so` |
| `20_app_nueva.c` | 5.4 | La misma lógica en un hilo propio | `gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -shared -fPIC -pthread 20_app_nueva.c -o libapp_nueva.so` |
| `sistema/run-service.sh` | 5.5 | Lanzador del MainDevice | se copia a la carpeta del MainDevice |
| `sistema/maindevice.service` | 5.5 | Servicio de systemd del MainDevice | se instala en `/etc/systemd/system/` |
| `sistema/dpdk-bind.sh` | 5.5 | Pasa una tarjeta al driver que usa DPDK | se instala en la ruta que dice el archivo |
| `sistema/dpdk-bind.service` | 5.5 | Corre `dpdk-bind.sh` en cada arranque | se instala en la ruta que dice el archivo |
| `13_ciclico.c` | 5.6 | Hilo cíclico de tiempo real; el programa se explica en el tomo 2 | `gcc -std=c11 -Wall -Wextra -O2 13_ciclico.c -o 13_ciclico -pthread` |
| `20_verificar_app.sh` | 5.7 | Comprueba, sin arrancar ninguno de los dos, si una aplicación va con un MainDevice | no se compila |
| `20_monitor.sh` | 5.8 | Anota en CSV el estado de un proceso, para corridas largas | no se compila |
| `21_cia402.h` | 6.2 | Constantes de CiA 402 y decodificación de la palabra de estado | lo incluyen los programas `21_*` |
| `21_estados.c` | 6.2 | Decodifica palabras de estado de un drive y dice qué mandar | `gcc -std=c11 -Wall -Wextra -O2 21_estados.c -o 21_estados` |
| `21_unidades.c` | 6.4 | Unidades de usuario de un servo, y qué pasa si se confunden | `gcc -std=c11 -Wall -Wextra -O2 21_unidades.c -o 21_unidades` |
| `21_drive_sim.h` | 6.5 | Servo CiA 402 simulado | lo incluyen las aplicaciones `21_*` |
| `21_app_comun.h` | 6.5 | Lo que comparten las tres aplicaciones de ejes | lo incluyen las aplicaciones `21_*` |
| `21_pp_1eje.c` | 6.5 | Posición por perfil (PP) para un eje | `gcc -std=c11 -Wall -Wextra -O2 21_pp_1eje.c -o 21_pp_1eje -lm` |
| `21_csp_1eje.c` | 6.6 | Posición cíclica sincronizada (CSP) para un eje | `gcc -std=c11 -Wall -Wextra -O2 21_csp_1eje.c -o 21_csp_1eje -lm` |
| `21_pp_2ejes.c` | 6.7 | Búsqueda de origen y posición por perfil con dos ejes | `gcc -std=c11 -Wall -Wextra -O2 21_pp_2ejes.c -o 21_pp_2ejes -lm` |
| `22_grilla.c` | 7.3 | Por qué un lazo periódico no debe reiniciar su referencia de tiempo | `gcc -std=c11 -Wall -Wextra -O2 22_grilla.c -o 22_grilla` |
| `22_eni_ejemplo.xml` | 7.4 | ENI reducido, con la forma de uno real | dato para `22_eni_a_blob.py` |
| `22_eni_a_blob.py` | 7.4 | Convierte un ENI en un bloque binario plano | no se compila |
| `22_leer_blob.c` | 7.4 | Recorre ese bloque sin asignar memoria y lo verifica | `gcc -std=c11 -Wall -Wextra -O2 22_leer_blob.c -o 22_leer_blob` |
| `23_ecat_pcap.py` | 8.2 | Fabrica una captura EtherCAT para practicar filtros | no se compila |
| `23_ecat_arranque.py` | 8.2 | Fabrica la captura de un arranque, de Init a Op | no se compila |
| `35_acumulador.c` | 9.5 | La corrección de espera que desborda | `gcc -std=c11 -Wall -Wextra -O2 35_acumulador.c -o 35_acumulador` |
| `probar.sh` | — | Compila y prueba los programas de esta carpeta | no se compila |

Licencia: GPL-2.0-only. El texto está en [LICENSE](../LICENSE).

# Paquetes ROS 2

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

| Paquete | Qué es |
|---|---|
| `step_test_mode/` | Modo externo **StepTest**: doublet de superficie, trim filtrado, óvalo y *handoff*. Es el código vigente (antes en la carpeta `Ruben/`), idéntico al que compila en WSL. |
| `step_test_mode/_respaldo_20261009/` | Versión original de `Ruben/` antes de las correcciones del 2026-10-09. |
| `mi_modo_fw/` | Plantilla mínima de modo de ala fija (ver `docs/GUIA_PX4_ROS2_MODOS.md` §4). |

## Archivos de parámetros de `step_test_mode`

En Linux, `step_test.yaml` y `Step_Test.YAML` son archivos distintos. Windows no distingue
mayúsculas, así que aquí se guardan en carpetas separadas:

| En este repositorio | En el workspace (Linux) | Uso |
|---|---|---|
| `config/step_test.yaml` | `~/ros2_ws/src/step_test_mode/config/step_test.yaml` | SITL (perfil `sitl` de la app) |
| `config/pi/Step_Test.YAML` | `~/ros2_ws/src/step_test_mode/config/Step_Test.YAML` | Raspberry Pi (perfil `hardware`) |

`config/pi/Step_Test.YAML` es la copia que tenía WSL, sincronizada desde la Pi el 2026-10-09.
Si la Pi tiene ajustes posteriores, manda el archivo de la Pi.

## Instalar o actualizar en WSL (SITL)

```bash
# PC, terminal Ubuntu (WSL2)
R=/mnt/d/ESCUELA/UNAQ/CUATRIMESTRE_7/App_FlightMode/ros2/step_test_mode
P=~/ros2_ws/src/step_test_mode
cp -r $P ~/step_test_mode_backup_$(date +%Y%m%d_%H%M)     # respaldo
cp $R/src/*.cpp $P/src/ && cp $R/include/*.hpp $P/include/
cp $R/CMakeLists.txt $R/package.xml $P/
source /opt/ros/jazzy/setup.bash && cd ~/ros2_ws
colcon build --packages-select step_test_mode --symlink-install
```

Los YAML no se copian para no pisar los parámetros de la máquina. Edítalos desde la pestaña
**Diseñador** de la app.

## Instalar o actualizar en la Raspberry Pi

`studio/tools/enviar_a_pi.ps1` envía `studio/`, `ros2/` y la guía a `~/App_FlightMode` en la
Pi. Después:

```bash
# Raspberry Pi, terminal (SSH)
R=~/App_FlightMode/ros2/step_test_mode
P=~/ros2_ws/src/step_test_mode
cp -r $P ~/step_test_mode_backup_$(date +%Y%m%d_%H%M)     # respaldo
cp $R/src/*.cpp $P/src/ && cp $R/include/*.hpp $P/include/
cp $R/CMakeLists.txt $R/package.xml $P/
source /opt/ros/jazzy/setup.bash && cd ~/ros2_ws
MAKEFLAGS=-j1 colcon build --packages-select step_test_mode --symlink-install   # -j1: Pi 4 de 2 GB
```

Si el reloj de la Pi está desajustado y `colcon` termina en segundos sin compilar, borra `~/ros2_ws/build/step_test_mode` y vuelve a compilar.

Antes de volar, flashea el firmware de `firmware/` (sin él el nodo no recibe
`vehicle_angular_velocity` ni `actuator_servos`) y ejecuta **Diagnóstico** en la app.

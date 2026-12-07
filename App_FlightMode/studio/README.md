# FlightMode Studio — Manual de uso

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

FlightMode Studio es un panel web para **orquestar, monitorear y configurar modos de vuelo
externos PX4 + ROS 2**. Hoy está configurado para el modo `StepTest` (`step_test_mode`), que
aplica un `surface_doublet` sobre el elevador del Bixler. Sirve para cualquier modo externo:
basta con agregar un perfil y un esquema.

> Este documento explica **la app**. Los conceptos de PX4, ROS 2 y cómo crear un modo de
> vuelo desde cero están en [`../docs/GUIA_PX4_ROS2_MODOS.md`](../docs/GUIA_PX4_ROS2_MODOS.md).

---

## Inicio rápido

1. **Instala** (una vez): en WSL2, `sudo apt install -y tmux`; en la Pi, envíala con
   `tools/enviar_a_pi.ps1` (sección 3.2).
2. **Arranca**: `cd studio && ./run.sh --host 0.0.0.0` → copia la URL con `?token=...`.
3. **Conéctate** desde la laptop, tablet o teléfono: misma red, Tailscale, hotspot, cable o
   SSH. La [tabla de la sección 4.2](#42-cómo-me-conecto-elige-según-tu-situación) indica
   cuál usar.
4. En la página: elige el **perfil** (Hardware o SITL) → pestaña **Diagnóstico** (todo en
   verde) → **Diseñador** (revisa y guarda parámetros) → **▶ Iniciar perfil**.
5. Antes del vuelo, **Checklist y ensayo** → *Registrar ensayo* (guarda el YAML usado).
6. Activa el modo desde **QGroundControl o el switch RC** y sigue el estado en la barra
   superior.
7. Tras aterrizar y desarmar: **Datos** → *Procesar en* tu `ensayo_NNN` → revisa avisos y
   figuras → **Descargar ZIP**. En SITL, **■ Detener todo** e inicia de nuevo entre vuelos.

---

## Índice

1. [Qué hace](#1-qué-hace)
2. [Cómo funciona por dentro](#2-cómo-funciona-por-dentro)
3. [Instalación](#3-instalación)
4. [Arranque y acceso](#4-arranque-y-acceso)
5. [La interfaz, pestaña por pestaña](#5-la-interfaz-pestaña-por-pestaña)
6. [Flujos de trabajo](#6-flujos-de-trabajo)
7. [Configuración: `profiles.yaml`](#7-configuración-profilesyaml)
8. [Configuración: esquema de parámetros](#8-configuración-esquema-de-parámetros)
9. [Agregar un modo de vuelo nuevo a la app](#9-agregar-un-modo-de-vuelo-nuevo-a-la-app)
10. [Archivos que genera la app](#10-archivos-que-genera-la-app)
11. [Solución de problemas](#11-solución-de-problemas)
12. [Seguridad y límites](#12-seguridad-y-límites)
13. [Historial de cambios](#13-historial-de-cambios)

---

## 1. Qué hace

| Función | Descripción |
|---|---|
| **Orquestar terminales** | Lanza agente Micro XRCE-DDS, nodo ROS 2, `topic echo`, shell, PX4 SITL, etc., **en orden** y espera a que cada uno esté listo antes del siguiente. |
| **Terminales en el navegador** | Cada proceso es una terminal interactiva (puedes escribir en ella) desde PC, tablet o teléfono. |
| **Persistencia** | Los procesos viven en `tmux`: si se cae el WiFi, cierras el navegador o reinicias la app, **el nodo sigue corriendo**. |
| **Telemetría en vivo** | Estado del ensayo (`SETTLING`, `STEP_ACTIVE`, …) y series de tópicos ROS 2 (consigna, velocidad, altitud). |
| **ABORTAR** | Llama al servicio `abort` del nodo por un cliente rclpy ya conectado (~40 ms). Si falla, reintenta con la CLI `ros2`. |
| **Diseñador de maniobra** | Edita el YAML de parámetros con validación de tipos/rangos, vista previa temporal y espectral de la excitación, métricas de vuelo y calibración del elevador. |
| **Diagnóstico** | Comprueba entorno, compilación, UART, permisos, YAML, índice de servo y **suscripciones del nodo sin publicador** (en vivo). |
| **Checklist y registro** | Checklist de banco/SITL y creación de la carpeta `ensayo_NNN/` con metadatos. |
| **Datos (ULog → ZIP)** | Lista los ULog (SITL los toma de PX4; en hardware se suben), los procesa en el ensayo (CSV, figuras, métricas preliminares de cada doublet, avisos de calidad) y descarga todo en un **ZIP**. |

---

## 2. Cómo funciona por dentro

```
 Navegador (PC / tablet / teléfono)
        │ HTTP + WebSocket (token)
        ▼
 ┌──────────────────── Raspberry Pi 5  o  WSL2 ────────────────────┐
 │ servidor FlightMode Studio (Python, FastAPI)                     │
 │   ├─ orquestador ──► tmux, socket "flightmode"                   │
 │   │                    ├─ fm_<perfil>_agent  MicroXRCEAgent      │
 │   │                    ├─ fm_<perfil>_node   ros2 run …          │
 │   │                    └─ …                                      │
 │   └─ puente rclpy (ros_bridge.py) ── telemetría, abort, grafo ROS │
 └──────────────────────────────────────────────────────────────────┘
```

- **Las terminales web son sólo "ventanas"** a sesiones tmux (`tmux attach`). Cerrar la
  pestaña no detiene nada.
- **"Lista"** se detecta buscando una expresión regular en la salida de la terminal
  (p. ej. `session established` en el agente, `registrado` en el nodo).
- **El puente rclpy** es un único proceso Python con el entorno ROS cargado. Se suscribe a
  los tópicos de `monitors`, atiende ABORTAR y consulta el grafo ROS para el diagnóstico.
  Arranca solo cuando hay alguna terminal del perfil activa.
- Toda la configuración está en archivos YAML editables (`config/`).

---

## 3. Instalación

Requisitos: **Ubuntu 24.04 + ROS 2 Jazzy + tmux + Python 3.12** (Raspberry Pi 4/5 o WSL2).
La app no instala ROS 2, PX4 ni el agente: usa los que ya tengas.

La primera ejecución de `run.sh` instala `fastapi`, `uvicorn` y `pyyaml` de forma aislada
(en `.venv/` o `.pydeps/`), sin tocar el Python del sistema. **Esa primera vez necesita
internet**; después funciona sin conexión. Las dependencias se instalan para la arquitectura
de la máquina (x86_64 en la PC, aarch64 en la Pi). Si copias una carpeta ya instalada a otra
arquitectura, `run.sh` lo detecta y las reinstala.

### 3.1 En WSL2 (PC, para SITL)

```bash
# PC, terminal Ubuntu (WSL2)
sudo apt install -y tmux
sudo apt install -y ros-jazzy-ros-gz     # puente /clock de Gazebo (perfil SITL)
sudo apt install -y python3-venv         # opcional: sin él la app usa ./.pydeps
cd /mnt/d/ESCUELA/UNAQ/CUATRIMESTRE_7/App_FlightMode/studio
./run.sh                                 # primera vez: instala dependencias
```

### 3.2 En la Raspberry Pi (hardware)

**Paso 1 — Comprobar lo que la Pi ya debe tener.** Son los mismos requisitos del ensayo
manual:

```bash
# Raspberry Pi, terminal
ls /opt/ros/jazzy/setup.bash                                   # ROS 2 Jazzy
ls ~/ros2_ws/install/step_test_mode                            # paquete compilado
which MicroXRCEAgent                                           # agente
ls -l /dev/ttyAMA0 && groups | grep -o dialout                 # UART y permisos
ls ~/ros2_ws/src/step_test_mode/config/Step_Test.YAML          # parámetros
```

Si falta algo, sigue `manual/main.tex` (instalación en la Raspberry Pi) antes de continuar.

**Paso 2 — Preparar la Pi (una vez).**

```bash
# Raspberry Pi, terminal
sudo apt update
sudo apt install -y tmux openssh-server   # openssh-server: para enviar archivos desde la PC
hostname -I                               # anota la IP de la Pi
whoami                                    # anota tu usuario
```

**Paso 2b — Raspberry Pi 4 / CM4 (una vez, después de enviar la app en el paso 3).**
La misma microSD sirve en Pi 4 y Pi 5. En la Pi 4 hay que ajustar el UART y conviene arrancar sin
escritorio (2 GB de RAM):

```bash
# Raspberry Pi, terminal
sudo bash ~/App_FlightMode/studio/tools/preparar_pi4.sh      # UART [pi4] disable-bt, grupo video, modo texto, NTP IPv4
sudo bash ~/App_FlightMode/studio/tools/crear_hotspot_pi.sh FlightMode CLAVE   # red propia de respaldo (opcional)
(crontab -l 2>/dev/null | grep -v iniciar_app.sh; echo "@reboot sleep 20 && $HOME/App_FlightMode/studio/tools/iniciar_app.sh >> $HOME/flightmode_cron.log 2>&1") | crontab -
sudo reboot
```

Con esto la app arranca sola al encender. Para conectarse en campo desde la laptop o el
teléfono, sin teclado, ver [`../docs/CONEXION_RASPBERRY.md`](../docs/CONEXION_RASPBERRY.md). En la
Pi 4 de 2 GB, compila con `MAKEFLAGS=-j1 colcon build ...`.

**Paso 3 — Enviar la app desde la PC.** Elige una opción.

*Opción A — Por la red, con el script (recomendado).* La PC y la Pi deben verse: misma red,
Tailscale, hotspot o cable (sección 4.2).

```powershell
# PC, PowerShell de Windows
cd D:\ESCUELA\UNAQ\CUATRIMESTRE_7\App_FlightMode\studio\tools
.\enviar_a_pi.ps1 -Destino usuario@192.168.137.50     # tu usuario e IP de la Pi
```

El script:

- empaqueta `studio/`, `ros2/` (paquetes) y la guía, **sin** las dependencias de la PC (~130 KB);
- lo copia con `scp`, pidiendo la contraseña de la Pi;
- lo desempaqueta en `~/App_FlightMode` y deja `run.sh` ejecutable;
- **conserva el `profiles.yaml` que ya tenga la Pi** (p. ej. con `servo_index_verified`) y
  deja el de la PC como `profiles.nuevo.yaml`. Para sobrescribirlo, agrega
  `-ReemplazarPerfiles`.

Si PowerShell bloquea el script ("la ejecución de scripts está deshabilitada"), ejecútalo
así: `powershell -ExecutionPolicy Bypass -File .\enviar_a_pi.ps1 -Destino usuario@IP`.

**Sin contraseña (llave SSH, recomendado).** Si existe `~/.ssh/flightmode_pi` en la PC, el
script la usa automáticamente (`-Llave` para indicar otra). Para crearla y autorizarla en la Pi,
una sola vez:

```powershell
# PC, PowerShell de Windows (pide la contraseña de la Pi una vez)
ssh-keygen -t ed25519 -C flightmode-pc -f $env:USERPROFILE\.ssh\flightmode_pi   # Enter dos veces: sin frase
Get-Content $env:USERPROFILE\.ssh\flightmode_pi.pub | ssh usuario@IP-de-la-Pi "mkdir -p ~/.ssh && chmod 700 ~/.ssh && cat >> ~/.ssh/authorized_keys && chmod 600 ~/.ssh/authorized_keys && sed -i 's/\r$//' ~/.ssh/authorized_keys"
```

No copies la llave a mano: un solo carácter distinto hace que la Pi la rechace
(`ssh-keygen -lf ~/.ssh/authorized_keys` respondería "is not a public key file").

*Opción B — Con una memoria USB.*

```powershell
# PC, PowerShell de Windows
cd D:\ESCUELA\UNAQ\CUATRIMESTRE_7\App_FlightMode\studio\tools
.\enviar_a_pi.ps1 -SoloEmpaquetar      # crea App_FlightMode\flightmode_pi.tgz
```

Copia `flightmode_pi.tgz` a la USB y, en la Pi:

```bash
# Raspberry Pi, terminal (ajusta la ruta de la USB)
mkdir -p ~/App_FlightMode
tar -xzf /media/$USER/<USB>/flightmode_pi.tgz -C ~/App_FlightMode
chmod +x ~/App_FlightMode/studio/run.sh
```

> No copies la carpeta `studio/` a mano tal cual. Si incluye `.pydeps/` o `.venv/` de la PC
> funcionará igual (se reinstalan solas), pero copiarás ~40 MB inútiles.

**Paso 4 — Primer arranque en la Pi (con internet).**

```bash
# Raspberry Pi, terminal
cd ~/App_FlightMode/studio
./run.sh --host 0.0.0.0
```

La primera vez tarda uno o dos minutos instalando dependencias. Al final imprime la URL con el
token. Desde aquí sigue la sección 4 para conectarte desde la laptop.

**Paso 5 — Verificar el perfil Hardware.** En la página: perfil **Hardware** → pestaña
**Diagnóstico**. Si algún dato de tu Pi difiere de los valores por defecto (nombre del YAML,
puerto serie, paquete o nodo), corrígelo en la pestaña **Perfiles**:

| Variable | Valor por defecto | Debe coincidir con |
|---|---|---|
| `params_file` | `~/ros2_ws/src/step_test_mode/config/Step_Test.YAML` | Tu YAML real (ojo con mayúsculas) |
| `serial_dev` / `baud` | `/dev/ttyAMA0` / `921600` | El UART y `SER_TEL2_BAUD` |
| `package` / `executable` / `node` | `step_test_mode` / `step_test_node` / `/step_test_node` | Tu paquete compilado |

**Para actualizar** la app más adelante, repite el paso 3. Tus perfiles de la Pi se conservan.

---

## 4. Arranque y acceso

Hay que resolver dos cosas: **dónde corre la app** (Raspberry Pi o tu PC con WSL2) y
**cómo llega tu navegador a ella** (misma red, Tailscale, hotspot, cable o SSH).

### 4.1 Arrancar la app

**En la Raspberry Pi (hardware real):**

```bash
# Raspberry Pi, terminal (SSH o local)
cd ~/App_FlightMode/studio
./run.sh --host 0.0.0.0
# o, en segundo plano (como al encender):  ~/App_FlightMode/studio/tools/iniciar_app.sh
```

Si se instaló el arranque automático (paso 2b), la app ya está corriendo 1–2 min después de
encender la Pi.

**En tu PC con WSL2 (simulación SITL):**

```bash
# PC, terminal Ubuntu (WSL2)
cd /mnt/d/ESCUELA/UNAQ/CUATRIMESTRE_7/App_FlightMode/studio
./run.sh --host 0.0.0.0
```

En ambos casos la consola muestra una línea como esta:

```
  FlightMode Studio → http://raspberrypi:8800/?token=TU_TOKEN
```

Guarda el **token** (el texto después de `token=`); la página lo pide la primera vez.

> `--host 0.0.0.0` permite entrar desde otros dispositivos. Sin esa opción la app sólo
> acepta conexiones de la misma máquina, que es lo que se usa con el túnel SSH (opción E).

### 4.2 ¿Cómo me conecto? Elige según tu situación

| Situación | Opción recomendada | Dirección a abrir |
|---|---|---|
| App en WSL2 y navegador en la **misma PC** | Directo | `http://localhost:8800` |
| Pi o PC y tu dispositivo en el **mismo Wi-Fi** | Red local | `http://<IP-de-la-Pi>:8800` |
| **Redes distintas**, fuera de casa o con datos móviles | **Tailscale** (A) | `http://<IP-100.x>:8800` |
| **En campo sin internet ni router** | **Hotspot de la Pi** (B) | `http://10.42.0.1:8800` |
| En campo, con el teléfono a la mano | Hotspot del teléfono (C) | `http://<IP-de-la-Pi>:8800` |
| Laptop y Pi juntas, sin Wi-Fi fiable | **Cable Ethernet directo** (D) | `http://10.42.0.1:8800` |
| Sólo tienes acceso SSH a la Pi | Túnel SSH (E) | `http://localhost:8800` |

La primera vez agrega `?token=<token>` al final de la dirección, por ejemplo
`http://10.42.0.1:8800/?token=TU_TOKEN`. El navegador lo recuerda.

**¿Cuál es la IP de la Pi?** Ejecuta `hostname -I` en la Pi. La primera dirección suele ser
la del Wi-Fi o la del Ethernet.

### 4.3 Opciones de conexión, paso a paso

#### Mismo Wi-Fi (red local)

1. Conecta la Pi (o la PC) y tu laptop o teléfono al **mismo** router.
2. En la Pi: `hostname -I` → por ejemplo `192.168.0.40`.
3. Abre `http://192.168.0.40:8800/?token=<token>`.

Si la app corre en **WSL2**, los otros dispositivos no ven WSL directamente, porque WSL2 está
detrás de una NAT. Ejecuta el reenviador en Windows:

```powershell
# PC, PowerShell de Windows
cd D:\ESCUELA\UNAQ\CUATRIMESTRE_7\App_FlightMode\studio\tools
python lan_proxy.py
```

Imprime las direcciones para la tablet o el teléfono (p. ej. `http://192.168.0.25:8800/...`).
La primera vez Windows pregunta por el firewall de Python: marca **redes privadas y
públicas**. Si tu Wi-Fi está como "red pública" y no marcas esa casilla, nadie podrá entrar.

#### A. Tailscale: redes distintas o desde cualquier lugar *(recomendado)*

Tailscale crea una red privada cifrada entre tus dispositivos aunque estén en redes distintas
(casa, universidad, datos móviles). Es gratis para uso personal. Tu PC ya lo tiene instalado
(`100.80.188.36`).

1. **Pi** (una sola vez):
   ```bash
   # Raspberry Pi, terminal
   curl -fsSL https://tailscale.com/install.sh | sh
   sudo tailscale up            # muestra un enlace: inicia sesión con tu cuenta
   tailscale ip -4              # anota la IP 100.x.x.x de la Pi
   ```
2. **Teléfono o tablet**: instala la app **Tailscale** (Play Store / App Store) e inicia
   sesión **con la misma cuenta**.
3. **Laptop con Windows**: ya está instalado; verifica que diga *Connected*.
4. Abre `http://<IP-100.x-de-la-Pi>:8800/?token=<token>`. Con MagicDNS activado también
   funciona `http://<nombre-de-la-pi>:8800`.

Si la app corre en **WSL2**, deja `lan_proxy.py` corriendo en Windows y usa la IP 100.x de
la **PC**; el script la incluye en su lista.

> Tailscale necesita internet en ambos extremos, aunque sea con datos móviles. En campo sin
> internet usa B, C o D.

#### B. Hotspot de la Pi: campo sin internet

La Pi crea su propia red Wi-Fi y te conectas a ella. No hace falta router ni internet.

```bash
# Raspberry Pi, terminal (una sola vez)
sudo nmcli device wifi hotspot ifname wlan0 ssid FlightMode password "TU_CONTRASEÑA"
sudo nmcli connection modify Hotspot connection.autoconnect yes   # que arranque solo
```

1. En la laptop o el teléfono, conéctate a la red **FlightMode** con la clave
   que elegiste en el comando anterior.
2. En esa red la Pi siempre tiene la IP **`10.42.0.1`** → abre
   `http://10.42.0.1:8800/?token=<token>`.
3. Para volver a conectar la Pi al Wi-Fi de casa: `sudo nmcli connection down Hotspot`
   (y `up` para reactivarlo).

> Mientras la Pi da hotspot, su Wi-Fi no puede conectarse a otra red, así que no tendrá
> internet por Wi-Fi. Para entrar por SSH usa esa misma red: `ssh usuario@10.42.0.1`.

#### C. Hotspot del teléfono

1. Activa el punto de acceso del teléfono.
2. Conecta la Pi a esa red (una vez):
   `sudo nmcli device wifi connect "<nombre-hotspot>" password "<clave>"`.
3. Conecta también la laptop, o usa el mismo teléfono como navegador.
4. En la Pi: `hostname -I` → abre `http://<esa-IP>:8800/?token=<token>`.

Algunos teléfonos aíslan a los clientes del hotspot entre sí; si no conecta, usa B o D.

#### D. Cable Ethernet directo laptop ↔ Pi

Es la conexión más estable para el banco. No necesita Wi-Fi ni router.

```bash
# Raspberry Pi, terminal (una sola vez)
sudo nmcli connection add type ethernet ifname eth0 con-name directo ipv4.method shared
sudo nmcli connection up directo
```

1. Conecta un cable Ethernet entre la laptop y la Pi.
2. La Pi toma la IP **`10.42.0.1`** y asigna una IP a la laptop automáticamente.
3. Abre `http://10.42.0.1:8800/?token=<token>`.

#### E. Túnel SSH: sin abrir el puerto a la red

Si ya entras por SSH a la Pi (por cualquiera de las redes anteriores), puedes arrancar la app
**sin** `--host 0.0.0.0` y llegar a ella por un túnel. Es la opción más segura: sólo quien
tiene tu clave SSH llega al puerto.

```bash
# Raspberry Pi
./run.sh                         # escucha sólo en localhost

# Laptop (PowerShell de Windows o terminal); deja esta ventana abierta
ssh -L 8800:localhost:8800 usuario@<IP-de-la-Pi>
```

Abre `http://localhost:8800/?token=<token>` en la laptop.

### 4.4 Token de acceso

- La app pide un token porque quien entra a la página tiene terminales en la Pi.
- Se crea la primera vez y se guarda en `~/.flightmode_studio_token`, en la máquina donde
  corre la app. Para verlo: `cat ~/.flightmode_studio_token`.
- Con `?token=...` en la URL el navegador lo recuerda; después basta `http://host:8800`.
- Para fijar uno propio: `FLIGHTMODE_TOKEN=mitoken ./run.sh --host 0.0.0.0`.
- No compartas la URL con token en redes que no controles.

### 4.5 Dar acceso a otra persona (prueba remota)

Quien entra con el token tiene **terminales en tu máquina**. Puede ejecutar comandos como tu
usuario y, en WSL2, llegar a tus archivos de Windows (`/mnt/c`, `/mnt/d`). Comparte el acceso
sólo con alguien de confianza, por tiempo limitado, con un token temporal y **sólo en SITL**,
nunca con la Pixhawk o la aeronave conectadas.

**Recomendado: compartir tu máquina por Tailscale.** La otra persona ve sólo ese equipo, no tu
red, y la app no queda expuesta a internet.

1. **Tu invitado**: crea una cuenta en tailscale.com e instala Tailscale.
2. **Tú**: entra a la consola de Tailscale (login.tailscale.com) → **Machines** → tu PC →
   menú `…` → **Share** → invítalo por correo o envíale el enlace.
3. **Tú**: arranca la app con un token temporal (tu token habitual no cambia):
   ```bash
   # PC, terminal Ubuntu (WSL2)
   cd /mnt/d/ESCUELA/UNAQ/CUATRIMESTRE_7/App_FlightMode/studio
   FLIGHTMODE_TOKEN=prueba-$(openssl rand -hex 6) ./run.sh --host 0.0.0.0
   ```
4. **Tú** (sólo si la app corre en WSL2): `python lan_proxy.py` en PowerShell de Windows.
5. Envíale `http://<tu-IP-100.x>:8800/?token=<token temporal>`.
6. **Al terminar**: **■ Detener todo**, `Ctrl-C` en `run.sh` y en `lan_proxy.py` (el token
   temporal deja de servir) y **revoca el Share** en la consola de Tailscale.

Si los dos están conectados ven **las mismas terminales en vivo** y ambos pueden escribir;
sirve para probar juntos en una llamada.

**Alternativa sin cuenta para el invitado:** un túnel público de Cloudflare
(`cloudflared tunnel --url http://localhost:8800`) da una URL `https://....trycloudflare.com`.
La app queda en internet protegida sólo por el token, así que **no se recomienda**.

**Para probar el instructivo**, es mejor que tu invitado instale la app en su propia PC
siguiendo este README: no toca tu máquina y comprueba que las instrucciones se entienden.
Para ver la interfaz, el Diseñador y el Diagnóstico basta con `tmux` y `./run.sh`. Para el
perfil SITL necesita además PX4, ROS 2 Jazzy y el workspace (ver `manual/main.tex`).

### 4.6 Detener la app

- `Ctrl-C` en la consola de `run.sh` detiene **sólo el servidor web**. El agente y el nodo
  **siguen corriendo** en tmux. Es intencional: así sobreviven a una caída de la app.
- Para detener también las terminales, pulsa **■ Detener todo** antes de cerrar, o ejecuta
  `tmux -L flightmode kill-server`.
- Si usas `lan_proxy.py`, ciérralo con `Ctrl-C` en su ventana.

---

## 5. La interfaz, pestaña por pestaña

### 5.1 Barra superior

| Elemento | Función |
|---|---|
| **Perfil** | Conjunto de terminales y configuración (`Hardware` / `SITL`). |
| **Indicador de estado** | Último valor de `<nodo>/state`. Colores: gris inactivo · amarillo `SETTLING` · naranja intermitente `STEP`/`DOUBLET` · azul `TURN`/`CRUISE`/`HANDOFF` · verde `RECOVERY`/`COMPLETE`/`HOLD` · rojo `ABORT`. "nodo listo · modo inactivo" = el nodo corre pero el modo no está seleccionado (este nodo sólo publica estado con el modo activo). |
| **▶ Iniciar perfil** | Arranca todas las terminales en orden de dependencias. |
| **■ Detener todo** | Ctrl-C ordenado en orden inverso (nodo antes que agente) y cierra las sesiones. |
| **ABORTAR ensayo** | `<nodo>/abort` (std_srvs/Trigger). Muestra si fue por el puente o la CLI y cuántos ms tardó. **No sustituye al switch RC.** |
| **MODO BANCO** (amarillo) | Visible mientras el modo banco está activo (pestaña Diagnóstico): los límites de vuelo de los parámetros sólo avisan. **Debe estar apagado antes de volar.** |
| **⏱ Pi atrasada/adelantada … — sincronizar** | Aparece si el reloj de la Pi difiere > 60 s del de tu teléfono/laptop. Al pulsarlo pone la hora de la Pi con la del navegador. Requiere instalar una vez `sudo bash ~/App_FlightMode/studio/tools/permitir_hora.sh` (regla de sudoers sólo para `date -s`). |
| **Aviso rojo** (bajo la barra) | Aparece cuando la salida del nodo contiene `STEPTEST ABORTADO: <motivo>` o `PX4 reporta FAILSAFE` (regex `alerts` del perfil), cuando el enlace PX4 se degrada, cuando la Pi tiene **bajo voltaje o limitación** (o lo tuvo desde el arranque), o cuando una terminal no pudo arrancar porque **otro proceso tiene el UART**. Muestra el motivo exacto (p. ej. *Timeout del giro 1*, *AirspeedValidated perdido*). **Entendido** lo oculta hasta que aparezca un aviso distinto. |

### 5.2 Terminales

- **Tarjetas de telemetría** (arriba): valor actual y gráfica de los últimos 60 s de cada
  tópico numérico de `monitors`. En gris = sin datos recientes (> 2 s).
- **Tarjeta "Alimentación Raspberry Pi"** (si el perfil tiene `power: true`): lee
  `vcgencmd get_throttled`, la entrada de 5 V (`pmic_read_adc EXT5V_V`, Pi 5) y la temperatura
  cada 2 s, con o sin navegador abierto:
  - *OK*: sin problemas;
  - *AVISO*: hubo bajo voltaje/limitación desde el arranque, o la entrada de 5 V está por debajo de 4.85 V;
  - *BAJO VOLTAJE* / *LIMITADA*: está ocurriendo ahora (aviso rojo; la Pi puede reiniciarse).

  Cada cambio queda en `records_dir/logs/<fecha>_energia.log` (y un resumen cada 10 s mientras
  dure). Al arrancar, el servidor revisa el arranque anterior (`journalctl -b -1`): si hubo
  avisos de bajo voltaje lo indica, porque un reinicio por alimentación borra el estado.
- **Tarjeta "Enlace PX4 → computadora"** (si el perfil define `link`): frecuencia de llegada de
  tópicos clave de PX4 con semáforo:
  - *OK*: todo en su frecuencia;
  - *DEGRADADO*: alguno bajo su mínimo o con un hueco largo;
  - *CAÍDO*: dejaron de llegar todos;
  - *sin datos*: PX4 aún no conectado.

  Si se degrada aparece el **aviso rojo**. Cada degradación queda en
  `records_dir/logs/<fecha>_enlace.log` aunque nadie tenga la app abierta: el monitor corre en
  el servidor mientras haya terminales activas. El tópico clave es `arming_check_request`: PX4 lo
  usa para comprobar que el modo responde (~3.2 Hz); si las respuestas no le llegan, retira el
  modo con *failsafe*.
  - **Qué no detecta:** que el **nodo** deje de responder con el enlace sano (proceso trabado o
    sin CPU). En ese caso la tarjeta sigue en verde y PX4 igual retira el modo
    (`No response from 0`).
- **Una tarjeta por terminal**, con el comando exacto que ejecuta y su estado:

  | Estado | Significado |
  |---|---|
  | `detenida` | La sesión no existe. |
  | `esperando dependencias` | Espera a que sus `depends_on` estén listas. |
  | `iniciando…` | Corriendo, aún sin su señal de listo. |
  | `lista` | Apareció la señal `ready` en la salida. |
  | `en ejecución` | Corriendo (no tiene señal `ready` definida). |
  | `sin señal de listo` | Pasó `ready_timeout_s` sin la señal. Revisa la terminal; si está bien, pulsa **✓ listo**. |
  | `shell inactivo` | El comando terminó y queda el shell (normal en la terminal de shell; en otras indica que el proceso salió). |

- **Botones:** ▶ iniciar · ⟳ reiniciar (Ctrl-C y relanzar) · ^C · ■ detener y cerrar ·
  ✓ listo (forzar, desbloquea dependientes) · ⤢ ampliar.
- **Puedes escribir** en cualquier terminal (p. ej. comandos `pxh>` en PX4 o
  `ros2 topic list` en la shell).

### 5.3 Diseñador

**Columna izquierda — parámetros del YAML** (`params_file` del perfil):

- Agrupados según el esquema. El esquema de `step_test_mode` describe los **52 parámetros**
  del código consolidado: disparo, doublet, trim (incluido el filtrado: `trim_filter_tau_s`,
  `trim_rate_spike_factor`), óvalo, escalón, límites, *watchdogs*, handoff y RC. Cada campo muestra tipo, valor por defecto **en el código C++** (detectado de
  `declare_parameter` y del `struct Params`), rango y descripción.
- Borde punteado = el parámetro no está en el YAML (se usará el default del código).
  `●` azul = modificado sin guardar. Rojo = fuera de rango.
- **Guardar YAML**: escribe sólo los campos modificados, **conservando comentarios y orden**,
  fuerza los `double` con punto decimal (`5.0`, evita `InvalidParameterTypeException`),
  verifica releyendo el archivo y deja copia en `records_dir/backups/`.
- **Aplicar en vivo**: `ros2 param set` de lo modificado/recién guardado al nodo en
  ejecución. Se bloquea si el ensayo está activo (parámetros congelados). El nodo
  `StepTest` relee parámetros en `onActivate()`, así que se aplican en la siguiente
  activación del modo. *Cambiar el YAML no requiere recompilar*: basta reiniciar el nodo
  o usar este botón.
- **Recargar**: relee archivo y código.

**Columna derecha — vista previa de la maniobra:**

| Elemento | Qué muestra |
|---|---|
| Entradas | `K` [°/unidad] para convertir la amplitud normalizada a grados; `ω_sp` esperado [rad/s]; `V_trim` (por defecto `airspeed_baseline_mps`). |
| Entrada en el tiempo | Línea de tiempo **estimada** con la secuencia del nodo: SETTLING → *trim* (`trim_hold_duration_s`, el mínimo; puede durar hasta `trim_wait_timeout_s`) → STEP_1 (+A, −A, recuperación: `2·T½ + rec`) → TURN_1 (πR/V) → CRUISE_2 → *trim* → STEP_2 → TURN_2 → HANDOFF (hasta `hold_transition_timeout_s`). Pasa el cursor para ver valores. |
| Espectro \|U(ω)\| | Contenido en frecuencia de la excitación con marcas en ω_ph (Lanchester, √2·g/V) y ω_sp. Doublet: \|U\| = 4A·sin²(ωT½/2)/ω, pico en ω ≈ 2.33/T½. |
| Métricas | Duración, pico espectral, T½ óptimo para ω_sp, excitación relativa en ω_sp y ω_ph, periodo fugoide, recuperación/T_ph, alabeo φ = atan(V²/gR), factor de carga, **recta efectiva con la misma fórmula del nodo** (`max(V₁·(settle+exc), V₁·(cruise+exc)) + margen`, V₁ = V₀+\|ΔV\|) y recorrido durante la espera de trim. |
| Recomendaciones | Avisos automáticos: excitación pobre del periodo corto, recuperación < 2·T_ph, alabeo excesivo, recta < 20 m (el nodo la rechaza), **margen de la recta menor que el recorrido durante el trim** (el dimensionado automático del nodo no incluye esa espera), `turn_timeout_s` con poco margen sobre πR/V, **parámetros del YAML que el código no declara (el nodo los ignorará)**, `surface_doublet` pedido a un código que no lo implementa, etc. |
| Calibración δe = f(Δu) | Tabla de mediciones de banco (Δu del servo → grados medidos). Ajusta K⁺ y K⁻ por mínimos cuadrados por el origen (K = Σuδ/Σu²), reporta asimetría y signos opuestos. **Usar K medio** lo pasa a la vista previa. Se guarda en el navegador. |

### 5.4 Diagnóstico

Cada comprobación muestra ✓ / ! / ✗, el detalle y, si falla, el comando para corregirla
(botón **Copiar**).

| Check | Qué verifica |
|---|---|
| Entorno ROS 2 Jazzy | `/opt/ros/jazzy/setup.bash` existe. |
| Workspace compilado | `install/setup.bash`, el paquete, `px4_msgs` y `px4_ros2_cpp` instalados. |
| Build al día | Ningún `.cpp/.hpp/CMakeLists/package.xml` es más nuevo que el ejecutable. |
| Micro XRCE-DDS Agent | `MicroXRCEAgent` en el PATH. |
| tmux | Instalado. |
| Puerto serie + permisos | (hardware) el dispositivo existe, el usuario puede leer/escribir (`dialout`) y **ningún otro proceso lo tiene abierto** (p. ej. un `MicroXRCEAgent` lanzado a mano por SSH: dos agentes en el mismo UART no reciben nada y no dan un error claro). El agente de la propia app no cuenta. Además, T1 no arranca si el UART está ocupado: la tarjeta muestra el PID a cerrar. |
| Consola serie deshabilitada | (hardware) `cmdline.txt` sin `console=serial0/ttyAMA0`. |
| PX4-Autopilot (SITL) | (SITL) el árbol de PX4 existe. |
| **Tópicos publicados por el firmware** | (SITL) compara los `/fmu/out` que usa el nodo con `publications:` de `dds_topics.yaml` del PX4 en `px4_dir`. PX4 v1.17 de fábrica **no publica** `vehicle_angular_velocity` (viene comentado), `actuator_servos`, `actuator_motors` ni `vehicle_acceleration`: el nodo StepTest no arranca y el doublet no captura el *baseline*. Avisa también si el YAML cambió y falta recompilar. |
| Archivo de parámetros | Estructura `/**: ros__parameters:`, tipos y rangos; avisa si `enable_surface_doublet = true`. **Límites de vuelo** (`flight_min`/`flight_max` del esquema, p. ej. amplitud del doublet ≤ 0.15, `airspeed_min_mps` ≥ 10, envolvente activa): fuera de ellos es ✗, salvo con el **modo banco** (botón en esta pestaña), donde sólo avisa. Se evalúa con el valor efectivo (YAML o default del código). |
| Índice de servo del elevador | (hardware) compara `elevator/aileron/rudder_servo_index` con `CA_SV_CS<i>_TYPE` del **ULog más reciente** (bandeja y ensayos): si el índice no es esa superficie en PX4 es ✗ y propone el correcto. Además, contra el valor **verificado físicamente** (`servo_index_verified`) y contra el YAML de SITL. En el Bixler: `[0]` alerón, `[1]` elevador, `[2]` timón (el 2 del SITL `rc_cessna` movería el timón). |
| **Suscripciones sin publicador (en vivo)** | Con el nodo corriendo, lista sus suscripciones con 0 publicadores y propone la variante que sí se publica (p. ej. `/fmu/out/airspeed_validated` → `_v1` en PX4 v1.17). Es ✗ si es un tópico `/fmu/out/*`. |

**Revisión estática de mensajes (sin Pixhawk).** `tools/revisar_mensajes.sh` compara cada
tópico `/fmu/*` del código con `MESSAGE_VERSION` de `px4_msgs`. Reconoce si el código ya
resuelve la versión (`px4Topic<T>(...)`, `getMessageNameVersion<T>()` o los helpers
`px4_ros2::Odometry*`), así que no da falsos positivos con el código consolidado.

```bash
# Raspberry Pi o WSL2
~/App_FlightMode/studio/tools/revisar_mensajes.sh step_test_mode ~/ros2_ws
#   ✓ /fmu/out/airspeed_validated   v1, el código agrega _v1
#   Resultado: sin tópicos desactualizados.      (código de salida = nº de errores)
```

### 5.5 Checklist y ensayo

- **Checklist** del perfil (configurable en `profiles.yaml`). Las marcas se guardan en el
  navegador; **Reiniciar** las borra.
- **Registrar ensayo** crea `records_dir/ensayo_NNN/` con:
  - `metadata.txt`: fecha, **fecha del navegador y desfase del reloj de la Pi** (en campo la
    Pi no tiene hora fiable), host, perfil, estado del nodo, notas, checklist marcado y todos
    los parámetros.
  - copia del YAML usado;
  - carpetas vacías `csv/`, `figures/`, `analysis/` para el post-proceso del ULog
    (las llena la pestaña **Datos**).

### 5.6 Datos: ULog → ensayo → ZIP

Convierte el ULog de PX4 en un paquete listo para la identificación.

| Elemento | Función |
|---|---|
| **ULog disponibles** | Archivos `.ulg` de `ulog_dir` (variable del perfil). SITL: `~/PX4-Autopilot/build/px4_sitl_default/rootfs/log` (PX4 los escribe al armar). Hardware: `records_dir/ulog_inbox/`. |
| **Subir .ulg** | Alternativa: descarga el log en QGC (*Analyze Tools → Log Download*) y súbelo desde el navegador; queda en `ulog_dir/subidos/`. Se comprueba la cabecera ULog. |
| **Revisar vuelo** | Triage en segundos de cualquier ULog: vuelos (despegue/aterrizaje), modos y failsafes, pérdida de RC, CAS mínima y tiempo por debajo de `FW_AIRSPD_STALL`, alabeo/cabeceo máximos, descenso máximo, detector de fallas, batería y mensajes de PX4, con una figura (sticks, servos/motor, actitud, CAS/velocidad suelo, altura). El veredicto queda junto al ULog en la lista (`ulog_dir/triage/`). Detecta las pérdidas de los vuelos 226 y 229 del 23 oct. |
| **Descargar de la Pixhawk** | Con cable USB Pixhawk → Pi (`mavlink_dev: auto` → `/dev/serial/by-id/*PX4*` o `/dev/ttyACM*`): lista los logs de la tarjeta y descarga los elegidos por MAVLink (~250 kB/s) a `ulog_dir/pixhawk/`; cada uno se revisa solo. El TELEM2 del agente DDS no transporta MAVLink. En la PC (QGC cerrado): `python -m server.px4logs list COM3` / `get COM3 <carpeta> --ids 228,229`. |
| **Procesar en** | *ensayo nuevo* crea `ensayo_NNN/` (con las notas y el checklist de la pestaña Checklist); o elige el ensayo que registraste antes del vuelo para usar **su** copia del YAML (los parámetros con los que se voló). |
| **Procesar** | Genera el ensayo y su ZIP; un solo proceso a la vez. Medido en SITL: 8–12 s y ZIP de 21–29 MB si PX4 se inició poco antes del vuelo; 30 s y ~80 MB si quedó varios minutos encendido en tierra (SITL registra desde el arranque; en la Pixhawk sólo de armado a desarmado). |
| **Ensayos procesados** | Por ensayo: avisos de calidad, `SDLOG_PROFILE`, nº de doublets, tabla por doublet (A± medida, q pico, Δθ, ΔV, ω_n y ζ preliminares de periodo corto y fugoide), miniaturas (clic = tamaño completo) y **Descargar ZIP**. El ZIP se regenera si cambió algún archivo. |

Contenido del ensayo (y del ZIP):

```text
ensayo_NNN/
  metadata.txt              notas, checklist, parámetros
  <params>.yaml             copia del YAML
  ulog/<archivo>.ulg        ULog original
  csv/<tópico>.csv          17 tópicos, sólo del vuelo ± 5 s (servos, motores, rates, actitud, airspeed, posición,
                            aceleración, estado, viento, setpoints…); t_s = s desde el inicio del log
  analysis/doublet_<k>.csv  señales a 50 Hz alineadas al doublet k (t_rel_s = 0 al inicio):
                            delta_e_norm, p/q/r, phi/theta/psi, V_cas, h, gamma, alpha_est, ax, az
  analysis/summary.json     ventanas StepTest, doublets, métricas, avisos, frecuencias de registro
  figures/overview.png      vuelo completo con ventanas StepTest y doublets
  figures/doublet_<k>.png   respuesta de cada doublet
  LEEME.txt                 columnas, unidades y supuestos
```

Detección: dentro de las ventanas con `nav_state` de modo externo (23–30), un doublet es un
salto de δe sobre la mediana de 1 s previa mayor que A/2, seguido de la fase negativa
(A, T½ y la recuperación salen del YAML). `alpha_est = θ − γ` es una **estimación**
(viento nulo, alas niveladas, β pequeño), no una medición.

**Frecuencia de registro.** Con el perfil de log por defecto PX4 guarda `actuator_servos`
a 10 Hz: un doublet de T½ = 0.3 s queda con 3 muestras por pulso. La app avisa si es < 50 Hz.
Solución: `SDLOG_PROFILE = 155` (= 131 actual + 8 *system identification* + 16 *high rate*),
que registra servos y rates a 250 Hz. El perfil SITL lo fija solo (`on_ready`; vale desde
el **siguiente** arranque de PX4). En la Pixhawk: QGC → Parameters → `SDLOG_PROFILE` = 155
y reiniciar.

### 5.7 Perfiles

Editor de `config/profiles.yaml` con validación (ids, dependencias, regex). Al guardar
deja copia en `config/.flightmode_bak/`. Las terminales en ejecución no se reinician.

---

## 6. Flujos de trabajo

### 6.1 Prueba en SITL (PC con WSL2)

1. `./run.sh --host 0.0.0.0` en WSL y abre la URL. Perfil **SITL**.
2. **Diagnóstico** en verde (el check de tópicos pedirá el nodo en ejecución).
3. **Diseñador** → ajusta parámetros → **Guardar YAML** (si no existe, se crea).
4. **▶ Iniciar perfil**: PX4 + Gazebo → agente → puente `/clock` → nodo → estado.
   Al llegar a `pxh>` la app teclea sola el `mavlink start` hacia QGroundControl en Windows.
5. **QGroundControl**: despegar, estabilizar, seleccionar **StepTest**.
6. Observar estado y telemetría; probar **ABORTAR**.
7. **Diagnóstico** de nuevo: el check de tópicos ya se ejecuta en vivo.
8. Aterrizar y desarmar (PX4 cierra el ULog). **Datos** → *Procesar* en el ULog más
   reciente → revisar avisos y figuras → **Descargar ZIP**.
9. **■ Detener todo**.

### 6.2 Ensayo de banco (Raspberry Pi 5 + Pixhawk 6X, hélice desmontada)

1. `./run.sh --host 0.0.0.0` en la Pi; abre la URL en la laptop. Perfil **Hardware**.
2. **Diagnóstico** en verde. Si "Índice de servo" avisa, verifica la salida física en QGC
   → Actuators y registra `servo_index_verified` en el perfil.
3. **Diseñador**: `enable_surface_doublet = false`, amplitud pequeña. Guardar.
4. **▶ Iniciar perfil**: agente (`session established`) → nodo (`registrado`).
5. **Diagnóstico** → "Suscripciones sin publicador" debe estar en ✓.
6. Seguir la **Checklist**: RC, modo en QGC, ciclo sin mover el servo, calibración
   (pestaña Diseñador), doublet con `enable_surface_doublet = true` sólo con hélice fuera,
   salida por switch RC, ABORTAR, estado final en `VehicleStatus`.
7. **Registrar ensayo** (antes del vuelo, para conservar el YAML usado).
8. Descargar el ULog en QGC, **Datos** → *Subir .ulg* → *Procesar en* `ensayo_NNN` →
   **Descargar ZIP**.

---

## 7. Configuración: `profiles.yaml`

```yaml
defaults: &defaults            # variables comunes (ancla YAML)
  ros_env: "source /opt/ros/jazzy/setup.bash && source ~/ros2_ws/install/setup.bash"
  workspace: ~/ros2_ws
  package: step_test_mode
  executable: step_test_node
  node: /step_test_node
  params_file: ~/ros2_ws/src/step_test_mode/config/Step_Test.YAML
  schema: step_test_mode.yaml
  records_dir: ~/flightmode_ensayos

profiles:
  hardware:
    title: "Hardware · Raspberry Pi 5 + Pixhawk 6X"
    vars: {<<: *defaults, serial_dev: /dev/ttyAMA0, baud: 921600}
    checks: [ros, workspace, build_fresh, agent, tmux, serial, cmdline, params, servo_index, topics]
    terminals:
      - id: agent
        title: "T1 · Micro XRCE-DDS Agent"
        cmd: "MicroXRCEAgent serial --dev {serial_dev} -b {baud}"
        ready: "session established"
        ready_timeout_s: 45
      - id: node
        cmd: "{ros_env} && ros2 run {package} {executable} --ros-args --params-file {params_file}"
        depends_on: [agent]
        ready: "registrado"
    monitors:
      - {id: state, topic: "{node}/state", label: "Estado"}
      - {id: airspeed, topic: "{node}/airspeed_feedback", label: "Velocidad aire", unit: "m/s"}
    checklist:
      - "Hélice DESMONTADA"
```

### Variables (`vars`)

| Variable | Uso |
|---|---|
| `ros_env` | Comando para cargar ROS 2 y el workspace (lo usan nodo, puente y servicios). |
| `workspace`, `package`, `executable` | Para lanzar el nodo, escanear el código (`src/<package>`) y verificar el build. |
| `node` | Nombre completo del nodo (`/step_test_node`): estado, servicios, `param set`, grafo. |
| `params_file` | YAML que edita el Diseñador y que se pasa con `--params-file`. |
| `schema` | Archivo en `config/schemas/`. |
| `records_dir` | Dónde se guardan ensayos, logs y copias de seguridad. |
| `serial_dev`, `baud` | (hardware) puerto del agente. |
| `servo_index_verified` | (hardware) índice del elevador **comprobado físicamente**. |
| `sitl_params_file` | (hardware) YAML de SITL para comparar índices. |
| `px4_dir`, `px4_target`, `udp_port` | (SITL) árbol de PX4, modelo Gazebo, puerto del agente. |
| `gz_world` | (SITL) mundo de Gazebo (`PX4_GZ_WORLD`): `default`, `windy`, o `pirrupista` (copiar antes `config/worlds/pirrupista.sdf` a `{px4_dir}/Tools/simulation/gz/worlds/`). **Con viento, el sensor de airspeed simulado no ve el viento y el `rc_cessna` vuela mal**: usar `default` para validar funciones. |
| `ulog_dir` | Carpeta de ULog para la pestaña **Datos**. SITL: `{px4_dir}/build/px4_sitl_default/rootfs/log`; hardware: `{records_dir}/ulog_inbox`. |
| `wsl_host_ip` | Automática: IP de Windows vista desde WSL2 (para enviar MAVLink a QGC). |

En los comandos, `{variable}` se sustituye (también dentro de otras variables, como en `ulog_dir`); cualquier otra llave (como el `{}` de
`ros2 service call`) se deja intacta.

### Claves de cada terminal

| Clave | Obligatoria | Descripción |
|---|---|---|
| `id` | sí | Letras, números y `_`. La sesión tmux es `fm_<perfil>_<id>`. |
| `cmd` | sí | Comando bash. Se teclea en un shell interactivo (queda el shell al terminar). |
| `title` | no | Título en la tarjeta. |
| `depends_on` | no | Lista de ids que deben estar `lista`/`en ejecución` antes de arrancar. Si una dependencia se detiene, sus dependientes no se lanzan. |
| `ready` | no | Regex que marca la terminal como lista (se ignora el eco del propio comando). |
| `ready_timeout_s` | no | Segundos antes de mostrar "sin señal de listo" (default 60). |
| `on_ready` | no | Líneas que se teclean una vez cuando aparece `ready` (p. ej. `mavlink start …` en `pxh>`). |
| `alerts` | no | Lista de regex. La última línea de la salida que coincida se muestra como **aviso rojo** en la app (p. ej. `"STEPTEST ABORTADO: .*"`). |
| `cleanup` | no | Comandos bash que se ejecutan **antes de iniciar** la terminal y **después de detenerla**. En SITL eliminan el servidor de Gazebo y PX4 huérfanos: Gazebo sobrevive al Ctrl-C de PX4 e ignora SIGTERM, y si queda vivo el siguiente arranque se cuelga. |
| `manual` | no | `true` = no se lanza con **Iniciar perfil**, sólo con su ▶. |

### Checks disponibles

`ros`, `workspace`, `build_fresh`, `agent`, `tmux`, `serial`, `cmdline`, `px4`, `params`,
`servo_index`, `topics`.

---

## 8. Configuración: esquema de parámetros

`config/schemas/<nombre>.yaml`:

```yaml
groups:
  - {id: doublet, title: "Doublet en superficie"}
params:
  surface_doublet_amplitude:
    group: doublet
    type: double          # double | int | bool | string (igual que declare_parameter<T>)
    unit: "norm."
    default: 0.02
    min: 0.0              # límite duro: no se puede guardar fuera de rango
    max: 0.5
    warn_max: 0.1         # límite blando: advertencia
    desc: "Amplitud A normalizada sobre el trim."
  surface_doublet_surface:
    type: string
    options: [elevator, aileron, rudder]   # lista desplegable
```

Los parámetros que existen en el código o en el YAML pero no en el esquema aparecen igual,
en el grupo "Otros". Si el tipo del esquema no coincide con el de `declare_parameter<T>`,
el campo lo indica.

---

## 9. Agregar un modo de vuelo nuevo a la app

1. Crea el paquete del modo y compílalo. El punto de partida es la plantilla
   [`../ros2/mi_modo_fw/`](../ros2/mi_modo_fw/), ya compilada y registrada
   en PX4 v1.17. La explicación está en `docs/GUIA_PX4_ROS2_MODOS.md` y en `manual/main.tex`.
2. Copia `config/schemas/step_test_mode.yaml` a `config/schemas/mi_modo.yaml` y describe
   sus parámetros (opcional: sin esquema la app los detecta del código).
3. En **Perfiles**, duplica un perfil y cambia `package`, `executable`, `node`,
   `params_file`, `schema`, los `monitors` y la `checklist`.
4. Guarda, selecciona el perfil y usa **Diagnóstico** → **Diseñador** → **Iniciar perfil**.

---

## 10. Archivos que genera la app

| Ruta | Contenido |
|---|---|
| `~/.flightmode_studio_token` | Token de acceso. |
| `records_dir/logs/<fecha>_<sesión>.log` | Salida cruda de cada terminal (con códigos de color). |
| `records_dir/backups/` | Copias del YAML de parámetros antes de cada guardado. |
| `records_dir/ensayo_NNN/` | Registro de cada ensayo; con **Datos** también `ulog/`, `csv/`, `analysis/`, `figures/`, `LEEME.txt`. |
| `records_dir/ensayo_NNN.zip` | ZIP del ensayo (se regenera si cambia la carpeta). |
| `records_dir/ulog_inbox/subidos/` | (hardware) ULog subidos desde el navegador. |
| `config/.flightmode_bak/` | Copias de `profiles.yaml`. |
| `studio/.venv/` o `studio/.pydeps/` | Dependencias de Python de la app (propias de cada máquina; no se copian). |
| `studio/.deps_arch`, `studio/.deps_stamp` | Arquitectura y huella de `requirements.txt` con que se instalaron las dependencias; si cambian, `run.sh` reinstala. |
| `studio/config/profiles.nuevo.yaml` | (Pi) perfiles enviados desde la PC cuando se conservó el de la Pi. |

---

## 11. Solución de problemas

| Síntoma | Causa probable | Solución |
|---|---|---|
| La página pide token | Token no guardado o cambiado | Usa la URL que imprime `run.sh` o `cat ~/.flightmode_studio_token`. |
| Tablet/teléfono no cargan (WSL2) | NAT de WSL2 o firewall | Ejecuta `tools/lan_proxy.py` y permite Python en redes **públicas y privadas**. |
| La página no abre desde otro dispositivo (Pi) | La app arrancó sin `--host 0.0.0.0`, IP equivocada o redes distintas | `./run.sh --host 0.0.0.0`; revisa la IP con `hostname -I`; si las redes son distintas usa Tailscale, hotspot o cable (sección 4.2). |
| Con Tailscale no conecta | Un dispositivo no tiene sesión iniciada o no tiene internet | La app de Tailscale debe decir *Connected* en ambos lados, con la misma cuenta; prueba `ping <IP-100.x>`. |
| No aparece la red **FlightMode** (hotspot de la Pi) | Hotspot apagado o el Wi-Fi conectado a otra red | `sudo nmcli connection up Hotspot`. |
| Con el hotspot del teléfono la laptop no ve a la Pi | El teléfono aísla a los clientes entre sí | Usa el hotspot de la Pi o un cable Ethernet. |
| El túnel SSH no abre la página | La ventana de `ssh -L` se cerró o el puerto 8800 local está ocupado | Deja el túnel abierto; o usa `ssh -L 8801:localhost:8800 ...` y abre `localhost:8801`. |
| QGC "Disconnected" en SITL | PX4 envía MAVLink al localhost de WSL | El perfil SITL lo resuelve con `on_ready`. Manual en `pxh>`: `mavlink start -x -u 14558 -r 4000000 -f -t <IP Windows> -o 14550`. |
| T3 `/clock` falla: `Package 'ros_gz_bridge' not found` | Falta el paquete | `sudo apt install -y ros-jazzy-ros-gz` |
| T1 (PX4 SITL) se queda en `Spawning Gazebo model` y nunca llega a `pxh>` | Quedó vivo un servidor de Gazebo (`gz sim`) de una ejecución anterior | La app ya lo limpia (`cleanup` del perfil SITL) al iniciar y al detener. A mano: `pkill -KILL -f "gz sim"; pkill -KILL -f px4_sitl_default/bin/px4` |
| Nodo: `Couldn't parse params file` | El YAML no existe o es inválido | Crea/corrige en **Diseñador** y revisa **Diagnóstico**. |
| Terminal en "sin señal de listo" | La regex no aparece (versión distinta, idioma del log) | Revisa la salida; si está bien pulsa **✓ listo** y ajusta `ready` en el perfil. |
| Telemetría del nodo en 0 aunque QGC muestra datos | El nodo se suscribe a un nombre sin versión | **Diagnóstico → Suscripciones sin publicador** indica el nombre correcto (`_v1`). |
| "sin datos" en el indicador | El modo no está activo (el nodo no publica estado) | Normal hasta seleccionar el modo en QGC/RC. |
| `python3-venv no disponible` | Paquete no instalado | No es error: la app usa `.pydeps/`. Opcional: `sudo apt install python3-venv`. |
| ABORTAR tarda ~10 s y falla | El nodo no corre o el servicio no existe | Revisa T2/T4; usa el switch RC. |
| El modo entra en QGC pero el nodo dice `No se puede iniciar StepTest: VehicleAngularVelocity no esta disponible o esta obsoleto` | El firmware no publica `/fmu/out/vehicle_angular_velocity` (comentado en `dds_topics.yaml` de PX4 v1.17) | Habilitarlo en `dds_topics.yaml` y recompilar: SITL `make px4_sitl`; Pixhawk `make px4_fmu-v6x_default` y flashear el `.px4` desde QGC. Ver `GUIA_PX4_ROS2_MODOS.md` §2.7. |
| Aborto intermitente (aviso rojo) con `Heading perdido, no confiable u obsoleto` u otro *watchdog* (`AirspeedValidated perdido…`), aunque la telemetría llega | Un mensaje con `timestamp` en otra base de tiempo (timesync uXRCE-DDS) | Corregido en `step_test_mode` (`acceptPx4Timestamp`: descarta saltos > 2 s). Asegúrate de compilar la versión de `ros2/step_test_mode/` del 2026-10-09 o posterior. Ver GUIA §2.6, regla 7. |
| `No se inicia el doublet: actuator_servos no tiene muestra valida y reciente` (o `actuator_motors`) | El firmware no publica esos tópicos como `/fmu/out` (sólo existen como entrada `/fmu/in`) | Igual que la fila anterior: agregarlos a `publications:` y recompilar. |
| Aborto intermitente `AirspeedValidated perdido, invalido u obsoleto` con la airspeed llegando bien | Escalón de ~1.3 s en el offset del timesync uXRCE-DDS: con el reloj PX4 como referencia, el tópico más lento quedaba "viejo" de golpe | Corregido (2026-10-09): edades y cronómetros con el reloj del nodo. Compilar la versión actual de `ros2/step_test_mode/`. GUIA §2.6, regla 7. |
| En **Datos**/figura, el doublet aparece "sucio": δe vuelve hacia el trim en medio de cada pulso | El asignador de control seguía activo (bug del nodo al cambiar de tipo de consigna) | Corregido (2026-10-09) en `setSetpointType`. Comprobar en el ULog que `vehicle_control_mode.flag_control_allocation_enabled` = 0 durante 2·T½. GUIA §2.6, regla 8. |
| Aviso en **Datos**: `Integrador de pitch = +0.40 (SATURADO) antes del doublet…`; picado fuerte justo al terminar el doublet | El integrador de rate de PX4 sostiene el trim y PX4 lo reinicia al salir de DirectActuators | Ajustar `TRIM_PITCH` al valor que sugiere el aviso (en SITL el perfil ya fija 0.30). GUIA §2.6, regla 9. |
| Aborto `Heading perdido, no confiable u obsoleto` y aviso en **Datos**: `EKF con reinicio(s) de rumbo…` | El EKF de PX4 marcó el rumbo como no confiable más de `heading_timeout_s` (p. ej. alineación del magnetómetro en vuelo; en SITL ocurrió al volar dos veces sin reiniciar PX4) | El aborto es correcto (esos datos no sirven). SITL: **■ Detener todo** y volver a iniciar entre vuelos. Hardware: calibrar el magnetómetro y revisar interferencias. |
| PX4: `No response from 0, flagging unresponsive` → *failsafe* → RTL, y StepTest se reactiva al instante | PX4 no recibió a tiempo la respuesta del modo. Causas: enlace TELEM2 degradado (la tarjeta **Enlace PX4** se pone en DEGRADADO) o nodo sin responder (tarjeta en verde). La reactivación viene del selector del RC, que sigue en StepTest. | Revisar `logs/<fecha>_enlace.log` y el *Motivo de salida* en T2. Cable corto y trenzado; bajar el tráfico DDS. En SITL se reproduce congelando el nodo (`kill -STOP`). |
| Aviso en **Datos**: `actuator_servos registrado a 10 Hz` | Perfil de log por defecto | `SDLOG_PROFILE = 155` y reiniciar PX4 (sección 5.6). |
| **Datos** → `Falta una dependencia de procesamiento` | numpy/matplotlib/pyulog sin instalar | Reiniciar con `./run.sh` (instala lo que falte de `requirements.txt`). |
| Tras actualizar la app, `run.sh` tarda varios minutos en arrancar | Cambió `requirements.txt` y está instalando dependencias (en WSL sobre `/mnt/d` es lento) | Esperar a la URL; sólo ocurre una vez por cambio. |

---

## 12. Seguridad y límites

- **La autoridad primaria es el RC.** La app no arma, no cambia de modo y no envía MAVLink.
  ABORTAR depende de la red y del nodo.
- La app ejecuta comandos en la máquina: protégela con el token y úsala en redes de
  confianza. Para dar acceso a terceros usa un token temporal y Tailscale (sección 4.5); no
  publiques la app en internet.
- La línea de tiempo del Diseñador es una **estimación** con los parámetros; la secuencia
  real la define la máquina de estados del nodo.
- ω_ph usa la aproximación de Lanchester; ω_sp es un dato de entrada.
- Una corrida no es válida para identificación sólo porque la app mostró `COMPLETE`:
  revisar el ULog.

---

## 13. Historial de cambios

**2026-10-08**
- Versión inicial: orquestación tmux, terminales web, telemetría, Diseñador con vista
  previa y calibración, Diagnóstico, checklist y registro de ensayos.
- Perfil SITL: `on_ready` teclea `mavlink start` hacia QGC en Windows (`{wsl_host_ip}`).
- `tools/lan_proxy.py`: acceso desde tablet/teléfono cuando la app corre en WSL2.
- Check **Suscripciones sin publicador** (detecta tópicos PX4 sin sufijo de versión `_v1`).
- ABORTAR por el puente rclpy (~40 ms) con respaldo por CLI.
- Diseñador: aviso de parámetros del YAML que el código no declara.
- Revisión general: un monitor por perfil; stderr del puente consumido (antes podía
  congelar la telemetría); `on_ready` protegido contra doble envío; tmux fuera del event
  loop; copias del YAML fuera de `config/` del paquete ROS (CMake las instalaría).
- README: sección **Inicio rápido** y guía de conexión para redes distintas (Tailscale,
  hotspot de la Pi, hotspot del teléfono, cable Ethernet directo y túnel SSH).
- Plantilla de modo nuevo en `plantillas/mi_modo_fw/` (compilada y registrada en SITL).
- README: sección 4.5 **Dar acceso a otra persona** (Tailscale Share + token temporal).
- `tools/enviar_a_pi.ps1`: empaqueta y envía la app a la Pi (scp o USB) conservando su
  `profiles.yaml`. `run.sh` reinstala las dependencias si cambia la arquitectura
  (x86_64 ↔ aarch64). README: sección 3.2, instalación en la Raspberry Pi 5.

**2026-10-09**
- `enviar_a_pi.ps1`: usa la llave SSH dedicada `~/.ssh/flightmode_pi` si existe y acepta la
  huella de la Pi la primera vez (envío sin contraseña).
- Primera instalación en la Raspberry Pi 5 (`bixler5@10.42.0.1`, cable Ethernet directo):
  dependencias aarch64 en `.venv`, diagnóstico Hardware en verde salvo índice de servo sin
  verificar.
- Integración del código consolidado `step_test_mode` (carpeta `Ruben/`, idéntico al de la Pi):
  - esquema con sus **50 parámetros** y valores por defecto reales (nuevos grupos: trim,
    *watchdogs*, handoff);
  - vista previa con la secuencia real (espera de trim, `2·T½+rec`, fórmula de la recta del
    nodo, HANDOFF) y avisos nuevos (margen de recta frente a trim, `turn_timeout_s`);
  - **aviso rojo** de aborto y *failsafe* (`alerts` en el perfil);
  - telemetría de `~/surface_doublet_delta` y `~/heading`.
- `tools/revisar_mensajes.sh`: revisión estática de versiones de mensajes que reconoce
  `px4Topic<T>` y `getMessageNameVersion<T>` (la revisión anterior daba falsos positivos con
  el código consolidado, que sí resuelve `_v1`).
- WSL sincronizado con el `step_test_mode` de la Pi (respaldo del anterior en
  `~/step_test_mode_backup_20261009`): SITL y hardware corren el mismo código.
- Ejemplos validados en `config/ejemplos/`: `doublet_periodo_corto.yaml` (T½ = 0.3 s,
  recuperación 5 s) y `doublet_fugoide.yaml` (T½ = 2.0 s, recuperación 15 s), ambos a
  14 m/s con R = 60 m.
- Nuevo check **Tópicos publicados por el firmware** (`dds_topics`, perfil SITL) y sección
  equivalente en `tools/revisar_mensajes.sh`. El check en vivo indica ahora cuándo un
  `/fmu/out` sin publicador se debe al firmware.
  Causa del fallo "no puede empezar por la velocidad angular": PX4 v1.17 no publica por
  DDS `vehicle_angular_velocity`, `actuator_servos`, `actuator_motors` ni
  `vehicle_acceleration`. Con el `dds_topics.yaml` corregido, la secuencia completa se
  validó en SITL (SETTLING → STEP_1 → TURN_1 → CRUISE_2 → STEP_2 → TURN_2 → HANDOFF_HOLD →
  HOLD), con el perfil SITL lanzado desde la app y las 13 suscripciones del nodo con
  publicador.
- Revisión general para pruebas SITL repetidas:
  - clave `cleanup` en los perfiles: el perfil SITL elimina el Gazebo y el PX4 huérfanos
    antes de iniciar y después de detener (antes, el segundo arranque se colgaba en
    *Spawning Gazebo model*);
  - finales de línea normalizados a LF: `revisar_mensajes.sh` había quedado en CRLF tras una
    edición desde Windows y bash lo rechazaba.
  - validado en SITL por la app: tres vuelos consecutivos con la secuencia completa,
    rearranques sin cuelgue (0 procesos huérfanos) y avisos de aborto visibles.
- `step_test_mode` (carpeta `Ruben/`, respaldo del original en `Ruben/_respaldo_20261009/`):
  `acceptPx4Timestamp` descarta muestras cuyo `timestamp` salta más de 2 s (otra base de
  tiempo del timesync uXRCE-DDS). Antes provocaba abortos intermitentes (*Heading perdido…*).
  Validado inyectando el mismo mensaje anómalo durante STEP_1: se descarta y el ensayo
  continúa.

**2026-10-09 (tarde) — datos y robustez (SITL)**
- Pestaña **Datos**: lista los ULog (`ulog_dir`), sube `.ulg` desde el navegador (hardware),
  procesa en un ensayo nuevo o en uno registrado (usa su copia del YAML) y descarga el **ZIP**
  con ULog, 17 tópicos en CSV, segmentos por doublet a 50 Hz, `summary.json`, figuras y
  `LEEME.txt`. Endpoints `/api/ulogs/…` y `/api/ensayos/…` (rutas confinadas, token también
  por query para descargas). Detección de doublets por fases (nivel y signo sostenidos), sin
  falsos positivos con registro a 250 Hz. Avisos automáticos de frecuencia de registro e
  integrador de pitch.
- `requirements.txt`: numpy (< 2, ABI de ROS 2 Jazzy), matplotlib, pyulog. `run.sh` instala
  lo nuevo cuando cambia `requirements.txt` (`.deps_stamp`). Las terminales y el puente ROS ya
  no heredan `.pydeps` en `PYTHONPATH`.
- Perfil SITL: `gz_world` (`windy` para viento), `SDLOG_PROFILE = 155` y `TRIM_PITCH = 0.30`
  en `on_ready`; variables pueden usar otras variables (`ulog_dir`).
- `step_test_mode` (carpeta `Ruben/`):
  - **Doublet intercalado con el asignador** (encontrado con el log a 250 Hz: sólo ~1 de
    cada 5 muestras de `actuator_servos` tenía el valor del doublet). Causa: `setSetpointType`
    llamaba `setActive(true)` antes de `update()` y la librería no enviaba a PX4 la
    configuración de DirectActuators (`flag_control_allocation_enabled` nunca bajaba a 0).
    Corregido: ahora la bandera vale 0 exactamente 1.000 s (= 2·T½) y δe se mantiene en
    base ± A sin muestras intercaladas.
  - **Reloj del ensayo = reloj del nodo**: los escalones de ~1.3 s del timesync uXRCE-DDS
    provocaban abortos *AirspeedValidated perdido* y adelantaban los cronómetros de fase.
  - **Criterio de trim filtrado** (`trim_filter_tau_s` = 0.5 s, `trim_rate_spike_factor` = 4):
    media exponencial de V, p, q, r, φ y guarda de picos; resumen por criterio en el log
    ("Trim alcanzado/NO alcanzado antes de STEP n …").
  - Validado en SITL por la app: secuencia completa, 2 doublets limpios, escalones del
    timesync de hasta 1.35 s y muestras sin traducir descartadas sin abortos.
- Hallazgo de identificación: al salir de DirectActuators PX4 reinicia el integrador de pitch
  rate. Con el `gz_rc_cessna` de serie (integrador saturado) la recuperación arrancaba con un
  picado mayor que el doublet (q −0.22 rad/s, Δθ 4.2°); con `TRIM_PITCH = 0.30`, q 0.07–0.09
  rad/s y Δθ 1.5–2.1°. Queda un transitorio menor por el reinicio de la consigna de cabeceo.

**2026-10-09 (noche) — prueba SITL de validación completa desde la app**
- Ensayo `ensayo_003`, conducido por la app y visible en el navegador:
  - registro del ensayo, **Iniciar perfil**, diagnóstico en vivo sin fallas, secuencia completa
    con 2 doublets limpios y trim filtrado con 0 % de fallas;
  - **ABORTAR** desde la app (44 ms por el puente) → HANDOFF_HOLD y aviso rojo;
  - procesamiento en el ensayo registrado y ZIP.
- **Datos**: los CSV cubren sólo el vuelo (en el aire ± 5 s). PX4 SITL registra desde el
  arranque, y el tiempo en tierra a 250 Hz producía 140 MB de CSV y 58 s de proceso (ahora
  42 MB y 30 s). Nuevo aviso cuando el EKF reinicia o invalida el rumbo dentro de StepTest.
- `step_test_mode`: `~/surface_doublet_delta` vuelve a 0 al terminar los pulsos y en cada cambio
  de estado; antes quedaba en −A y la tarjeta de la app lo mostraba fijo.
- Segundo vuelo sin reiniciar PX4: aborto *Heading perdido* por alineación del magnetómetro
  en vuelo del EKF (`heading_good_for_control` = 0 durante 1.0 s). Comportamiento correcto del
  nodo; la pestaña Datos ahora lo identifica.

**2026-10-09 (noche) — orden del repositorio**
- Nueva estructura (mapa en el `README.md` de la raíz):
  - `manual/`: `main.tex`, `referencias.bib`, `main.pdf` y los auxiliares de LaTeX;
  - `docs/`: `GUIA_PX4_ROS2_MODOS.md`, más `docs/referencia/` con el material previo;
  - `ros2/step_test_mode/`: paquete completo, antes la carpeta `Ruben/`, con `CMakeLists.txt`,
    `package.xml` y `config/`; el YAML de la Pi va en `config/pi/` porque Windows no
    distingue `step_test.yaml` de `Step_Test.YAML`;
  - `ros2/mi_modo_fw/`: plantilla, antes `plantillas/mi_modo_fw/`.
- Las menciones a `Ruben/` y `plantillas/` en las entradas anteriores de este historial se
  refieren a esas rutas antiguas.
- `tools/enviar_a_pi.ps1` empaqueta `studio/`, `ros2/` y `docs/GUIA_PX4_ROS2_MODOS.md`.
  `ros2/README.md` explica cómo instalar el paquete en WSL y en la Pi.

**2026-10-09 (noche) — alimentación de la acompañante**
- Checklist del perfil **Hardware**: cinco puntos nuevos de alimentación de la acompañante:
  - una sola fuente a la vez (nunca USB-C y regulador juntos);
  - regulador de 2–6S medido con carga, con un pico al conectar la batería de 5.3 V como máximo;
  - fusible y TVS a la salida, electrolítico a la entrada y entrada por el conector principal
    (no por el GPIO);
  - conector antichispa y potenciómetro del regulador fijado;
  - `vcgencmd get_throttled` = `0x0` después de cada vuelo.

  El análisis está en `manual/main.tex`, sección *Alimentación de la computadora acompañante
  en vuelo*.

**2026-10-15 — Raspberry Pi 4 como computadora acompañante**
- La misma microSD funciona en la Pi 4 (2 GB). Nuevo `tools/preparar_pi4.sh`, que se ejecuta
  con `sudo` una vez y se puede repetir:
  - UART por modelo: `[pi4] dtoverlay=disable-bt` → `/dev/ttyAMA0`; `[pi5] uart0-pi5`;
  - grupo `video` para `vcgencmd`;
  - arranque en modo texto (más RAM);
  - servidores NTP por IPv4.
- Nuevo `tools/iniciar_app.sh` y entrada `@reboot` en el crontab (sin `sudo`): la app arranca sola
  al encender la Pi. Guía de campo en [`../docs/CONEXION_RASPBERRY.md`](../docs/CONEXION_RASPBERRY.md).
- Diagnóstico: si falta el puerto serie, la sugerencia depende del modelo de Pi (Pi 4/CM4 →
  `preparar_pi4.sh`; Pi 5 → `uart0-pi5`).
- Perfil Hardware renombrado a "Raspberry Pi 4 + Pixhawk 6X". En una Pi 4 de 2 GB, compilar
  con `MAKEFLAGS=-j1` y sin escritorio; con `-j2` y el escritorio activo se queda sin memoria.
- `tools/crear_hotspot_pi.sh`: red Wi-Fi propia de la Pi (`FlightMode`, Pi en `10.43.0.1`) como
  respaldo automático cuando no hay redes conocidas; campo sin internet.
- `tools/modo_red.sh auto|propia`: modo de red de la Pi (redes conocidas con respaldo a la red propia,
  o siempre la red propia `FlightMode`). Se conserva al reiniciar.

**2026-10-15 — regresión SITL tras mover el proyecto a `D:\ESCUELA\...`**
- La app se arrancó con `tools/iniciar_app.sh` desde la ruta nueva; el script no la duplica si ya
  corre. Ensayo `ensayo_005`:
  - Diagnóstico sin fallas;
  - trim filtrado con 0 % de fallas antes de STEP 1 y STEP 2;
  - secuencia completa hasta HANDOFF_HOLD;
  - Δ doublet 0 → +A → −A → 0;
  - ABORTAR por el puente (120 ms) con aviso rojo;
  - procesamiento con 2 doublets, integrador ≈ −0.09, sin avisos, y ZIP descargado;
  - al detener, 0 procesos huérfanos.
- Perfil Hardware en WSL: el Diagnóstico muestra la sugerencia de Pi 4 cuando falta `/dev/ttyAMA0`.
- `enviar_a_pi.ps1 -SoloEmpaquetar` incluye los scripts nuevos y las dos guías.

**2026-10-16 — primera conexión Pi 4 ↔ Pixhawk 6X**
- Corregido: con la app arrancada por `cron` (`@reboot`), tmux abría las terminales con `sh` y el
  nodo fallaba con `source: not found`. `config/tmux.conf` fija `default-shell /bin/bash` y
  `iniciar_app.sh` exporta `SHELL=/bin/bash`.
- Enlace TELEM2 a 921600 verificado. Requisito: `UXRCE_DDS_CFG` = TELEM 2; venía en Ethernet/UDP
  hacia 127.0.0.1:8888. `SER_TEL2_BAUD` aparece solo después de reiniciar la Pixhawk. El agente
  estableció sesión y StepTest quedó registrado.
- Primeros vuelos reales (tres):
  - aborto por trim y *handoff* validados;
  - en el vuelo 3, PX4 retiró StepTest por `No response from 0` (*failsafe* → RTL).

  Sin doublets. Análisis en `../ensayos/hardware_2026-10-16/ANALISIS.md`.
- **Datos**: un doublet solo cuenta si coincide con el asignador apagado
  (`flag_control_allocation_enabled = 0`, DirectActuators). Antes, en vuelos con viento,
  detectaba como doublets movimientos del elevador hechos por el controlador. Avisa cuando PX4
  nunca activó DirectActuators.

**2026-10-16 (noche) — monitor de enlace, diagnóstico del nodo y V₀ automática**
- **Monitor de enlace** (clave `link` del perfil):
  - el puente ROS cuenta las llegadas de tópicos PX4 clave con suscripción cruda (barata en la
    Pi);
  - el servidor marca *OK / DEGRADADO / CAÍDO* contra `min_hz`, muestra el aviso rojo y registra
    en `logs/<fecha>_enlace.log`;
  - un supervisor mantiene el monitor sin navegador abierto.

  Mínimos fijados a ~la mitad de lo medido en SITL: `arming_check_request_v1` 1.5 Hz (nominal
  3.2), `vehicle_status_v1` 1.0 (2.0), posición 20 (50), airspeed 5 (10), `timesync_status` 0.3
  (0.7–1).
- **Nodo:**
  - `airspeed_baseline_from_current` (V₀ = airspeed filtrada al activar);
  - informe cada 5 s del trim (valores filtrados y criterios que fallan);
  - **motivo de salida**: fin/handoff del nodo, retirado por PX4 (*failsafe*) o cambio de modo
    desde RC/QGC, con el `nav_state` de PX4;
  - aceptación de los escalones del timesync de 2 s a 1 h (en SITL llegaron a 4.8 s y provocaban
    abortos *VehicleStatus perdido*).
- **Validado en SITL:**
  - secuencia completa con V₀ automática y escalones de 3.8–4.8 s sin abortos;
  - el monitor detecta el corte del agente en 1–2 s y lo registra;
  - motivos de salida "fin/handoff" y "cambio de modo";
  - al congelar el nodo 3 s, PX4 reprodujo el vuelo 3 (`No response from 0` → *failsafe* → RTL).
- **Mundo `config/worlds/pirrupista.sdf`:** ubicación, altitud, campo magnético y viento medio
  (7 m/s desde 77°) del 16 oct. **Limitación:** con `rc_cessna` en Gazebo 8 el sensor de airspeed
  ignora el viento mientras la aerodinámica sí lo usa. Con 7 m/s el avión no despega ni se
  sostiene (en tierra el viento lo empuja hacia atrás). El sistema `WindEffects` (ráfagas)
  empeoraba el problema y se retiró.
- `enviar_a_pi.ps1` da permiso de ejecución también a `tools/*.sh` (tar desde Windows lo pierde y el arranque automático `iniciar_app.sh` fallaba).

**2026-11-12 — Raspberry Pi 5, envolvente de vuelo y mejoras tras los choques del 23 oct**
- **Nodo:** aborto por **envolvente de vuelo** → HOLD si, de forma sostenida
  (`envelope_violation_time_s` = 0.5 s, reloj del nodo), la CAS < `envelope_min_airspeed_mps` (10),
  |alabeo| > `envelope_max_roll_deg` (45) o |cabeceo| > `envelope_max_pitch_deg` (30). Validado en
  SITL: CAS mínima 30 → aborto a los 0.5 s; alabeo máximo 5° → aborto en el primer giro; límites
  normales → ensayo completo sin aborto falso (alabeo máx. 18°, cabeceo 3.5°, CAS mín. 13.4 m/s).
- **Diagnóstico:** índice de servo contra `CA_SV_CS*_TYPE` del último ULog; límites de vuelo con
  **modo banco** explícito; UART ocupado por otro proceso (y T1 no arranca).
- **Alimentación de la Pi:** tarjeta, aviso rojo y `logs/<fecha>_energia.log`.
- **Hora:** distintivo ⏱ y sincronización desde el navegador (`tools/permitir_hora.sh`, una vez);
  `metadata.txt` guarda la hora del navegador y el desfase.
- **Datos:** «Revisar vuelo» (triage) y «Descargar de la Pixhawk» por MAVLink (`server/px4logs.py`,
  también como CLI en la PC).
- **Instalación:** `pymavlink` en `requirements.txt`; `run.sh` ya no se queda esperando a pip sin
  internet (falla en ~5 s y arranca con las dependencias actuales). `enviar_a_pi.ps1` sincroniza las
  fuentes del nodo y `step_test.yaml` (SITL) en `~/ros2_ws/src/step_test_mode` (nunca `Step_Test.YAML`),
  extrae con la hora de la Pi (`tar -m`) y compila con `-CompilarNodo`.
- **Perfil hardware:** título Pi 5, `power: true`, `mavlink_dev: auto`, checklist con alimentación,
  hora y modo banco.

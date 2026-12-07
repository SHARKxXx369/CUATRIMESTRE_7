# Conectarse a la Raspberry Pi sin teclado ni ratón

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Guía de campo para usar **FlightMode Studio** en la Raspberry Pi 5 del Bixler desde una laptop
o un teléfono. La Pi no necesita monitor, teclado ni ratón.

## Qué pasa al encender la Pi

1. La Pi arranca en **modo texto**. No hay escritorio, y así queda más RAM para ROS 2.
2. Se conecta **sola** por las dos vías:
   - **cable Ethernet**: crea su propia red; la Pi es `10.42.0.1` y da IP a la laptop;
   - **Wi-Fi**: se une a la primera red conocida que encuentre: `OmenB`, `AZAEL`, `LEGION_5` o
     `SoyUNAQ`. **Si no ve ninguna, crea su propia red `FlightMode`** (opción C), siempre que
     ya hayas ejecutado `crear_hotspot_pi.sh` una vez.
3. **Unos 20 s después de arrancar, FlightMode Studio se inicia solo.** El primer acceso responde
   en **1–2 min** desde que conectas la energía.

| Dato | Valor |
|---|---|
| Usuario | `bixler5` |
| Nombre en la red | `bixlerpi5` (o `bixlerpi5.local`) |
| Puerto de la app | `8800` |
| Token de acceso | en la Pi: `cat ~/.flightmode_studio_token` |

## Opción A: laptop con cable Ethernet (la más confiable)

1. Conecta el cable entre la Pi y la laptop. No necesita router ni internet.
2. Espera a que el puerto Ethernet de la laptop diga *Conectado*. La laptop recibe una IP
   `10.42.0.x`.
3. Abre en el navegador:

   ```text
   http://10.42.0.1:8800/?token=TU_TOKEN
   ```

Solo la primera vez hay que poner el token en la dirección. Después el navegador lo recuerda y
basta `http://10.42.0.1:8800`.

## Opción B: teléfono o laptop por Wi-Fi

La Pi y tu dispositivo tienen que estar en **la misma red Wi-Fi**.

**En campo:**
1. Activa el **punto de acceso de tu teléfono** con el nombre y la contraseña de una red que la
   Pi ya conozca (`AZAEL`, `OmenB` o `LEGION_5`). Así no hay que configurar nada en la Pi.
2. Enciende la Pi y espera 1–2 min.
3. Busca la IP de la Pi en el teléfono: *Punto de acceso → Dispositivos conectados*. Aparece como
   `bixlerpi5`.
4. Abre en el navegador del teléfono:

   ```text
   http://IP_DE_LA_PI:8800/?token=TU_TOKEN
   ```

   En laptop con Windows, macOS o en iPhone también sirve `http://bixlerpi5.local:8800`. Android
   suele no resolver los nombres `.local`: usa la IP.

**Para usar la laptop en el mismo punto de acceso del teléfono:** conecta la laptop también a ese
punto de acceso y usa la misma dirección. Algunos teléfonos aíslan a sus clientes entre sí. Si la
laptop no llega a la Pi, usa el teléfono o el cable (opción A).

**Para agregar una red Wi-Fi nueva** (con cable conectado, opción A):

```bash
# Laptop: abrir una sesión en la Pi
ssh bixler5@10.42.0.1
# En la Pi (pide la contraseña de bixler5):
sudo nmcli dev wifi connect "NOMBRE_DE_LA_RED" password "CONTRASEÑA"
nmcli connection show          # la red queda guardada y se conecta sola en adelante
```

## Opción C: red Wi-Fi propia de la Pi (campo sin internet)

**No se necesita internet en ningún caso.** La app corre en la Pi; basta una red local. Las
opciones A y B también funcionan sin internet:
- el cable no la usa;
- el punto de acceso de un teléfono **Android** crea su red Wi-Fi aunque no tenga datos ni señal
  (en iPhone a veces no deja activarlo sin datos móviles).

La opción C no depende de nada: la Pi crea su propia red.

**Configuración (una sola vez, en la Pi o por SSH con el cable):**

```bash
sudo bash ~/App_FlightMode/studio/tools/crear_hotspot_pi.sh
```

El script imprime el nombre de la red (`FlightMode`) y una contraseña aleatoria. **Anótala.**
Para elegir tú el nombre y la contraseña (mínimo 8 caracteres):

```bash
sudo bash ~/App_FlightMode/studio/tools/crear_hotspot_pi.sh FlightMode MiClave2026
```

**En campo:**
1. Enciende la Pi **lejos de las redes conocidas**, o con tu punto de acceso apagado. Si no ve
   ninguna red guardada, en 1–2 min aparece la red `FlightMode`.
2. Conecta el teléfono o la laptop a `FlightMode` con su contraseña. El teléfono puede avisar de
   que la red "no tiene internet": elige *mantener la conexión*.
3. Abre `http://10.43.0.1:8800/?token=TU_TOKEN`.

**Forzarla o quitarla** (con SSH por cable):

| Acción | Comando |
|---|---|
| Activar ahora la red propia | `sudo nmcli connection up FlightMode-AP` |
| Volver a tu Wi-Fi | `sudo nmcli connection up "NOMBRE_DE_TU_RED"` |
| Eliminar la red propia | `sudo nmcli connection delete FlightMode-AP` |

Mientras la Pi es punto de acceso no tiene internet por Wi-Fi. Para volar no lo necesita.

**La hora sin internet.** La Pi 5 tiene reloj, pero sin la batería opcional no lo conserva
apagada. Sin internet arranca con la última hora que guardó, así que las fechas de logs y
`ensayo_NNN` pueden quedar desfasadas (los ULog de la Pixhawk no: usan GPS).

- Si la hora está mal, la app muestra en la cabecera **⏱ Pi atrasada … — sincronizar**: al
  pulsarlo pone la hora de la Pi con la de tu teléfono o laptop.
- Para que el botón funcione, **una sola vez** en la Pi:
  `sudo bash ~/App_FlightMode/studio/tools/permitir_hora.sh`
  (crea `/etc/sudoers.d/flightmode-hora`, que sólo permite `date -s` sin contraseña).
- Cada `metadata.txt` de ensayo guarda además la hora del navegador y el desfase.
- Solución permanente: batería RTC oficial de la Pi 5 en el conector BAT.

## Elegir el modo de red: auto o propia

| Modo | Qué hace | Comando (en la Pi, o por SSH con el cable) |
|---|---|---|
| **auto** (modo 1) | Busca `OmenB` o `Galaxy S25 Ultra`; si no ve ninguna, levanta la red `FlightMode` | `sudo bash ~/App_FlightMode/studio/tools/modo_red.sh auto` |
| **propia** (modo 2) | Siempre crea la red `FlightMode` y no intenta conectarse a otras | `sudo bash ~/App_FlightMode/studio/tools/modo_red.sh propia` |
| Ver el modo actual | — | `bash ~/App_FlightMode/studio/tools/modo_red.sh` |

El modo elegido se aplica al momento y **se conserva al reiniciar**. En modo *propia*, conéctate a
`FlightMode` y abre `http://10.43.0.1:8800`. El cable (`10.42.0.1`) funciona en ambos modos.

Si cambias a *propia* estando conectado por Wi-Fi, esa sesión se corta: hazlo por el cable o desde
la terminal de la Pi.

## Uso de la app en una prueba

1. Abre la app y elige el perfil **Hardware · Raspberry Pi 5 + Pixhawk 6X**.
2. **Diagnóstico**: todo en verde. El índice de servo avisa hasta que lo verifiques en banco;
   si no coincide con la configuración de la Pixhawk (último ULog) es ✗. Si la cabecera muestra
   **MODO BANCO**, desactívalo antes de volar.
3. **Checklist y ensayo** → *Registrar ensayo* (guarda los parámetros con los que vas a volar).
4. **▶ Iniciar perfil**: agente → nodo → estado. Los procesos siguen vivos aunque cierres el
   navegador o se caiga el Wi-Fi.
5. Después del vuelo:
   1. conecta la Pixhawk a la Pi con un cable USB y en **Datos → Descargar de la Pixhawk**
      lista y descarga el log (o descárgalo en QGroundControl y súbelo con *Subir .ulg*);
   2. **Revisar vuelo**: veredicto en segundos (modos, RC, velocidad contra pérdida, actitud);
   3. elige *Procesar en* tu `ensayo_NNN` y pulsa **Procesar**;
   4. pulsa **Descargar ZIP**.
6. **■ Detener todo** al terminar.

## Durante la prueba: tarjeta "Enlace PX4"

En la pestaña **Terminales**, la tarjeta *Enlace PX4 → computadora* debe estar en **OK**. Si
pasa a **DEGRADADO** o **CAÍDO**:
- aparece el aviso rojo;
- PX4 puede retirar StepTest con *failsafe* (RTL);
- revisa el cable TELEM2 y aleja la Pi y su cable del ESC.

Después del vuelo, el detalle queda en `~/flightmode_ensayos/logs/<fecha>_enlace.log`.

## Durante la prueba: tarjeta "Alimentación Raspberry Pi"

Debe estar en **OK** con todo encendido (Pixhawk, receptor, motor en ralentí). Si pasa a
**BAJO VOLTAJE** o **LIMITADA** aparece el aviso rojo: la Pi puede reiniciarse sola y el nodo
desaparecería en vuelo. **AVISO** indica que ya ocurrió desde el arranque o que la entrada de
5 V está por debajo de 4.85 V. Revisa el regulador y su cable **con carga** antes de volar. El
detalle queda en `~/flightmode_ensayos/logs/<fecha>_energia.log`.

## Apagar la Pi correctamente

Cortar la energía con la Pi encendida puede dañar la microSD. Antes de desconectar la batería o el
USB-C:

- desde la app: pestaña **Terminales** → terminal *Shell* → escribe `sudo poweroff` y tu
  contraseña;
- o por SSH: `ssh bixler5@10.42.0.1` y luego `sudo poweroff`.

Espera a que el LED verde deje de parpadear, unos 10 s, y entonces desconecta.

## Si algo no responde

| Síntoma | Qué hacer |
|---|---|
| La página no carga 2 min después de encender | Por SSH: `tmux -L fmsrv ls`. Si no aparece `studio`: `~/App_FlightMode/studio/tools/iniciar_app.sh`. Registros: `~/flightmode_server.log` y `~/flightmode_cron.log`. |
| Pide token | `cat ~/.flightmode_studio_token` en la Pi, y abre la dirección con `?token=...`. |
| Con cable, la laptop no obtiene IP `10.42.0.x` | Desconecta y vuelve a conectar el cable. Revisa que se enciendan los LEDs del puerto en ambos lados. |
| No encuentro la IP por Wi-Fi | Usa el cable (opción A) y por SSH ejecuta `hostname -I`. La segunda IP es la del Wi-Fi. |
| La Pi se reinicia sola o el LED rojo parpadea | Falta energía. Usa una fuente de 5.1 V con capacidad suficiente (la oficial de la Pi 5 es de 5 A) y nada en los pines de 5 V del GPIO. Revisa la tarjeta **Alimentación** de la app o `vcgencmd get_throttled` (debe dar `0x0`). |
| T1 (agente) no arranca: «ya está abierto por otro proceso» | Otro `MicroXRCEAgent` (p. ej. lanzado a mano por SSH) tiene `/dev/ttyAMA0`. Ciérralo con el `kill <PID>` que muestra la app. |
| La app tarda en abrir tras actualizarla | Sin internet, `run.sh` intenta instalar dependencias nuevas ~5 s y arranca con las actuales. |
| Quiero el escritorio gráfico otra vez | `sudo systemctl set-default graphical.target` y `sudo reboot`. |

## Referencia: qué se configuró en la Pi

| Elemento | Dónde | Para qué |
|---|---|---|
| UART de la Pixhawk | `/boot/firmware/config.txt`: `[pi5] dtoverlay=uart0-pi5` (y `[pi4] dtoverlay=disable-bt`) | `/dev/ttyAMA0` en GPIO 14/15 (pines 8/10) a 921600 baudios |
| Hora desde la app | `/etc/sudoers.d/flightmode-hora` · `permitir_hora.sh` | Botón ⏱ de la cabecera |
| Descarga de ULog por USB | `pymavlink` en `~/App_FlightMode/studio/.venv` | Datos → Descargar de la Pixhawk |
| Arranque automático de la app | `crontab -l` → `@reboot … iniciar_app.sh` | La app se inicia sola al encender |
| Modo texto | `systemctl get-default` = `multi-user.target` | Más RAM libre (Pi 4 de 2 GB) |
| Hora por NTP (IPv4) | `/etc/systemd/timesyncd.conf.d/flightmode.conf` | Fechas correctas en ensayos y ULog |
| Red Wi-Fi propia (respaldo) | `nmcli connection show FlightMode-AP` · `crear_hotspot_pi.sh` | Campo sin redes conocidas: `10.43.0.1` |
| Script que lo hace todo | `sudo bash ~/App_FlightMode/studio/tools/preparar_pi4.sh` | Se puede repetir sin riesgo |

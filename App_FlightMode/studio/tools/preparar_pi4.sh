#!/usr/bin/env bash
# Prepara una microSD de Ubuntu 24.04 (configurada antes en una Pi 5) para usarse en una
# Raspberry Pi 4 / CM4 como computadora acompañante de la Pixhawk.
#
# Uso (en la Pi, terminal local o SSH):
#   sudo bash ~/App_FlightMode/studio/tools/preparar_pi4.sh ["AAAA-MM-DD HH:MM"]
#
# Qué hace (es seguro ejecutarlo varias veces):
#   1. Respaldo de /boot/firmware/config.txt (config.txt.respaldo_pi5, sólo la primera vez).
#   2. UART por modelo: [pi4] dtoverlay=disable-bt (PL011 en GPIO14/15 = /dev/ttyAMA0) y
#      [pi5] dtoverlay=uart0-pi5. La misma microSD arranca bien en ambas placas.
#   3. Deshabilita hciuart (el Bluetooth ya no usa el UART).
#   4. Agrega el usuario al grupo video (vcgencmd get_throttled sin sudo).
#   5. Arranque en modo texto (sin escritorio): libera ~0.5 GB de RAM en la Pi 4 de 2 GB.
#      Para volver al escritorio: sudo systemctl set-default graphical.target
#   6. Ajusta la fecha si se pasa como argumento (la Pi no tiene reloj de respaldo).
#   7. Servidores NTP por IPv4 (en hotspots sin IPv6 el predeterminado nunca sincroniza).
# Al terminar hay que reiniciar: sudo reboot
set -euo pipefail

if [ "$(id -u)" -ne 0 ]; then
    echo "Ejecuta con sudo:  sudo bash $0" >&2
    exit 1
fi
CFG=/boot/firmware/config.txt
USUARIO=${SUDO_USER:-bixler5}

[ -f "$CFG.respaldo_pi5" ] || cp "$CFG" "$CFG.respaldo_pi5"
echo "1. Respaldo: $CFG.respaldo_pi5"

if grep -q '^dtoverlay=disable-bt' "$CFG"; then
    echo "2. UART por modelo: ya estaba configurado"
else
    sed -i '/^dtoverlay=uart0-pi5$/d' "$CFG"
    printf '\n[pi4]\ndtoverlay=disable-bt\n\n[pi5]\ndtoverlay=uart0-pi5\n\n[all]\n' >> "$CFG"
    echo "2. UART por modelo: [pi4] disable-bt, [pi5] uart0-pi5"
fi

systemctl disable --now hciuart >/dev/null 2>&1 || true
echo "3. hciuart deshabilitado (si existía)"

usermod -aG video "$USUARIO"
echo "4. $USUARIO en el grupo video"

systemctl set-default multi-user.target >/dev/null
echo "5. Arranque en modo texto (multi-user.target)"

if [ $# -ge 1 ]; then
    date -s "$1" >/dev/null
    echo "6. Fecha ajustada: $(date)"
else
    echo "6. Fecha sin cambios: $(date)   (pásala como argumento si está mal)"
fi

# 7. Servidores de hora alcanzables por IPv4. El predeterminado (ntp.ubuntu.com) resuelve
#    primero a IPv6 y en redes sin IPv6 (hotspots) timesyncd nunca sincroniza.
mkdir -p /etc/systemd/timesyncd.conf.d
cat > /etc/systemd/timesyncd.conf.d/flightmode.conf <<'CONF'
[Time]
NTP=0.mx.pool.ntp.org 1.mx.pool.ntp.org 0.pool.ntp.org 1.pool.ntp.org
CONF
timedatectl set-ntp true
systemctl restart systemd-timesyncd
for _ in $(seq 1 20); do
    [ "$(timedatectl show -p NTPSynchronized --value)" = yes ] && break
    sleep 2
done
echo "7. Hora por NTP (IPv4): $(date)  sincronizada=$(timedatectl show -p NTPSynchronized --value)"

echo
echo "Configuración final del UART:"
grep -nE '^\[|uart|disable-bt' "$CFG"
echo
echo "Listo. Reinicia para aplicar:  sudo reboot"

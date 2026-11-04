#!/usr/bin/env bash
# Crea la red Wi-Fi propia de la Raspberry Pi para usar FlightMode Studio en campo sin internet.
#
# Uso (en la Pi):
#   sudo bash ~/App_FlightMode/studio/tools/crear_hotspot_pi.sh [NOMBRE_RED] [CONTRASEÑA]
#   (sin argumentos: red "FlightMode" y una contraseña aleatoria que se imprime al final)
#
# Comportamiento (NetworkManager):
#   - Perfil "FlightMode-AP" en wlan0, modo punto de acceso, WPA2, IP de la Pi 10.43.0.1/24
#     con DHCP para los clientes. La red del cable Ethernet ("directo", 10.42.0.1) no cambia.
#   - Prioridad -10: si al arrancar la Pi ve una red Wi-Fi conocida (prioridad 0) se conecta a
#     ella; si no ve ninguna, levanta su propia red.
#   - Mientras la Pi es punto de acceso no tiene internet por Wi-Fi (no lo necesita para volar).
# Activarla ya:      sudo nmcli connection up FlightMode-AP
# Volver al Wi-Fi:   sudo nmcli connection up "NOMBRE_DE_TU_RED"
# Quitarla:          sudo nmcli connection delete FlightMode-AP
set -euo pipefail

if [ "$(id -u)" -ne 0 ]; then
    echo "Ejecuta con sudo:  sudo bash $0 [NOMBRE_RED] [CONTRASEÑA]" >&2
    exit 1
fi
SSID=${1:-FlightMode}
PASS=${2:-$(tr -dc 'a-hjkmnp-z2-9' </dev/urandom | head -c 10)}
if [ ${#PASS} -lt 8 ]; then
    echo "La contraseña debe tener al menos 8 caracteres" >&2
    exit 1
fi

nmcli connection delete FlightMode-AP >/dev/null 2>&1 || true
nmcli connection add type wifi ifname wlan0 con-name FlightMode-AP ssid "$SSID" \
    802-11-wireless.mode ap 802-11-wireless.band bg 802-11-wireless.channel 6 \
    ipv4.method shared ipv4.addresses 10.43.0.1/24 ipv6.method disabled \
    wifi-sec.key-mgmt wpa-psk wifi-sec.psk "$PASS" \
    connection.autoconnect yes connection.autoconnect-priority -10 >/dev/null

echo "Red propia de la Pi creada (se usa cuando no hay una red conocida a la vista)."
echo
echo "  Nombre de la red : $SSID"
echo "  Contraseña       : $PASS"
echo "  App              : http://10.43.0.1:8800"
echo
echo "Anota la contraseña. Para probarla ahora: sudo nmcli connection up FlightMode-AP"

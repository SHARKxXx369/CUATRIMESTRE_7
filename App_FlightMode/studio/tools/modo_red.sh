#!/usr/bin/env bash
# Elige cómo se conecta la Raspberry Pi por Wi-Fi. El modo se guarda y se respeta al reiniciar.
#
#   sudo bash ~/App_FlightMode/studio/tools/modo_red.sh auto     # modo 1: redes conocidas; si no hay, red propia
#   sudo bash ~/App_FlightMode/studio/tools/modo_red.sh propia   # modo 2: siempre la red propia FlightMode
#   bash ~/App_FlightMode/studio/tools/modo_red.sh               # muestra el modo actual (sin sudo)
#
# Requiere que exista el perfil FlightMode-AP (crear_hotspot_pi.sh). El cable Ethernet
# ("directo", 10.42.0.1) no se toca en ningún modo.
set -euo pipefail
export LC_ALL=C   # nmcli en inglés (yes/no) para poder comparar
AP=FlightMode-AP

clientes() {   # perfiles Wi-Fi que no son la red propia
    nmcli -t -f NAME,TYPE connection show | awk -F: '$2=="802-11-wireless"{print $1}' | grep -vx "$AP" || true
}

mostrar() {
    echo "Perfiles Wi-Fi (nombre, se conecta solo, prioridad):"
    local activos=0
    while read -r c; do
        a=$(nmcli -g connection.autoconnect connection show "$c")
        echo "  $c  $a  $(nmcli -g connection.autoconnect-priority connection show "$c")"
        [ "$a" = yes ] && activos=$((activos + 1))
    done < <(clientes; echo "$AP")
    [ "$(nmcli -g connection.autoconnect connection show "$AP")" = yes ] && activos=$((activos - 1))
    if [ "$activos" -eq 0 ]; then
        echo "Modo actual: propia (siempre red FlightMode)"
    else
        echo "Modo actual: auto (redes conocidas; si no hay, red propia)"
    fi
    echo "Conectado ahora: $(nmcli -t -f NAME,DEVICE connection show --active | awk -F: '$2=="wlan0"{print $1}')"
}

case "${1:-}" in
    "") mostrar; exit 0 ;;
    auto|propia) ;;
    *) echo "Uso: sudo bash $0 auto|propia" >&2; exit 1 ;;
esac
[ "$(id -u)" -eq 0 ] || { echo "Ejecuta con sudo: sudo bash $0 $1" >&2; exit 1; }
nmcli connection show "$AP" >/dev/null 2>&1 || { echo "No existe $AP: ejecuta primero crear_hotspot_pi.sh" >&2; exit 1; }

if [ "$1" = auto ]; then
    clientes | while read -r c; do nmcli connection modify "$c" connection.autoconnect yes connection.autoconnect-priority 0; done
    nmcli connection modify "$AP" connection.autoconnect yes connection.autoconnect-priority -10
    echo "Modo auto: buscando red conocida..."
    nmcli connection down "$AP" >/dev/null 2>&1 || true
    nmcli device wifi rescan >/dev/null 2>&1 || true
    sleep 8
    nmcli device connect wlan0 >/dev/null 2>&1 || nmcli connection up "$AP" >/dev/null 2>&1 || true
else
    clientes | while read -r c; do nmcli connection modify "$c" connection.autoconnect no; done
    nmcli connection modify "$AP" connection.autoconnect yes connection.autoconnect-priority 0
    nmcli connection up "$AP" >/dev/null
    echo "Modo propia: red FlightMode activa → http://10.43.0.1:8800"
fi
mostrar

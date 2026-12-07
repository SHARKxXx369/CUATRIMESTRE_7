#!/bin/bash
# Permite que FlightMode Studio ponga la hora de la Pi con la del navegador (botón «⏱ … sincronizar»).
# La Pi 5 en campo no tiene NTP ni batería en el RTC: sin esto los logs quedan con fecha errónea.
#
# Uso (una sola vez, en la Pi):  sudo bash ~/App_FlightMode/studio/tools/permitir_hora.sh
#
# Crea /etc/sudoers.d/flightmode-hora con UNA regla: el usuario puede ejecutar `date -s ...`
# sin contraseña. No da ningún otro permiso. Para quitarla: sudo rm /etc/sudoers.d/flightmode-hora
set -euo pipefail

if [ "$(id -u)" -ne 0 ]; then
  echo "Ejecutar con sudo: sudo bash $0" >&2
  exit 1
fi
USUARIO="${SUDO_USER:-${1:-}}"
if [ -z "$USUARIO" ] || [ "$USUARIO" = "root" ]; then
  echo "No sé para qué usuario: ejecutar con sudo desde la cuenta de la app (o pasar el usuario)." >&2
  exit 1
fi
DATE_BIN="$(command -v date)"
REGLA="$USUARIO ALL=(root) NOPASSWD: $DATE_BIN -s *"
TMP="$(mktemp)"
echo "# FlightMode Studio: sincronizar la hora desde la app (studio/tools/permitir_hora.sh)" > "$TMP"
echo "$REGLA" >> "$TMP"
if ! visudo -cf "$TMP" >/dev/null; then
  echo "La regla no pasó visudo; no se instaló." >&2
  rm -f "$TMP"
  exit 1
fi
install -m 0440 -o root -g root "$TMP" /etc/sudoers.d/flightmode-hora
rm -f "$TMP"
echo "Listo: $REGLA"
echo "Prueba: sudo -n $DATE_BIN -s @\$(date +%s) (no debe pedir contraseña)"

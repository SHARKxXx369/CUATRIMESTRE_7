#!/usr/bin/env bash
# Arranca FlightMode Studio en segundo plano (tmux -L fmsrv, sesión "studio") si no está
# corriendo ya. Lo ejecuta el crontab @reboot de la Raspberry Pi al encender; también sirve
# a mano por SSH.
#   Ver la consola del servidor:  tmux -L fmsrv attach -t studio   (salir: Ctrl-b d)
#   Detener la app:                tmux -L fmsrv kill-server
#   Instalar el arranque automático (una vez, sin sudo):
#     (crontab -l 2>/dev/null | grep -v iniciar_app.sh; \
#      echo "@reboot sleep 20 && $HOME/App_FlightMode/studio/tools/iniciar_app.sh >> $HOME/flightmode_cron.log 2>&1") | crontab -
cd "$(dirname "$0")/.." || exit 1
export SHELL=/bin/bash   # cron arranca con SHELL=/bin/sh; tmux lo heredaría
if tmux -L fmsrv has-session -t studio 2>/dev/null; then
    echo "$(date '+%F %T') FlightMode Studio ya estaba corriendo"
    exit 0
fi
tmux -L fmsrv new-session -d -s studio "./run.sh --host 0.0.0.0 2>&1 | tee $HOME/flightmode_server.log"
echo "$(date '+%F %T') FlightMode Studio iniciado (consola: tmux -L fmsrv attach -t studio)"

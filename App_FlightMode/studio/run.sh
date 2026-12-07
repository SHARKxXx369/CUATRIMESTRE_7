#!/usr/bin/env bash
# FlightMode Studio — instalación (primera vez) y arranque.
#   ./run.sh                 → sólo localhost (SITL en WSL2: abrir http://localhost:8800 en Windows)
#   ./run.sh --host 0.0.0.0  → accesible desde la laptop por red (Raspberry Pi)
set -euo pipefail
cd "$(dirname "$0")"

if ! command -v tmux >/dev/null; then
    echo "Falta tmux:  sudo apt install -y tmux" >&2
    exit 1
fi

# Las dependencias incluyen binarios compilados (x86_64 en la PC, aarch64 en la Pi 5):
# si la carpeta se copió desde otra arquitectura, se reinstalan.
ARCH="$(uname -m)"
if [ -f .deps_arch ] && [ "$(cat .deps_arch)" != "$ARCH" ]; then
    echo "Dependencias instaladas para $(cat .deps_arch), esta máquina es $ARCH: reinstalando" >&2
    rm -rf .venv .pydeps .deps_arch .deps_stamp
fi
# Huella de requirements.txt: si cambia (p. ej. se agregó pyulog), se instala lo nuevo.
STAMP="$ARCH $(sha256sum requirements.txt | cut -c1-16)"
# En campo la Pi no tiene internet: pip debe fallar rápido y la app arrancar igual (las funciones
# que necesiten el paquete nuevo avisan al usarse). Se reintenta en el siguiente arranque con red.
PIP_OPTS=(-q --retries 0 --timeout 5)
offline_note() { echo "AVISO: sin internet, no se instalaron dependencias nuevas de requirements.txt; la app arranca con las actuales" >&2; }

# Dependencias aisladas: venv si python3-venv está instalado; si no, ./.pydeps (pip --target).
if [ -x .venv/bin/python ]; then
    PY=.venv/bin/python
    if [ "$(cat .deps_stamp 2>/dev/null)" != "$STAMP" ]; then
        echo "requirements.txt cambió: actualizando .venv" >&2
        .venv/bin/python -m pip install "${PIP_OPTS[@]}" -r requirements.txt && echo "$STAMP" > .deps_stamp || offline_note
    fi
elif [ -d .pydeps ]; then
    PY=python3; export PYTHONPATH="$PWD/.pydeps${PYTHONPATH:+:$PYTHONPATH}"
    if [ "$(cat .deps_stamp 2>/dev/null)" != "$STAMP" ]; then
        echo "requirements.txt cambió: actualizando ./.pydeps (puede tardar unos minutos)" >&2
        python3 -m pip install "${PIP_OPTS[@]}" --upgrade --target .pydeps -r requirements.txt && echo "$STAMP" > .deps_stamp || offline_note
    fi
elif python3 -m venv .venv >/dev/null 2>&1 && .venv/bin/python -m pip --version >/dev/null 2>&1; then
    .venv/bin/python -m pip install -q -r requirements.txt
    PY=.venv/bin/python
    echo "$ARCH" > .deps_arch; echo "$STAMP" > .deps_stamp
else
    rm -rf .venv
    echo "python3-venv no disponible; instalando dependencias en ./.pydeps" >&2
    python3 -m pip install -q --target .pydeps -r requirements.txt
    PY=python3; export PYTHONPATH="$PWD/.pydeps${PYTHONPATH:+:$PYTHONPATH}"
    echo "$ARCH" > .deps_arch; echo "$STAMP" > .deps_stamp
fi
exec "$PY" -m server.app "$@"

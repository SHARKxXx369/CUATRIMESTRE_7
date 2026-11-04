"""Gestión de terminales como sesiones tmux en un socket dedicado.

Los procesos (agente, nodo, ...) viven dentro de tmux, no dentro del servidor web:
si el navegador se desconecta o el servidor se cae en pleno vuelo, el nodo sigue
corriendo. Cada terminal web es sólo un cliente `tmux attach`.
"""
from __future__ import annotations

import shlex
import subprocess
import time

from .config import CONFIG_DIR

SOCKET = "flightmode"
TMUX = ["tmux", "-L", SOCKET, "-f", str(CONFIG_DIR / "tmux.conf")]
SHELLS = {"bash", "sh", "zsh", "dash", "fish"}


def _pane(session: str) -> str:
    """Destino exacto para comandos de panel ('=nombre' a secas sólo vale para sesiones)."""
    return f"={session}:"


def _run(*args: str) -> subprocess.CompletedProcess:
    return subprocess.run([*TMUX, *args], capture_output=True, text=True)


def exists(session: str) -> bool:
    return _run("has-session", "-t", f"={session}").returncode == 0


def list_sessions() -> set[str]:
    r = _run("list-sessions", "-F", "#{session_name}")
    return set(r.stdout.split()) if r.returncode == 0 else set()


def current_command(session: str) -> str | None:
    r = _run("display-message", "-p", "-t", _pane(session), "#{pane_current_command}")
    return r.stdout.strip() if r.returncode == 0 else None


def is_busy(session: str) -> bool:
    """True si hay un programa en primer plano (no sólo el shell)."""
    cmd = current_command(session)
    return bool(cmd) and cmd not in SHELLS


def start(session: str, command: str, cwd: str, log_path: str | None = None) -> None:
    r = _run("new-session", "-d", "-s", session, "-x", "160", "-y", "48", "-c", cwd)
    if r.returncode != 0:
        raise RuntimeError(r.stderr.strip() or "tmux new-session falló")
    if log_path:
        _run("pipe-pane", "-o", "-t", _pane(session), f"cat >> {shlex.quote(log_path)}")
    if command:
        send_line(session, command)


def send_line(session: str, text: str) -> None:
    _run("send-keys", "-t", _pane(session), "-l", text)
    _run("send-keys", "-t", _pane(session), "Enter")


def interrupt(session: str) -> None:
    _run("send-keys", "-t", _pane(session), "C-c")


def stop(session: str, grace_s: float = 6.0) -> None:
    """Ctrl-C (cierre limpio: el nodo se des-registra de PX4) y luego cerrar la sesión."""
    if not exists(session):
        return
    interrupt(session)
    deadline = time.monotonic() + grace_s
    while time.monotonic() < deadline and is_busy(session):
        time.sleep(0.25)
    if is_busy(session):
        interrupt(session)
        time.sleep(1.0)
    _run("kill-session", "-t", f"={session}")


def capture(session: str, lines: int = 3000) -> str:
    r = _run("capture-pane", "-p", "-J", "-t", _pane(session), "-S", f"-{lines}")
    return r.stdout if r.returncode == 0 else ""


def attach_argv(session: str) -> list[str]:
    return [*TMUX, "attach-session", "-t", f"={session}"]

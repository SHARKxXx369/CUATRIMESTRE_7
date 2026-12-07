"""Arranque ordenado de terminales con dependencias y detección de 'listo'."""
from __future__ import annotations

import asyncio
import re
import subprocess
import threading
import time
from pathlib import Path

from . import tmux
from .config import expand, get_profile

STARTUP_GRACE_S = 3.0
CLEANUP_TIMEOUT_S = 20.0


class PortBusy(RuntimeError):
    """El dispositivo serie de la terminal ya lo tiene abierto otro proceso."""


def check_port_free(prof: dict, term: dict) -> None:
    """Un segundo MicroXRCEAgent en el mismo UART no recibe nada y no da un error claro."""
    dev = prof["vars"].get("serial_dev")
    if not dev or dev not in term.get("cmd", ""):
        return
    from .diagnostics import port_holders
    foreign = [h for h in port_holders(Path(dev)) if not h["app"]]
    if foreign:
        raise PortBusy(f"{dev} ya está abierto por otro proceso: " +
                       "; ".join(f"PID {h['pid']} ({h['cmd']})" for h in foreign) +
                       f". Ciérralo (kill {' '.join(str(h['pid']) for h in foreign)}) y vuelve a iniciar.")


def run_cleanup(term: dict) -> None:
    """Ejecuta los comandos `cleanup` de la terminal (antes de iniciar y después de detener)."""
    for cmd in term.get("cleanup") or []:
        try:
            subprocess.run(["bash", "-c", cmd], capture_output=True, timeout=CLEANUP_TIMEOUT_S)
        except subprocess.TimeoutExpired:
            pass


class Orchestrator:
    def __init__(self) -> None:
        self.started_at: dict[str, float] = {}
        self.ready: set[str] = set()
        self.waiting: set[str] = set()
        self.tasks: dict[str, asyncio.Task] = {}
        self.blocked: dict[str, str] = {}   # sesión → motivo por el que no se pudo iniciar
        # el estado se consulta desde hilos (un sondeo por navegador): la detección de
        # 'lista' y el envío de on_ready deben ocurrir una sola vez
        self._lock = threading.Lock()

    # ---- estado ---------------------------------------------------------------
    def terminal_status(self, term: dict) -> str:
        s = term["session"]
        if s in self.waiting:
            return "waiting"
        if not tmux.exists(s):
            self.ready.discard(s)
            return "stopped"
        elapsed = time.monotonic() - self.started_at.get(s, 0.0)
        if not tmux.is_busy(s):
            # recién lanzada: el shell aún no ejecuta el comando tecleado
            return "starting" if elapsed < STARTUP_GRACE_S else "idle"
        if not term.get("ready"):
            return "running"
        if s not in self.ready:
            with self._lock:
                # descartar el eco del comando para que la regex no coincida consigo misma
                output = tmux.capture(s).replace(term["cmd"], "")
                if s not in self.ready and re.search(term["ready"], output):
                    self.ready.add(s)
                    # comandos a teclear una vez lista (p. ej. 'mavlink start' en pxh>), sólo
                    # si la lanzó esta instancia: tras reiniciar el servidor no se repiten
                    if s in self.started_at:
                        for line in term.get("on_ready") or []:
                            tmux.send_line(s, line)
        if s in self.ready:
            return "ready"
        return "timeout" if elapsed > float(term["ready_timeout_s"]) else "starting"

    def last_alert(self, term: dict) -> str | None:
        """Última línea de la salida que coincide con alguna regex de `alerts` (p. ej. aborto)."""
        patterns = term.get("alerts") or []
        if not patterns or not tmux.exists(term["session"]):
            return None
        hit = None
        for line in tmux.capture(term["session"], 400).splitlines():
            if any(re.search(p, line) for p in patterns):
                hit = line.strip()
        return hit

    def profile_status(self, pid: str) -> list[dict]:
        prof = get_profile(pid)
        return [
            {
                "id": t["id"],
                "title": t.get("title", t["id"]),
                "session": t["session"],
                "cmd": t["cmd"],
                "depends_on": t["depends_on"],
                "ready": t.get("ready"),
                "on_ready": t.get("on_ready") or [],
                "status": self.terminal_status(t),
                "alert": self.blocked.get(t["session"]) or self.last_alert(t),
            }
            for t in prof["terminals"]
        ]

    # ---- acciones ---------------------------------------------------------------
    def _log_path(self, prof: dict, term: dict) -> str:
        logs = expand(prof["vars"].get("records_dir", "~/flightmode_ensayos")) / "logs"
        logs.mkdir(parents=True, exist_ok=True)
        return str(logs / f"{time.strftime('%Y%m%d-%H%M%S')}_{term['session']}.log")

    def start_terminal(self, prof: dict, term: dict) -> None:
        s = term["session"]
        if tmux.exists(s):
            return
        self.blocked.pop(s, None)
        try:
            check_port_free(prof, term)
        except PortBusy as e:
            self.blocked[s] = str(e)
            raise
        cwd = str(expand(prof["vars"].get("workspace", "~")))
        if not Path(cwd).is_dir():
            cwd = str(Path.home())
        self.ready.discard(s)
        # procesos huérfanos de una ejecución anterior (p. ej. el servidor de Gazebo, que
        # sobrevive al Ctrl-C de PX4) impiden arrancar: se limpian antes de iniciar
        run_cleanup(term)
        self.started_at[s] = time.monotonic()
        tmux.start(s, term["cmd"], cwd, self._log_path(prof, term))

    async def stop_terminal(self, term: dict) -> None:
        s = term["session"]
        self.blocked.pop(s, None)
        self.waiting.discard(s)
        self.ready.discard(s)
        await asyncio.to_thread(tmux.stop, s)
        await asyncio.to_thread(run_cleanup, term)

    def force_ready(self, term: dict) -> None:
        self.ready.add(term["session"])

    async def start_profile(self, pid: str) -> None:
        if pid in self.tasks and not self.tasks[pid].done():
            return
        self.tasks[pid] = asyncio.create_task(self._run_profile(pid))

    async def _run_profile(self, pid: str) -> None:
        prof = get_profile(pid)
        terms = {t["id"]: t for t in prof["terminals"]}
        pending = [t for t in prof["terminals"] if not t.get("manual")]
        for t in pending:
            if not tmux.exists(t["session"]):
                self.waiting.add(t["session"])
        try:
            while pending:
                progressed = False
                for t in list(pending):
                    states = [await asyncio.to_thread(self.terminal_status, terms[d]) for d in t["depends_on"]]
                    if all(st in ("ready", "running") for st in states):
                        self.waiting.discard(t["session"])
                        try:
                            await asyncio.to_thread(self.start_terminal, prof, t)
                        except PortBusy:
                            pass   # queda en self.blocked y se muestra como alerta; las dependientes no arrancan
                        pending.remove(t)
                        progressed = True
                    elif any(st in ("stopped", "idle") for st in states):
                        # una dependencia terminó o se detuvo: no seguir encadenando
                        self.waiting.discard(t["session"])
                        pending.remove(t)
                        progressed = True
                    # 'starting' / 'timeout' / 'waiting': seguir esperando
                    # ('Forzar listo' en la UI desbloquea un timeout)
                if pending and not progressed:
                    await asyncio.sleep(0.5)
        finally:
            for t in pending:
                self.waiting.discard(t["session"])

    async def stop_profile(self, pid: str) -> None:
        task = self.tasks.pop(pid, None)
        if task and not task.done():
            task.cancel()
        prof = get_profile(pid)
        # orden inverso: monitores y nodo antes que el agente
        for t in reversed(prof["terminals"]):
            await self.stop_terminal(t)

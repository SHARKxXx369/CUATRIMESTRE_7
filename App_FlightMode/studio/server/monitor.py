"""Gestor del proceso ros_bridge.py: telemetría, llamadas a servicios y consulta del grafo."""
from __future__ import annotations

import asyncio
import itertools
import json
import shlex
import time
from collections import deque
from pathlib import Path

BRIDGE = Path(__file__).resolve().parent / "ros_bridge.py"
WINDOW_S = 60.0
RESTART_BACKOFF_S = 5.0


class Monitor:
    def __init__(self) -> None:
        self.proc: asyncio.subprocess.Process | None = None
        self.tasks: list[asyncio.Task] = []
        self.key: tuple | None = None
        self.series: dict[str, deque] = {}
        self.latest: dict[str, dict] = {}
        self.types: dict[str, str] = {}
        self.stderr: deque[str] = deque(maxlen=40)
        self.error: str | None = None
        self.started_at = 0.0
        self.ready = asyncio.Event()
        self.replies: dict[int, asyncio.Future] = {}
        self.ids = itertools.count(1)
        # Salud del enlace PX4 -> computadora: frecuencia de tópicos clave (ver evaluate_link)
        self.link_cfg: list[dict] = []
        self.link_log: Path | None = None
        self.link: dict = {"overall": "sin_datos", "topics": {}, "events": []}
        self.link_seen_ok: set[str] = set()
        self.link_prev: dict[str, str] = {}
        self.link_last_summary = 0.0

    @property
    def running(self) -> bool:
        return self.proc is not None and self.proc.returncode is None

    async def ensure(self, ros_env: str, topics: list[str], link: list[dict] | None = None,
                     link_log: Path | None = None) -> None:
        link = link or []
        key = (ros_env, tuple(topics), tuple(m["topic"] for m in link))
        if self.key == key and (self.running or time.monotonic() - self.started_at < RESTART_BACKOFF_S):
            self.link_cfg, self.link_log = link, link_log   # mínimos editados en el perfil: sin reiniciar
            return
        await self.stop()
        self.started_at = time.monotonic()
        self.key = key
        self.series = {t: deque(maxlen=2000) for t in topics}
        self.latest, self.types, self.error = {}, {}, None
        self.stderr.clear()
        self.ready = asyncio.Event()
        self.link_cfg, self.link_log = link, link_log
        self.link = {"overall": "sin_datos", "topics": {}, "events": []}
        self.link_seen_ok, self.link_prev = set(), {}
        cmd = f"{ros_env} && exec python3 {shlex.quote(str(BRIDGE))} " + " ".join(map(shlex.quote, topics))
        if link:
            cmd += " --rate-topics " + " ".join(shlex.quote(m["topic"]) for m in link)
        self.proc = await asyncio.create_subprocess_exec(
            "bash", "-c", cmd,
            stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.PIPE,
            start_new_session=True,
        )
        self.tasks = [asyncio.create_task(self._read_stdout(self.proc)),
                      asyncio.create_task(self._read_stderr(self.proc))]

    async def _read_stderr(self, proc: asyncio.subprocess.Process) -> None:
        # se consume siempre: un pipe lleno bloquearía al puente
        assert proc.stderr
        async for raw in proc.stderr:
            self.stderr.append(raw.decode(errors="replace").rstrip())

    async def _read_stdout(self, proc: asyncio.subprocess.Process) -> None:
        assert proc.stdout
        async for raw in proc.stdout:
            try:
                msg = json.loads(raw)
            except ValueError:
                continue
            event, topic = msg.get("event"), msg.get("topic")
            if event == "ready":
                self.ready.set()
            elif event == "reply":
                fut = self.replies.pop(msg.get("id"), None)
                if fut and not fut.done():
                    fut.set_result(msg)
            elif event == "subscribed":
                self.types[topic] = msg["type"]
            elif event == "rates":
                self.evaluate_link(msg["rates"], msg["t"])
            elif topic in self.series:
                self.latest[topic] = msg
                if isinstance(msg["v"], (int, float)) and not isinstance(msg["v"], bool):
                    self.series[topic].append((msg["t"], msg["v"]))
        await proc.wait()
        if proc is self.proc:
            tail = "\n".join(list(self.stderr)[-15:])
            self.error = tail or f"ros_bridge terminó (código {proc.returncode})"
        for fut in self.replies.values():
            if not fut.done():
                fut.set_result({"ok": False, "message": "El puente ROS se detuvo"})
        self.replies.clear()

    async def command(self, cmd: dict, timeout_s: float = 5.0) -> dict | None:
        """Envía un comando al puente; None si el puente no está disponible."""
        if not self.running or not self.proc.stdin:
            return None
        try:
            await asyncio.wait_for(self.ready.wait(), timeout_s)
        except asyncio.TimeoutError:
            return None
        cid = next(self.ids)
        fut = asyncio.get_running_loop().create_future()
        self.replies[cid] = fut
        self.proc.stdin.write((json.dumps({**cmd, "id": cid}) + "\n").encode())
        await self.proc.stdin.drain()
        try:
            return await asyncio.wait_for(fut, timeout_s)
        except asyncio.TimeoutError:
            self.replies.pop(cid, None)
            return {"ok": False, "message": "El puente no respondió a tiempo"}

    async def stop(self) -> None:
        proc, self.proc = self.proc, None
        if proc and proc.returncode is None:
            proc.terminate()
            try:
                await asyncio.wait_for(proc.wait(), 3)
            except asyncio.TimeoutError:
                proc.kill()
        for t in self.tasks:
            t.cancel()
        self.tasks = []

    def evaluate_link(self, rates: dict, t: float) -> None:
        """Clasifica cada tópico: ok, bajo (frecuencia < mínimo o hueco largo), sin_datos.

        Sólo se alarma un tópico que ya estuvo bien alguna vez (antes de conectar PX4 no hay
        alarma). Las transiciones y, mientras dure, un resumen cada 10 s se escriben en
        link_log: queda evidencia aunque nadie tenga la app abierta.
        """
        topics, changes = {}, []
        for cfg in self.link_cfg:
            tp, min_hz = cfg["topic"], float(cfg.get("min_hz", 1.0))
            r = rates.get(tp) or {}
            hz, gap = r.get("hz"), r.get("gap")
            max_gap = max(1.0, 3.0 / min_hz)
            if hz is None or (r.get("n", 0) == 0):
                st = "sin_datos"
            elif hz < min_hz or (gap is not None and gap > max_gap):
                st = "bajo"
            else:
                st = "ok"
                self.link_seen_ok.add(tp)
            if st != "ok" and tp not in self.link_seen_ok:
                st = "sin_datos"          # nunca estuvo bien: PX4 aún no conectado, no es alarma
            elif st == "sin_datos":
                st = "caido"              # estuvo bien y dejó de llegar
            topics[tp] = {"label": cfg.get("label", tp), "hz": hz, "gap": gap, "min_hz": min_hz, "status": st}
            if self.link_prev.get(tp) not in (None, st):
                changes.append(f"{cfg.get('label', tp)}: {self.link_prev[tp]} → {st} ({hz} Hz, hueco {gap} s)")
            self.link_prev[tp] = st
        sts = [v["status"] for v in topics.values()]
        overall = ("caido" if sts and all(x == "caido" for x in sts) else
                   "degradado" if any(x in ("bajo", "caido") for x in sts) else
                   "ok" if sts and all(x == "ok" for x in sts) else "sin_datos")
        stamp = time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(t))
        lines = [f"{stamp} {c}" for c in changes]
        if overall in ("degradado", "caido") and t - self.link_last_summary >= 10:
            self.link_last_summary = t
            lines.append(f"{stamp} [{overall}] " + "; ".join(
                f"{v['label']} {v['hz']} Hz" for v in topics.values()))
        if lines:
            self.link["events"] = (self.link["events"] + lines)[-20:]
            if self.link_log:
                try:
                    self.link_log.parent.mkdir(parents=True, exist_ok=True)
                    with self.link_log.open("a", encoding="utf-8") as f:
                        f.write("\n".join(lines) + "\n")
                except OSError:
                    pass
        self.link.update({"overall": overall, "topics": topics, "t": t})

    def snapshot(self) -> dict:
        now = time.time()
        out = {}
        for topic, buf in self.series.items():
            last = self.latest.get(topic)
            out[topic] = {
                "type": self.types.get(topic),
                "value": last["v"] if last else None,
                "age_s": round(now - last["t"], 2) if last else None,
                "points": [(round(t - now, 2), v) for t, v in buf if now - t <= WINDOW_S],
            }
        link = dict(self.link)
        if link.get("t") and now - link["t"] > 3:   # el puente no reporta: sin información
            link = {**link, "overall": "sin_datos"}
        return {"running": self.running, "error": self.error, "topics": out, "link": link}

"""FlightMode Studio — servidor web.

Uso (desde studio/):  python -m server.app --host 0.0.0.0 --port 8800
"""
from __future__ import annotations

import argparse
import asyncio
import fcntl
import json
import os
import secrets
import shlex
import socket
import struct
import subprocess
import termios
import time
from pathlib import Path

import uvicorn
import yaml
from fastapi import Body, FastAPI, HTTPException, Request, WebSocket, WebSocketDisconnect
from fastapi.responses import FileResponse, JSONResponse
from fastapi.staticfiles import StaticFiles

from . import config, diagnostics, tmux
from . import params as P
from .config import expand, get_profile
from .monitor import Monitor
from .orchestrator import Orchestrator, PortBusy
from .power import PowerMonitor
from .px4logs import Downloader

STATIC = config.STUDIO_DIR / "static"
TOKEN_FILE = Path.home() / ".flightmode_studio_token"

app = FastAPI(title="FlightMode Studio")
orch = Orchestrator()
monitors: dict[str, Monitor] = {}  # uno por perfil
power = PowerMonitor()             # alimentación de la Pi (vcgencmd); independiente de ROS
px4dl = Downloader()               # ULogs de la Pixhawk por MAVLink (USB)


def monitor_for(pid: str) -> Monitor:
    return monitors.setdefault(pid, Monitor())


def load_token() -> str:
    if env := os.environ.get("FLIGHTMODE_TOKEN"):
        return env
    if TOKEN_FILE.exists():
        return TOKEN_FILE.read_text().strip()
    tok = secrets.token_urlsafe(18)
    TOKEN_FILE.write_text(tok)
    TOKEN_FILE.chmod(0o600)
    return tok


TOKEN = load_token()


def _authorized(headers, query) -> bool:
    given = headers.get("x-token") or query.get("token") or ""
    return secrets.compare_digest(given, TOKEN)


@app.middleware("http")
async def auth(request: Request, call_next):
    if request.url.path.startswith("/api/") and not _authorized(request.headers, request.query_params):
        return JSONResponse({"detail": "Token inválido"}, status_code=401)
    return await call_next(request)


def profile_or_404(pid: str) -> dict:
    try:
        return get_profile(pid)
    except KeyError:
        raise HTTPException(404, f"Perfil '{pid}' no existe")
    except ValueError as e:
        raise HTTPException(400, f"profiles.yaml inválido: {e}")


def term_or_404(prof: dict, tid: str) -> dict:
    for t in prof["terminals"]:
        if t["id"] == tid:
            return t
    raise HTTPException(404, f"Terminal '{tid}' no existe")


async def ros_cli(prof: dict, args: str, timeout_s: int = 15) -> dict:
    cmd = f"{prof['vars']['ros_env']} && timeout {timeout_s} {args}"
    proc = await asyncio.create_subprocess_exec(
        "bash", "-c", cmd, stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.STDOUT
    )
    out, _ = await proc.communicate()
    return {"ok": proc.returncode == 0, "code": proc.returncode, "output": out.decode(errors="replace")[-4000:]}


def current_state(prof: dict) -> str | None:
    topic = next((m["topic"] for m in prof["monitors"] if m["id"] == "state"), None)
    snap = monitor_for(prof["id"]).snapshot()["topics"].get(topic) if topic else None
    if snap and snap["value"] is not None and (snap["age_s"] or 99) < 3:
        return str(snap["value"])
    return None


# ---------------------------------------------------------------------------
# Perfiles y terminales


@app.get("/api/profiles")
def list_profiles():
    try:
        profiles = config.load_profiles()
    except ValueError as e:
        raise HTTPException(400, f"profiles.yaml inválido: {e}")
    return [{"id": k, "title": v.get("title", k)} for k, v in profiles.items()]


@app.get("/api/profiles/raw")
def profiles_raw():
    return {"text": config.read_profiles_raw(), "path": str(config.PROFILES_FILE)}


@app.put("/api/profiles/raw")
def profiles_raw_put(body: dict = Body(...)):
    try:
        config.write_profiles_raw(body["text"])
    except (ValueError, yaml.YAMLError) as e:
        raise HTTPException(400, str(e))
    return {"ok": True}


@app.get("/api/profile/{pid}")
def profile(pid: str):
    prof = profile_or_404(pid)
    return {k: prof[k] for k in ("id", "title", "vars", "terminals", "monitors", "link", "checklist") if k in prof}


async def _sync_monitor(prof: dict, terms: list[dict]) -> None:
    """El puente ROS vive mientras alguna terminal del perfil esté activa."""
    mon = monitor_for(prof["id"])
    if any(t["status"] not in ("stopped", "waiting") for t in terms):
        link_log = expand(prof["vars"].get("records_dir", "~/flightmode_ensayos")) / "logs" / (
            time.strftime("%Y%m%d") + "_enlace.log")
        await mon.ensure(prof["vars"]["ros_env"], [m["topic"] for m in prof["monitors"]],
                         prof.get("link") or [], link_log)
    elif mon.running:
        await mon.stop()


@app.get("/api/status/{pid}")
async def status(pid: str):
    prof = profile_or_404(pid)
    terms = await asyncio.to_thread(orch.profile_status, pid)
    await _sync_monitor(prof, terms)
    return {"terminals": terms, "monitor": monitor_for(pid).snapshot(), "state": current_state(prof),
            "power": power.snapshot() if prof.get("power") else {"available": False},
            "bench": diagnostics.bench_state(prof["vars"])}


async def _monitor_supervisor() -> None:
    """Mantiene el monitor (telemetría y salud del enlace) aunque nadie tenga la app abierta:
    en vuelo, el registro de enlace no debe depender de un navegador conectado."""
    while True:
        try:
            data = config.load_profiles()
            for pid in data:
                prof = get_profile(pid)
                terms = await asyncio.to_thread(orch.profile_status, pid)
                await _sync_monitor(prof, terms)
        except Exception:  # noqa: BLE001 - nunca detener el supervisor
            pass
        await asyncio.sleep(3)


def _power_log_path() -> Path | None:
    """Registro de energía en records_dir del primer perfil con `power: true`."""
    try:
        for pid in config.load_profiles():
            prof = get_profile(pid)
            if prof.get("power"):
                return expand(prof["vars"].get("records_dir", "~/flightmode_ensayos")) / "logs" / (
                    time.strftime("%Y%m%d") + "_energia.log")
    except Exception:  # noqa: BLE001
        pass
    return None


async def _power_supervisor() -> None:
    """Bajo voltaje / throttling de la Pi cada 2 s, con o sin navegador (como el enlace)."""
    if not power.available:
        return
    power.log_path = _power_log_path()
    await power.boot_history()
    while True:
        try:
            power.log_path = _power_log_path()   # cambia de archivo a medianoche
            await power.sample()
        except Exception:  # noqa: BLE001 - nunca detener el supervisor
            pass
        await asyncio.sleep(2)


@app.on_event("startup")
async def _start_supervisor() -> None:
    asyncio.create_task(_monitor_supervisor())
    asyncio.create_task(_power_supervisor())


# ---------------------------------------------------------------------------
# Modo banco y hora del sistema


@app.get("/api/bench/{pid}")
def bench_get(pid: str):
    return diagnostics.bench_state(profile_or_404(pid)["vars"])


@app.put("/api/bench/{pid}")
def bench_put(pid: str, body: dict = Body(...)):
    return diagnostics.set_bench(profile_or_404(pid)["vars"], bool(body.get("active")))


@app.get("/api/time")
def time_get():
    return {"epoch_ms": round(time.time() * 1000), "local": time.strftime("%Y-%m-%d %H:%M:%S %Z")}


@app.post("/api/time")
async def time_set(body: dict = Body(...)):
    """Pone la hora de la Pi con la del navegador (la Pi 5 no tiene RTC con batería ni NTP en campo).

    Requiere una regla de sudoers sólo para `date -s` (studio/tools/permitir_hora.sh, una vez)."""
    try:
        target = float(body["epoch_ms"]) / 1000.0
    except (KeyError, TypeError, ValueError):
        raise HTTPException(400, "epoch_ms requerido")
    before = time.time() - target
    if abs(before) < 2.0:
        return {"ok": True, "changed": False, "offset_s": round(before, 1)}
    proc = await asyncio.create_subprocess_exec(
        "sudo", "-n", "/usr/bin/date", "-s", f"@{target:.3f}",
        stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.STDOUT)
    out, _ = await proc.communicate()
    if proc.returncode != 0:
        raise HTTPException(403, "No se pudo cambiar la hora (sudo pide contraseña). Ejecutar una vez en la Pi: "
                                 "sudo bash ~/App_FlightMode/studio/tools/permitir_hora.sh  — detalle: "
                                 + out.decode(errors="replace").strip()[-200:])
    return {"ok": True, "changed": True, "offset_s": round(before, 1), "now": time.strftime("%Y-%m-%d %H:%M:%S %Z")}


@app.post("/api/profile/{pid}/start")
async def profile_start(pid: str):
    profile_or_404(pid)
    await orch.start_profile(pid)
    return {"ok": True}


@app.post("/api/profile/{pid}/stop")
async def profile_stop(pid: str):
    profile_or_404(pid)
    await orch.stop_profile(pid)
    await monitor_for(pid).stop()
    return {"ok": True}


@app.post("/api/term/{pid}/{tid}/{action}")
async def term_action(pid: str, tid: str, action: str):
    prof = profile_or_404(pid)
    term = term_or_404(prof, tid)
    try:
        if action == "start":
            await asyncio.to_thread(orch.start_terminal, prof, term)
        elif action == "stop":
            await orch.stop_terminal(term)
        elif action == "restart":
            await orch.stop_terminal(term)
            await asyncio.to_thread(orch.start_terminal, prof, term)
        elif action == "interrupt":
            await asyncio.to_thread(tmux.interrupt, term["session"])
        elif action == "force_ready":
            orch.force_ready(term)
        else:
            raise HTTPException(400, f"Acción desconocida '{action}'")
    except PortBusy as e:      # otro proceso tiene el UART (p. ej. un agente lanzado a mano)
        raise HTTPException(409, str(e))
    except RuntimeError as e:  # tmux no pudo crear la sesión
        raise HTTPException(500, f"tmux: {e}")
    return {"ok": True}


@app.websocket("/ws/term/{session}")
async def term_ws(ws: WebSocket, session: str):
    if not _authorized(ws.headers, ws.query_params):
        await ws.close(code=4401)
        return
    if not session.startswith("fm_") or not tmux.exists(session):
        await ws.close(code=4404)
        return
    await ws.accept()
    master, slave = os.openpty()
    proc = subprocess.Popen(
        tmux.attach_argv(session),
        stdin=slave, stdout=slave, stderr=slave,
        env={**os.environ, "TERM": "xterm-256color"},
        start_new_session=True,
        preexec_fn=lambda: fcntl.ioctl(0, termios.TIOCSCTTY, 0),
        close_fds=True,
    )
    os.close(slave)
    loop = asyncio.get_running_loop()
    queue: asyncio.Queue[bytes] = asyncio.Queue()

    def on_readable():
        try:
            data = os.read(master, 65536)
        except OSError:
            data = b""
        queue.put_nowait(data)
        if not data:
            loop.remove_reader(master)

    loop.add_reader(master, on_readable)

    async def pump():
        while (data := await queue.get()):
            await ws.send_bytes(data)
        await ws.close()

    pump_task = asyncio.create_task(pump())
    try:
        while True:
            msg = json.loads(await ws.receive_text())
            if msg.get("t") == "i":
                os.write(master, msg["d"].encode())
            elif msg.get("t") == "r":
                rows, cols = max(int(msg["r"]), 2), max(int(msg["c"]), 2)
                fcntl.ioctl(master, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))
    except (WebSocketDisconnect, RuntimeError, OSError, ValueError):
        pass
    finally:
        loop.remove_reader(master)
        pump_task.cancel()
        proc.terminate()  # sólo cierra el cliente attach; la sesión tmux sigue viva
        try:
            await asyncio.to_thread(proc.wait, 3)
        except subprocess.TimeoutExpired:
            proc.kill()
        os.close(master)


# ---------------------------------------------------------------------------
# Diagnóstico


@app.get("/api/diagnostics/{pid}")
async def diag(pid: str):
    prof = profile_or_404(pid)
    results = await asyncio.to_thread(diagnostics.run, prof)
    # checks que necesitan el grafo ROS en vivo (los resuelve el puente rclpy)
    for r in results:
        if r["id"] == "topics":
            r.update(await topics_check(prof))
    return results


async def topics_check(prof: dict) -> dict:
    """Suscripciones del nodo sin publicador (p. ej. nombre sin sufijo _v1 en PX4 v1.16+)."""
    node = prof["vars"]["node"]
    reply = await monitor_for(prof["id"]).command({"cmd": "graph", "node": node}, 8.0)
    if reply is None:
        return {"status": "warn", "detail": "Inicia el perfil (nodo en ejecución) para comprobar los tópicos en vivo.", "hint": None}
    if not reply.get("ok"):
        return {"status": "warn", "detail": reply.get("message", "Sin respuesta"), "hint": None}
    subs = reply["subscriptions"]
    dead = [x for x in subs if x["publishers"] == 0]
    if not dead:
        return {"status": "ok", "detail": f"Las {len(subs)} suscripciones de {node} tienen publicador.", "hint": None}
    parts, fixes = [], []
    for x in dead:
        alt = f" → PX4 publica {', '.join(x['alternatives'])}" if x["alternatives"] else ""
        parts.append(f"{x['topic']} (0 publicadores{alt})")
        fixes += [f"{x['topic']} → {a}" for a in x["alternatives"]]
    critical = any(x["topic"].startswith("/fmu/out/") for x in dead)
    # /fmu/out sin publicador y sin variante versionada: PX4 no lo publica por DDS
    not_bridged = [x["topic"] for x in dead if x["topic"].startswith("/fmu/out/") and not x["alternatives"]]
    hints = []
    if fixes:
        hints.append("Usar el nombre versionado: " + "; ".join(fixes) +
                     "  (px4_ros2::getMessageNameVersion<T>() lo añade automáticamente)")
    if not_bridged:
        hints.append("El firmware no publica " + ", ".join(t.rsplit("/", 1)[-1] for t in not_bridged) +
                     ": agregarlo(s) en publications: de src/modules/uxrce_dds_client/dds_topics.yaml"
                     " y recompilar/flashear PX4 (ver check 'Tópicos publicados por el firmware')")
    hint = "  |  ".join(hints) or \
        "Verificar que el publicador esté corriendo y el nombre del tópico (ros2 topic list)."
    return {"status": "fail" if critical else "warn",
            "detail": f"{len(dead)} de {len(subs)} suscripciones sin publicador: " + "; ".join(parts),
            "hint": hint}


# ---------------------------------------------------------------------------
# Parámetros / diseñador


def _params_context(prof: dict):
    v = prof["vars"]
    path = expand(v["params_file"])
    info = P.load_file(path)
    schema = P.load_schema(v.get("schema", ""))
    source = P.scan_source(P.package_dir(v))
    return path, info, schema, source, P.fields(schema, source, info["values"])


@app.get("/api/params/{pid}")
def params_get(pid: str):
    prof = profile_or_404(pid)
    path, info, schema, source, flds = _params_context(prof)
    return {
        "file": str(path), **info,
        "groups": schema["groups"], "fields": flds,
        "source_dir": str(P.package_dir(prof["vars"])), "source_count": len(source),
    }


@app.put("/api/params/{pid}")
def params_put(pid: str, body: dict = Body(...)):
    prof = profile_or_404(pid)
    path, info, _, _, flds = _params_context(prof)
    typed, errors, warnings = P.validate(body.get("values") or {}, flds)
    if errors:
        raise HTTPException(400, "; ".join(errors))
    try:
        bak_dir = expand(prof["vars"].get("records_dir", "~/flightmode_ensayos")) / "backups"
        result = P.save_file(path, typed, bak_dir)
    except ValueError as e:
        raise HTTPException(400, str(e))
    return {"ok": True, "warnings": warnings, **result}


@app.post("/api/params/{pid}/push")
async def params_push(pid: str, body: dict = Body(...)):
    """ros2 param set en el nodo vivo. Este nodo relee parámetros en onActivate()."""
    prof = profile_or_404(pid)
    _, _, _, _, flds = _params_context(prof)
    typed, errors, _ = P.validate(body.get("values") or {}, flds)
    if errors:
        raise HTTPException(400, "; ".join(errors))
    state = current_state(prof)
    if state and state not in ("INACTIVE", "COMPLETE"):
        raise HTTPException(409, f"El ensayo está en {state}: los parámetros deben permanecer congelados.")
    node = prof["vars"]["node"]
    results = []
    for name, value in typed.items():
        r = await ros_cli(prof, f"ros2 param set {node} {name} {shlex.quote(P.yaml_scalar(value))}")
        results.append({"name": name, **r})
    return {"ok": all(r["ok"] for r in results), "results": results, "state": state}


# ---------------------------------------------------------------------------
# Servicios del nodo


@app.post("/api/ros/{pid}/{service}")
async def ros_service(pid: str, service: str):
    if service not in ("abort", "trigger"):
        raise HTTPException(400, "Servicio no permitido")
    prof = profile_or_404(pid)
    srv = f"{prof['vars']['node']}/{service}"
    t0 = time.monotonic()
    # vía rápida: cliente ya descubierto en el puente rclpy (ms); respaldo: CLI ros2 (s)
    reply = await monitor_for(pid).command({"cmd": "trigger", "service": srv, "timeout": 3}, 4.0)
    if reply is not None and reply.get("ok"):
        return {"ok": True, "via": "puente", "output": reply.get("message", ""),
                "elapsed_ms": round(1000 * (time.monotonic() - t0))}
    r = await ros_cli(prof, f"ros2 service call {srv} std_srvs/srv/Trigger '{{}}'", 10)
    r["via"] = "cli"
    r["elapsed_ms"] = round(1000 * (time.monotonic() - t0))
    if reply is not None:
        r["output"] = f"[puente] {reply.get('message')}\n" + r["output"]
    return r


# ---------------------------------------------------------------------------
# Registro de ensayos


def _records_root(prof: dict) -> Path:
    root = expand(prof["vars"].get("records_dir", "~/flightmode_ensayos"))
    root.mkdir(parents=True, exist_ok=True)
    return root


@app.post("/api/ensayo/{pid}")
def ensayo(pid: str, body: dict = Body(...)):
    return {"ok": True, "dir": str(_new_ensayo(profile_or_404(pid), body))}


def _new_ensayo(prof: dict, body: dict) -> Path:
    pid = prof["id"]
    root = _records_root(prof)
    n = 1 + max([int(p.name.split("_")[1]) for p in root.glob("ensayo_[0-9]*") if p.name.split("_")[1].isdigit()] or [0])
    d = root / f"ensayo_{n:03d}"
    for sub in ("csv", "figures", "analysis"):
        (d / sub).mkdir(parents=True, exist_ok=True)
    path, info, *_ = _params_context(prof)
    if path.exists():
        (d / path.name).write_bytes(path.read_bytes())
    checklist = body.get("checklist") or {}
    # La Pi en campo no tiene hora fiable (sin RTC con batería ni NTP): se guarda también la del
    # navegador (teléfono/laptop) y el desfase, para fechar el ensayo aunque el reloj de la Pi esté mal.
    clock = []
    try:
        b_ms = float(body["browser_epoch_ms"])
        off = time.time() - b_ms / 1000.0
        clock = [f"fecha_navegador: {body.get('browser_time') or time.strftime('%Y-%m-%d %H:%M:%S', time.localtime(b_ms / 1000))}",
                 f"desfase_reloj_pi_s: {off:+.1f}" + ("  (reloj de la Pi desfasado: usar fecha_navegador)" if abs(off) > 60 else "")]
    except (KeyError, TypeError, ValueError):
        pass
    lines = [
        f"ensayo: {d.name}",
        f"fecha: {time.strftime('%Y-%m-%d %H:%M:%S %Z')}",
        *clock,
        f"host: {socket.gethostname()}",
        f"perfil: {pid} ({prof.get('title', '')})",
        f"estado_nodo: {current_state(prof) or 'desconocido'}",
        f"archivo_parametros: {path}",
        "",
        "notas:",
        *[f"  {line}" for line in (body.get("notes") or "").splitlines()],
        "",
        "checklist:",
        *[f"  [{'x' if checklist.get(item) else ' '}] {item}" for item in prof["checklist"]],
        "",
        "parametros:",
        *[f"  {k}: {P.yaml_scalar(v)}" for k, v in info["values"].items()],
    ]
    (d / "metadata.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    return d


# ---------------------------------------------------------------------------
# Datos: ULog → ensayo procesado (CSV, figuras, summary.json) → ZIP

_process_lock = asyncio.Lock()  # un procesamiento a la vez (memoria y CPU de la Pi)


def _ulog_tools():
    try:
        from . import ulog_tools
        return ulog_tools
    except ImportError as e:  # numpy/matplotlib/pyulog sin instalar
        raise HTTPException(500, f"Falta una dependencia de procesamiento ({e.name}); reinstalar con ./run.sh")


def _ulog_root(prof: dict) -> Path:
    v = prof["vars"]
    default = f"{v.get('records_dir', '~/flightmode_ensayos')}/ulog_inbox"
    root = expand(v.get("ulog_dir") or default)
    return root


def _inside(root: Path, rel: str) -> Path:
    """Ruta relativa resuelta dentro de root (rechaza '..' y rutas absolutas)."""
    p = (root / rel).resolve()
    if not p.is_relative_to(root.resolve()):
        raise HTTPException(400, "Ruta fuera de la carpeta permitida")
    return p


def _ensayo_or_404(prof: dict, name: str) -> Path:
    if not name.startswith("ensayo_") or "/" in name or "\\" in name:
        raise HTTPException(400, "Nombre de ensayo inválido")
    d = _records_root(prof) / name
    if not d.is_dir():
        raise HTTPException(404, f"Ensayo '{name}' no existe")
    return d


@app.get("/api/ulogs/{pid}")
def ulogs_list(pid: str):
    prof = profile_or_404(pid)
    root = _ulog_root(prof)
    items = _ulog_tools().list_ulogs(root)[:200]
    tdir = root / "triage"
    for it in items:
        j = tdir / (Path(it["name"]).stem + ".json")
        if j.exists():
            try:
                t = json.loads(j.read_text(encoding="utf-8"))
                it["triage"] = {"veredicto": t.get("veredicto"), "alertas": len(t.get("alertas") or [])}
            except (OSError, ValueError):
                pass
    return {"dir": str(root), "exists": root.is_dir(), "ulogs": items}


# ---- revisión rápida del vuelo (triage) ------------------------------------
_triage_lock = asyncio.Lock()


def _run_triage(prof: dict, src: Path) -> dict:
    from . import triage as TR
    return TR.triage(src, _ulog_root(prof) / "triage")


@app.post("/api/ulogs/{pid}/triage")
async def ulogs_triage(pid: str, body: dict = Body(...)):
    prof = profile_or_404(pid)
    src = _inside(_ulog_root(prof), body.get("ulog") or "")
    if not src.is_file() or src.suffix != ".ulg":
        raise HTTPException(404, "ULog no encontrado")
    if _triage_lock.locked() or _process_lock.locked():
        raise HTTPException(409, "Ya hay un ULog en proceso; espera a que termine")
    async with _triage_lock:
        try:
            return await asyncio.to_thread(_run_triage, prof, src)
        except Exception as e:  # noqa: BLE001 - ULog truncado, tópicos ausentes…
            raise HTTPException(500, f"Error revisando {src.name}: {type(e).__name__}: {e}")


@app.get("/api/ulogs/{pid}/triage/{name}")
def ulogs_triage_file(pid: str, name: str):
    prof = profile_or_404(pid)
    p = _inside(_ulog_root(prof) / "triage", name)
    if not p.is_file() or p.suffix not in (".json", ".png"):
        raise HTTPException(404, "Revisión no encontrada")
    return FileResponse(p)


# ---- ULogs directamente de la Pixhawk (MAVLink por USB) --------------------
@app.get("/api/px4logs/{pid}")
def px4logs_state(pid: str):
    profile_or_404(pid)
    return px4dl.state


@app.post("/api/px4logs/{pid}/list")
def px4logs_list(pid: str):
    prof = profile_or_404(pid)
    try:
        px4dl.start_list(prof["vars"].get("mavlink_dev"))
    except RuntimeError as e:
        raise HTTPException(409, str(e))
    return {"ok": True}


@app.post("/api/px4logs/{pid}/download")
def px4logs_download(pid: str, body: dict = Body(...)):
    prof = profile_or_404(pid)
    ids = [int(x) for x in body.get("ids") or []]
    if not ids:
        raise HTTPException(400, "ids requerido")
    out = _ulog_root(prof) / "pixhawk"

    def after(path: Path) -> None:   # revisión automática de cada log descargado
        try:
            _run_triage(prof, path)
        except Exception:  # noqa: BLE001 - la descarga ya quedó guardada
            pass
    try:
        px4dl.start_download(prof["vars"].get("mavlink_dev"), ids, out, after if body.get("triage", True) else None)
    except RuntimeError as e:
        raise HTTPException(409, str(e))
    return {"ok": True, "dir": str(out)}


@app.post("/api/ulogs/{pid}/upload")
async def ulogs_upload(pid: str, request: Request, name: str):
    """Cuerpo = bytes del .ulg (sin multipart). Se guarda en <ulog_dir>/subidos/."""
    prof = profile_or_404(pid)
    safe = "".join(c for c in Path(name).name if c.isalnum() or c in "._-") or "subido.ulg"
    if not safe.lower().endswith(".ulg"):
        raise HTTPException(400, "Sólo archivos .ulg")
    dest_dir = _ulog_root(prof) / "subidos"
    dest_dir.mkdir(parents=True, exist_ok=True)
    dest = dest_dir / safe
    tmp = dest.with_suffix(".part")
    size = 0
    with tmp.open("wb") as f:
        async for chunk in request.stream():
            size += len(chunk)
            if size > 4_000_000_000:
                f.close(); tmp.unlink(missing_ok=True)
                raise HTTPException(413, "ULog mayor a 4 GB")
            f.write(chunk)
    with tmp.open("rb") as f:
        if f.read(7) != b"ULog\x01\x12\x35":
            tmp.unlink(missing_ok=True)
            raise HTTPException(400, "El archivo no es un ULog de PX4 (cabecera inválida)")
    tmp.replace(dest)
    return {"ok": True, "name": str(dest.relative_to(_ulog_root(prof))), "size_mb": round(size / 1e6, 1)}


@app.post("/api/ulogs/{pid}/process")
async def ulogs_process(pid: str, body: dict = Body(...)):
    """body: {ulog: ruta relativa a ulog_dir, ensayo?: ensayo_NNN existente, notes?, checklist?}"""
    prof = profile_or_404(pid)
    U = _ulog_tools()
    src = _inside(_ulog_root(prof), body.get("ulog") or "")
    if not src.is_file() or src.suffix != ".ulg":
        raise HTTPException(404, "ULog no encontrado")
    if _process_lock.locked():
        raise HTTPException(409, "Ya hay un ULog en proceso; espera a que termine")
    async with _process_lock:
        d = _ensayo_or_404(prof, body["ensayo"]) if body.get("ensayo") else _new_ensayo(prof, body)
        # Parámetros: los del YAML copiado al registrar el ensayo (los del vuelo), si existen
        path, info, *_ = _params_context(prof)
        values = P.load_file(d / path.name)["values"] if (d / path.name).exists() else info["values"]
        t0 = time.time()
        try:
            summary = await asyncio.to_thread(U.process, src, d, values, {"perfil": pid, "ensayo": d.name})
            zpath = await asyncio.to_thread(U.make_zip, d)
        except Exception as e:  # ULog truncado, tópicos ausentes…
            raise HTTPException(500, f"Error procesando {src.name}: {type(e).__name__}: {e}")
    return {"ok": True, "ensayo": d.name, "segundos": round(time.time() - t0, 1),
            "doublets": len(summary["doublets"]), "avisos": summary["avisos"],
            "zip_mb": round(zpath.stat().st_size / 1e6, 1)}


@app.get("/api/ensayos/{pid}")
def ensayos_list(pid: str):
    prof = profile_or_404(pid)
    out = []
    for d in sorted(_records_root(prof).glob("ensayo_[0-9]*"), reverse=True):
        if not d.is_dir():
            continue
        item = {"name": d.name, "mtime": time.strftime("%Y-%m-%d %H:%M", time.localtime(d.stat().st_mtime)),
                "figures": sorted(p.name for p in (d / "figures").glob("*.png")), "summary": None, "zip_mb": None}
        sj = d / "analysis" / "summary.json"
        if sj.exists():
            try:
                s = json.loads(sj.read_text(encoding="utf-8"))
                item["summary"] = {k: s.get(k) for k in ("ulog", "procesado", "duracion_log_s", "superficie",
                                                         "ventanas_steptest_s", "doublets", "avisos", "SDLOG_PROFILE")}
            except (OSError, ValueError):
                pass
        z = d.parent / f"{d.name}.zip"
        if z.exists():
            item["zip_mb"] = round(z.stat().st_size / 1e6, 1)
        out.append(item)
    return {"dir": str(_records_root(prof)), "ensayos": out[:100]}


@app.get("/api/ensayos/{pid}/{name}/zip")
async def ensayo_zip(pid: str, name: str):
    prof = profile_or_404(pid)
    d = _ensayo_or_404(prof, name)
    z = d.parent / f"{name}.zip"
    newest = max((p.stat().st_mtime for p in d.rglob("*") if p.is_file()), default=0)
    if not z.exists() or z.stat().st_mtime < newest:  # notas/figuras cambiadas después del ZIP
        z = await asyncio.to_thread(_ulog_tools().make_zip, d)
    return FileResponse(z, media_type="application/zip", filename=z.name)


@app.get("/api/ensayos/{pid}/{name}/file/{rel:path}")
def ensayo_file(pid: str, name: str, rel: str):
    d = _ensayo_or_404(profile_or_404(pid), name)
    p = _inside(d, rel)
    if not p.is_file():
        raise HTTPException(404, "Archivo no encontrado")
    return FileResponse(p)


# ---------------------------------------------------------------------------

app.mount("/static", StaticFiles(directory=STATIC), name="static")


@app.get("/")
def index():
    return FileResponse(STATIC / "index.html")


def main():
    ap = argparse.ArgumentParser(description="FlightMode Studio")
    ap.add_argument("--host", default="127.0.0.1", help="0.0.0.0 para acceder desde la laptop por red")
    ap.add_argument("--port", type=int, default=8800)
    args = ap.parse_args()
    shown = args.host if args.host not in ("0.0.0.0", "::") else socket.gethostname()
    print(f"\n  FlightMode Studio → http://{shown}:{args.port}/?token={TOKEN}\n", flush=True)
    uvicorn.run(app, host=args.host, port=args.port, log_level="warning")


if __name__ == "__main__":
    main()

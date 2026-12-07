"""Lista y descarga ULogs de la Pixhawk por MAVLink (LOG_REQUEST_LIST / LOG_REQUEST_DATA).

En la Pi: cable USB Pixhawk → Pi (aparece como /dev/ttyACM0 o /dev/serial/by-id/...PX4...).
El enlace TELEM2 del agente DDS no transporta MAVLink, por eso hace falta el USB.
En la PC (QGroundControl CERRADO, porque bloquea el puerto):
    python -m server.px4logs list COM3
    python -m server.px4logs get COM3 <carpeta> --last 3      (o --ids 228,229)
Velocidad típica por USB: ~250 kB/s (un vuelo de 40 MB ≈ 3 min).
"""
from __future__ import annotations

import datetime as _dt
import glob
import threading
import time
from pathlib import Path

CHUNK = 90  # bytes por LOG_DATA


def find_device(dev: str | None = None) -> str | None:
    if dev and dev != "auto":
        return dev
    for pat in ("/dev/serial/by-id/*PX4*", "/dev/serial/by-id/*Holybro*", "/dev/serial/by-id/*Pixhawk*",
                "/dev/ttyACM*"):
        hits = sorted(glob.glob(pat))
        if hits:
            return hits[0]
    return None


def _connect(dev: str):
    try:
        from pymavlink import mavutil
    except ImportError:
        raise RuntimeError("Falta pymavlink en la Pi: conéctala a internet (modo de red 'auto') y reinicia la app "
                           "(run.sh lo instala), o: pip install pymavlink") from None
    m = mavutil.mavlink_connection(dev, baud=115200, source_system=254, source_component=190)
    if m.wait_heartbeat(timeout=8) is None:
        m.close()
        raise RuntimeError(f"Sin heartbeat de PX4 en {dev} (¿USB conectado? ¿otro programa usa el puerto?)")
    return m


def _utc(ts: int) -> str:
    return _dt.datetime.fromtimestamp(ts, _dt.timezone.utc).strftime("%Y-%m-%d-%H-%M-%S") if ts > 1e9 else "sin-fecha"


def list_logs(m) -> list[dict]:
    m.mav.log_request_list_send(m.target_system, m.target_component, 0, 0xFFFF)
    entries, last = {}, time.time()
    while time.time() - last < 4:
        msg = m.recv_match(type="LOG_ENTRY", blocking=True, timeout=1)
        if msg is None:
            if entries:
                break
            continue
        if msg.num_logs == 0:
            break
        entries[msg.id] = {"id": msg.id, "size_mb": round(msg.size / 1e6, 1), "size": msg.size,
                           "fecha_utc": _utc(msg.time_utc)}
        last = time.time()
        if len(entries) >= msg.num_logs:
            break
    return [entries[k] for k in sorted(entries)]


def download_one(m, entry: dict, out_dir: Path, progress=None) -> Path:
    size, lid = entry["size"], entry["id"]
    buf = bytearray(size)
    got = [False] * ((size + CHUNK - 1) // CHUNK)
    t_start, stalls = time.time(), 0
    while not all(got):
        k0 = got.index(False)
        k1 = k0
        while k1 + 1 < len(got) and not got[k1 + 1]:
            k1 += 1
        m.mav.log_request_data_send(m.target_system, m.target_component, lid, k0 * CHUNK, (k1 - k0 + 1) * CHUNK)
        idle, advanced = time.time(), False
        while time.time() - idle < 1.0:
            d = m.recv_match(type="LOG_DATA", blocking=True, timeout=0.5)
            if d is None or d.id != lid:
                continue
            k = d.ofs // CHUNK
            if k < len(got) and not got[k]:
                buf[d.ofs:d.ofs + d.count] = bytes(d.data[:d.count])
                got[k] = True
                advanced = True
            idle = time.time()
            if k >= k1:
                break
        stalls = 0 if advanced else stalls + 1
        if stalls > 20:
            raise RuntimeError(f"La Pixhawk dejó de enviar el log {lid}")
        if progress:
            done = sum(got)
            progress(lid, done / len(got), done * CHUNK / max(time.time() - t_start, 1e-3))
    out_dir.mkdir(parents=True, exist_ok=True)
    path = out_dir / f"log_{lid}_{entry['fecha_utc']}.ulg"
    tmp = path.with_suffix(".part")
    tmp.write_bytes(buf)
    tmp.replace(path)
    return path


class Downloader:
    """Una operación a la vez en segundo plano; la interfaz consulta `state`."""

    def __init__(self) -> None:
        self.lock = threading.Lock()
        self.state: dict = {"busy": False, "action": None, "dev": None, "logs": [], "progress": None,
                            "saved": [], "error": None, "t": None}

    def _start(self, action: str, fn) -> None:
        with self.lock:
            if self.state["busy"]:
                raise RuntimeError("Ya hay una operación con la Pixhawk en curso")
            self.state.update(busy=True, action=action, error=None, progress=None)

        def run():
            try:
                fn()
            except Exception as e:  # noqa: BLE001 - se informa a la interfaz
                self.state["error"] = f"{type(e).__name__}: {e}"
            finally:
                self.state.update(busy=False, t=time.time())
        threading.Thread(target=run, daemon=True).start()

    def start_list(self, dev: str | None) -> None:
        def fn():
            d = find_device(dev)
            if not d:
                raise RuntimeError("No encontré la Pixhawk por USB (/dev/ttyACM*). Conecta el cable USB a la Pi.")
            self.state["dev"] = d
            m = _connect(d)
            try:
                self.state["logs"] = list_logs(m)
            finally:
                m.close()
        self._start("listar", fn)

    def start_download(self, dev: str | None, ids: list[int], out_dir: Path, after=None) -> None:
        def fn():
            d = find_device(dev)
            if not d:
                raise RuntimeError("No encontré la Pixhawk por USB (/dev/ttyACM*)")
            self.state["dev"] = d
            m = _connect(d)
            try:
                entries = {e["id"]: e for e in list_logs(m)}
                for lid in ids:
                    if lid not in entries:
                        raise RuntimeError(f"La Pixhawk no tiene el log {lid}")
                    p = download_one(m, entries[lid], out_dir, self._progress)
                    self.state["saved"] = (self.state["saved"] + [p.name])[-20:]
                    if after:
                        after(p)
                m.mav.log_request_end_send(m.target_system, m.target_component)
            finally:
                m.close()
        self._start("descargar", fn)

    def _progress(self, lid: int, frac: float, bps: float) -> None:
        self.state["progress"] = {"id": lid, "pct": round(100 * frac, 1), "kB_s": round(bps / 1e3)}


if __name__ == "__main__":
    import argparse
    ap = argparse.ArgumentParser(description="ULogs de la Pixhawk por MAVLink (cerrar QGroundControl antes)")
    ap.add_argument("accion", choices=["list", "get"])
    ap.add_argument("dev", help="COM3, /dev/ttyACM0 o auto")
    ap.add_argument("out", nargs="?", default=".")
    ap.add_argument("--last", type=int, default=1)
    ap.add_argument("--ids", default="")
    a = ap.parse_args()
    dev = find_device(a.dev)
    mav = _connect(dev)
    logs = list_logs(mav)
    if a.accion == "list":
        for e in logs:
            print(f"id {e['id']:4d}  {e['size_mb']:7.1f} MB  {e['fecha_utc']} UTC")
    else:
        want = [int(x) for x in a.ids.split(",") if x] or [e["id"] for e in logs[-a.last:]]
        by_id = {e["id"]: e for e in logs}
        for lid in want:
            p = download_one(mav, by_id[lid], Path(a.out),
                             lambda i, f, b: print(f"\r  log {i}: {100 * f:5.1f} %  {b / 1e3:.0f} kB/s", end="", flush=True))
            print(f"\n  guardado {p}")
    mav.close()

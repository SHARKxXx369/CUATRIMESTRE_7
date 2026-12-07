"""Alimentación de la Raspberry Pi: bajo voltaje y limitación (vcgencmd), sin depender de ROS.

Una Pi con la entrada de 5 V al límite se reinicia sola (brownout) o baja la frecuencia sin
avisar; en campo nadie lo nota hasta que el nodo desaparece en vuelo. El supervisor del
servidor muestrea cada 2 s, expone el estado a la interfaz y deja evidencia en
<records_dir>/logs/<fecha>_energia.log aunque no haya navegador conectado.
"""
from __future__ import annotations

import asyncio
import re
import shutil
import time
from pathlib import Path

# bits de `vcgencmd get_throttled`
NOW_BITS = {0: "bajo voltaje", 1: "frecuencia limitada", 2: "CPU limitada (throttling)", 3: "límite térmico"}
PAST_BITS = {16: "bajo voltaje", 17: "frecuencia limitada", 18: "throttling", 19: "límite térmico"}
EXT5V_MARGIN_V = 4.85   # la Pi 5 marca bajo voltaje bajo ~4.63 V; por debajo de esto queda poco margen
SUMMARY_EVERY_S = 10.0


async def _run(*args: str, timeout_s: float = 3.0) -> str | None:
    try:
        proc = await asyncio.create_subprocess_exec(*args, stdout=asyncio.subprocess.PIPE,
                                                    stderr=asyncio.subprocess.DEVNULL)
        out, _ = await asyncio.wait_for(proc.communicate(), timeout_s)
        return out.decode(errors="replace") if proc.returncode == 0 else None
    except (OSError, asyncio.TimeoutError):
        return None


class PowerMonitor:
    def __init__(self) -> None:
        self.available = shutil.which("vcgencmd") is not None
        self.log_path: Path | None = None
        self.state: dict = {"available": self.available, "status": "sin_datos"}
        self.events: list[str] = []
        self.prev_status: str | None = None
        self.last_summary = 0.0
        self.boot_note: str | None = None

    async def boot_history(self) -> None:
        """Avisos de bajo voltaje del arranque anterior (un reinicio por brownout los deja ahí)."""
        out = await _run("journalctl", "-b", "-1", "-k", "--no-pager", "-q", timeout_s=8.0)
        if out is None:
            return
        n = out.count("Undervoltage detected")
        if n:
            self.boot_note = f"El arranque anterior registró {n} aviso(s) de bajo voltaje (¿reinicio por alimentación?)"
            self._log([self.boot_note])

    async def sample(self) -> dict:
        if not self.available:
            return self.state
        thr = await _run("vcgencmd", "get_throttled")
        volt = await _run("vcgencmd", "pmic_read_adc", "EXT5V_V")   # sólo Pi 5
        temp = await _run("vcgencmd", "measure_temp")
        bits = None
        if thr and (m := re.search(r"0x([0-9a-fA-F]+)", thr)):
            bits = int(m.group(1), 16)
        v5 = float(m.group(1)) if volt and (m := re.search(r"=\s*([\d.]+)V", volt)) else None
        tc = float(m.group(1)) if temp and (m := re.search(r"=([\d.]+)", temp)) else None
        now = [txt for b, txt in NOW_BITS.items() if bits is not None and bits >> b & 1]
        past = [txt for b, txt in PAST_BITS.items() if bits is not None and bits >> b & 1]
        if bits is None:
            status = "sin_datos"
        elif bits & 0x1:
            status = "bajo_voltaje"
        elif bits & 0xE:
            status = "limitada"
        elif past or (v5 is not None and v5 < EXT5V_MARGIN_V):
            status = "aviso"
        else:
            status = "ok"
        t = time.time()
        stamp = time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(t))
        desc = (f"0x{bits:x}" if bits is not None else "?") + \
            (f", 5V {v5:.2f} V" if v5 is not None else "") + (f", {tc:.0f} °C" if tc is not None else "")
        lines = []
        if self.prev_status not in (None, status):
            lines.append(f"{stamp} {self.prev_status} → {status} ({desc}; ahora: {', '.join(now) or '—'}; "
                         f"desde el arranque: {', '.join(past) or '—'})")
        elif self.prev_status is None and status != "ok":
            lines.append(f"{stamp} al iniciar: {status} ({desc}; desde el arranque: {', '.join(past) or '—'})")
        if status in ("bajo_voltaje", "limitada") and t - self.last_summary >= SUMMARY_EVERY_S:
            self.last_summary = t
            lines.append(f"{stamp} [{status}] {desc}")
        self.prev_status = status
        self._log(lines)
        self.state = {"available": True, "status": status, "throttled": bits, "ext5v_v": v5, "temp_c": tc,
                      "now": now, "since_boot": past, "boot_note": self.boot_note,
                      "events": self.events[-10:], "t": t}
        return self.state

    def _log(self, lines: list[str]) -> None:
        if not lines:
            return
        self.events = (self.events + lines)[-20:]
        if self.log_path:
            try:
                self.log_path.parent.mkdir(parents=True, exist_ok=True)
                with self.log_path.open("a", encoding="utf-8") as f:
                    f.write("\n".join(lines) + "\n")
            except OSError:
                pass

    def snapshot(self) -> dict:
        s = dict(self.state)
        if s.get("t") and time.time() - s["t"] > 10:
            s["status"] = "sin_datos"
        return s

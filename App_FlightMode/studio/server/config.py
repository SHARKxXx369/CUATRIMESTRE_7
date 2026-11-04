"""Carga de perfiles y sustitución de variables."""
from __future__ import annotations

import os
import re
import shutil
import subprocess
import time
from pathlib import Path

import yaml

STUDIO_DIR = Path(__file__).resolve().parent.parent
CONFIG_DIR = STUDIO_DIR / "config"
PROFILES_FILE = Path(os.environ.get("FLIGHTMODE_PROFILES", CONFIG_DIR / "profiles.yaml"))
SCHEMA_DIR = CONFIG_DIR / "schemas"

_VAR_RE = re.compile(r"\{(\w+)\}")

# ./.pydeps (dependencias de la app, p. ej. numpy/matplotlib de pip) sólo vale para este
# proceso: sys.path ya lo incluye desde el arranque. Se quita de PYTHONPATH para que las
# terminales tmux, el puente rclpy y los comandos ros2 usen los paquetes del sistema
# contra los que está compilado ROS 2 (numpy de apt).
_pydeps = str(STUDIO_DIR / ".pydeps")
if os.environ.get("PYTHONPATH"):
    _rest = [p for p in os.environ["PYTHONPATH"].split(os.pathsep) if p and os.path.abspath(p) != _pydeps]
    if _rest:
        os.environ["PYTHONPATH"] = os.pathsep.join(_rest)
    else:
        del os.environ["PYTHONPATH"]


def expand(path: str) -> Path:
    return Path(os.path.expandvars(os.path.expanduser(str(path))))


def substitute(text: str, variables: dict) -> str:
    """Sustituye {var} sólo si var existe; deja intactas otras llaves (p. ej. `{}`)."""
    return _VAR_RE.sub(lambda m: str(variables[m.group(1)]) if m.group(1) in variables else m.group(0), text)


def validate_profiles(data) -> list[str]:
    errors = []
    if not isinstance(data, dict) or not isinstance(data.get("profiles"), dict):
        return ["Falta la clave raíz 'profiles'."]
    for pid, prof in data["profiles"].items():
        if not re.fullmatch(r"[a-zA-Z0-9_]+", pid):
            errors.append(f"{pid}: el id del perfil sólo admite letras, números y _.")
        terms = prof.get("terminals") or []
        ids = [t.get("id") for t in terms]
        for t in terms:
            if not t.get("id") or not re.fullmatch(r"[a-zA-Z0-9_]+", str(t["id"])):
                errors.append(f"{pid}: terminal sin id válido.")
            if "cmd" not in t:
                errors.append(f"{pid}.{t.get('id')}: falta 'cmd'.")
            for dep in t.get("depends_on") or []:
                if dep not in ids:
                    errors.append(f"{pid}.{t.get('id')}: depends_on desconocido '{dep}'.")
            for key, pats in (("ready", [t.get("ready")] if t.get("ready") else []),
                              ("alerts", t.get("alerts") or [])):
                for pat in pats:
                    try:
                        re.compile(pat)
                    except re.error as e:
                        errors.append(f"{pid}.{t.get('id')}: regex '{key}' inválida ({e}).")
        if len(ids) != len(set(ids)):
            errors.append(f"{pid}: ids de terminal duplicados.")
    return errors


def load_profiles() -> dict:
    with open(PROFILES_FILE, encoding="utf-8") as f:
        data = yaml.safe_load(f)
    errors = validate_profiles(data)
    if errors:
        raise ValueError("; ".join(errors))
    return data["profiles"]


def _wsl_host_ip() -> str:
    """IP de Windows vista desde WSL2 en modo NAT (gateway por defecto)."""
    try:
        out = subprocess.run(["ip", "route", "show", "default"], capture_output=True, text=True).stdout
        return out.split()[2]
    except (OSError, IndexError):
        return "127.0.0.1"


def get_profile(pid: str) -> dict:
    """Perfil con variables y comandos resueltos."""
    profiles = load_profiles()
    if pid not in profiles:
        raise KeyError(pid)
    prof = dict(profiles[pid])
    variables = {k: str(v) for k, v in (prof.get("vars") or {}).items()}
    if "{wsl_host_ip}" in yaml.safe_dump(prof):
        variables.setdefault("wsl_host_ip", _wsl_host_ip())
    # Una variable puede usar otra (p. ej. ulog_dir: "{px4_dir}/build/...")
    variables = {k: substitute(v, variables) for k, v in variables.items()}
    prof["vars"] = variables
    prof["id"] = pid
    prof["terminals"] = [
        {
            "depends_on": [],
            "ready": None,
            "ready_timeout_s": 60,
            **t,
            "cmd": substitute(str(t["cmd"]), variables),
            "on_ready": [substitute(str(c), variables) for c in t.get("on_ready") or []],
            "cleanup": [substitute(str(c), variables) for c in t.get("cleanup") or []],
            "session": f"fm_{pid}_{t['id']}",
        }
        for t in prof.get("terminals") or []
    ]
    prof["monitors"] = [
        {**m, "topic": substitute(m["topic"], variables)} for m in prof.get("monitors") or []
    ]
    prof["checklist"] = [substitute(str(c), variables) for c in prof.get("checklist") or []]
    return prof


def read_profiles_raw() -> str:
    return PROFILES_FILE.read_text(encoding="utf-8")


def write_profiles_raw(text: str) -> None:
    data = yaml.safe_load(text)
    errors = validate_profiles(data)
    if errors:
        raise ValueError("; ".join(errors))
    backup(PROFILES_FILE)
    PROFILES_FILE.write_text(text, encoding="utf-8")


def backup(path: Path, bak_dir: Path | None = None) -> Path | None:
    """Copia de seguridad con marca de tiempo (por defecto en <dir>/.flightmode_bak/)."""
    if not path.exists():
        return None
    bak_dir = bak_dir or path.parent / ".flightmode_bak"
    bak_dir.mkdir(parents=True, exist_ok=True)
    dest = bak_dir / f"{path.name}.{time.strftime('%Y%m%d-%H%M%S')}"
    shutil.copy2(path, dest)
    return dest

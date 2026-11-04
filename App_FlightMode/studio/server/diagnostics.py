"""Comprobaciones previas por perfil. Cada check devuelve (estado, detalle, sugerencia)."""
from __future__ import annotations

import grp
import os
import pwd
import re
import shutil
from pathlib import Path

import yaml

from . import params as P
from .config import expand

OK, WARN, FAIL = "ok", "warn", "fail"


def _ros(v):
    setup = Path("/opt/ros/jazzy/setup.bash")
    if setup.exists():
        return OK, str(setup), None
    return FAIL, "No existe /opt/ros/jazzy/setup.bash", "Instalar ROS 2 Jazzy (ros-jazzy-ros-base)."


def _workspace(v):
    ws = expand(v.get("workspace", "~/ros2_ws"))
    pkg = v.get("package", "")
    inst = ws / "install" / pkg
    if not (ws / "install" / "setup.bash").exists():
        return FAIL, f"{ws}/install/setup.bash no existe", f"cd {ws} && colcon build --symlink-install"
    if not inst.exists():
        return FAIL, f"Paquete {pkg} no instalado en {ws}/install", f"cd {ws} && colcon build --packages-select {pkg}"
    missing = [m for m in ("px4_msgs", "px4_ros2_cpp") if not (ws / "install" / m).exists()]
    if missing:
        return WARN, f"No se encontró en install/: {', '.join(missing)}", "Compilar px4_msgs y px4_ros2_interface_lib (release/1.17)."
    return OK, f"{inst}", None


def _build_fresh(v):
    ws = expand(v.get("workspace", "~/ros2_ws"))
    pkg, exe = v.get("package", ""), v.get("executable", "")
    binary = ws / "install" / pkg / "lib" / pkg / exe
    src = P.package_dir(v)
    if not binary.exists():
        return FAIL, f"No existe el ejecutable {binary}", f"cd {ws} && colcon build --packages-select {pkg}"
    sources = [p for pat in ("src/**/*.cpp", "include/**/*.hpp", "CMakeLists.txt", "package.xml") for p in src.glob(pat)]
    newer = [p.name for p in sources if p.stat().st_mtime > binary.stat().st_mtime]
    if newer:
        return WARN, f"Código modificado después del último build: {', '.join(newer)}", \
            f"cd {ws} && source /opt/ros/jazzy/setup.bash && colcon build --packages-select {pkg} --symlink-install"
    return OK, "El ejecutable está al día con el código fuente", None


def _agent(v):
    path = shutil.which("MicroXRCEAgent")
    if path:
        return OK, path, None
    return FAIL, "MicroXRCEAgent no está en el PATH", "Instalar Micro XRCE-DDS Agent v2.4.3 (sudo make install && sudo ldconfig)."


def _tmux(v):
    path = shutil.which("tmux")
    return (OK, path, None) if path else (FAIL, "tmux no instalado", "sudo apt install -y tmux")


def _pi_model() -> str:
    try:
        return Path("/proc/device-tree/model").read_text().strip("\x00 \n")
    except OSError:
        return ""


def _serial(v):
    dev = Path(v.get("serial_dev", "/dev/ttyAMA0"))
    if not dev.exists():
        model = _pi_model()
        if "Raspberry Pi 5" in model:
            hint = "En /boot/firmware/config.txt: enable_uart=1 y dtoverlay=uart0-pi5; reiniciar"
        else:  # Pi 4 / CM4: el PL011 (ttyAMA0) lo usa el Bluetooth salvo con disable-bt
            hint = ("sudo bash ~/App_FlightMode/studio/tools/preparar_pi4.sh && sudo reboot "
                    "(agrega [pi4] dtoverlay=disable-bt; /dev/ttyS0 es el mini-UART, poco fiable a 921600)")
        return FAIL, f"{dev} no existe{f' ({model})' if model else ''}", hint
    user = pwd.getpwuid(os.getuid()).pw_name
    groups = {g.gr_name for g in grp.getgrall() if user in g.gr_mem}
    groups.add(grp.getgrgid(os.getgid()).gr_name)
    if not os.access(dev, os.R_OK | os.W_OK):
        hint = "sudo usermod -aG dialout $USER  (cerrar sesión y volver a entrar)"
        detail = f"Sin permiso de lectura/escritura en {dev}"
        if "dialout" in groups:
            detail += " (el usuario ya está en dialout: reiniciar la sesión/servidor)"
        return FAIL, detail, hint
    return OK, f"{dev} accesible (grupos: {'dialout' if 'dialout' in groups else 'sin dialout'})", None


def _cmdline(v):
    f = Path("/boot/firmware/cmdline.txt")
    if not f.exists():
        return WARN, "No existe /boot/firmware/cmdline.txt (¿no es una Raspberry Pi?)", None
    text = f.read_text()
    bad = [t for t in text.split() if t.startswith("console=serial0") or t.startswith("console=ttyAMA0")]
    if bad:
        return FAIL, f"Consola de Linux sobre el UART: {' '.join(bad)}", "sudo raspi-config → Interface → Serial: login shell NO, hardware YES; reiniciar."
    return OK, "Sin consola serie en cmdline.txt", None


def _px4(v):
    d = expand(v.get("px4_dir", "~/PX4-Autopilot"))
    if (d / "Makefile").exists():
        return OK, str(d), None
    return FAIL, f"{d} no contiene PX4-Autopilot", "git clone --recursive https://github.com/PX4/PX4-Autopilot.git -b v1.17.0"


def _params(v):
    path = expand(v.get("params_file", ""))
    info = P.load_file(path)
    if not info["exists"]:
        return FAIL, f"{path} no existe", "Crearlo desde la pestaña Diseñador (Guardar YAML)."
    if info["errors"]:
        return FAIL, "; ".join(info["errors"]), "Estructura: '/**:' → '    ros__parameters:' → '        clave: valor'"
    schema = P.load_schema(v.get("schema", ""))
    flds = P.fields(schema, P.scan_source(P.package_dir(v)), info["values"])
    _, errors, warnings = P.validate(info["values"], flds)
    if errors:
        return FAIL, "; ".join(errors), None
    note = f"{len(info['values'])} parámetros bajo '{info['node_key']}'"
    if info["values"].get("enable_surface_doublet") is True:
        warnings.insert(0, "enable_surface_doublet = true (¿vuelo autorizado? en banco: hélice fuera)")
    if warnings:
        return WARN, note + " · " + "; ".join(warnings), None
    return OK, note, None


def _servo_index(v):
    """Los índices de SITL no valen en hardware sin verificación física (restricción de seguridad 1)."""
    info = P.load_file(expand(v.get("params_file", "")))
    idx = info["values"].get("elevator_servo_index")
    if idx is None:
        return WARN, "elevator_servo_index no está en el YAML (el nodo usará su valor por defecto)", None
    verified = v.get("servo_index_verified")
    notes = []
    sitl_file = v.get("sitl_params_file")
    if sitl_file:
        sitl_idx = P.load_file(expand(sitl_file))["values"].get("elevator_servo_index")
        if sitl_idx is not None and sitl_idx != idx:
            notes.append(f"SITL usa {sitl_idx}")
    if verified is not None and str(verified) == str(idx):
        return OK, f"elevator_servo_index = {idx} (Actuator {idx + 1}) verificado físicamente" + \
            (f" · {'; '.join(notes)}" if notes else ""), None
    detail = f"elevator_servo_index = {idx} (Actuator {idx + 1}) SIN verificación física registrada"
    if verified is not None:
        detail += f" · verificado era {verified}: el YAML cambió"
    if notes:
        detail += " · " + "; ".join(notes)
    return WARN, detail, f"Tras verificar en banco (QGC → Actuators, hélice fuera): servo_index_verified: {idx}  en vars del perfil"


def _node_out_topics(v) -> set[str]:
    """Tópicos /fmu/out/<base> que usa el código del paquete (sin sufijo de versión)."""
    src = P.package_dir(v)
    found = set()
    for f in [*src.glob("src/**/*.cpp"), *src.glob("include/**/*.hpp")]:
        found.update(re.findall(r'"/?fmu/out/([a-z_0-9]+)"', f.read_text(encoding="utf-8", errors="replace")))
    return {re.sub(r"_v\d+$", "", t) for t in found}


def _dds_topics(v):
    """¿El firmware PX4 (fuente en px4_dir) publica por DDS todos los /fmu/out que usa el nodo?

    Los tópicos que faltan en publications: de dds_topics.yaml nunca llegan a ROS 2: el nodo
    no arranca (p. ej. vehicle_angular_velocity viene comentado en PX4 v1.17) o el doublet
    no captura el baseline (actuator_servos/actuator_motors).
    """
    d = expand(v.get("px4_dir", "~/PX4-Autopilot"))
    f = d / "src/modules/uxrce_dds_client/dds_topics.yaml"
    if not f.exists():
        return WARN, f"No encontré {f}: no se puede revisar el firmware desde esta máquina", \
            "En hardware usa el check en vivo 'Suscripciones sin publicador' con el nodo corriendo."
    data = yaml.safe_load(f.read_text(encoding="utf-8")) or {}
    published = {re.sub(r"^/?fmu/out/", "", str(e.get("topic", "")))
                 for e in data.get("publications") or [] if isinstance(e, dict)}
    needed = _node_out_topics(v)
    if not needed:
        return WARN, "No encontré tópicos /fmu/out en el código del paquete", None
    missing = sorted(needed - published)
    if missing:
        return FAIL, (f"El firmware NO publica {len(missing)} tópico(s) que el nodo necesita: "
                      + ", ".join(missing)), \
            f"Agregar en publications: de {f} (- topic: /fmu/out/<nombre>, type, rate_limit) y recompilar el firmware (SITL: make px4_sitl; Pixhawk 6X: make px4_fmu-v6x_default y flashear)"
    binary = d / "build/px4_sitl_default/bin/px4"
    if binary.exists() and f.stat().st_mtime > binary.stat().st_mtime:
        return WARN, f"dds_topics.yaml publica los {len(needed)} tópicos, pero cambió después del último build SITL", \
            f"cd {d} && make px4_sitl"
    return OK, f"dds_topics.yaml publica los {len(needed)} tópicos /fmu/out que usa el nodo", None


def _topics(v):
    # se resuelve en app.topics_check() con el grafo en vivo del puente rclpy
    return WARN, "Requiere el nodo en ejecución", None


CHECKS = {
    "topics": ("Suscripciones sin publicador (en vivo)", _topics),
    "servo_index": ("Índice de servo del elevador", _servo_index),
    "ros": ("Entorno ROS 2 Jazzy", _ros),
    "workspace": ("Workspace compilado", _workspace),
    "build_fresh": ("Build al día", _build_fresh),
    "agent": ("Micro XRCE-DDS Agent", _agent),
    "tmux": ("tmux", _tmux),
    "serial": ("Puerto serie + permisos", _serial),
    "cmdline": ("Consola serie deshabilitada", _cmdline),
    "px4": ("PX4-Autopilot (SITL)", _px4),
    "dds_topics": ("Tópicos publicados por el firmware (dds_topics.yaml)", _dds_topics),
    "params": ("Archivo de parámetros", _params),
}


def run(profile: dict) -> list[dict]:
    out = []
    for cid in profile.get("checks") or []:
        title, fn = CHECKS.get(cid, (cid, None))
        if fn is None:
            out.append({"id": cid, "title": title, "status": WARN, "detail": "Check desconocido", "hint": None})
            continue
        try:
            status, detail, hint = fn(profile["vars"])
        except Exception as e:  # un check roto no debe tumbar el resto
            status, detail, hint = FAIL, f"Error al comprobar: {e}", None
        out.append({"id": cid, "title": title, "status": status, "detail": detail, "hint": hint})
    return out

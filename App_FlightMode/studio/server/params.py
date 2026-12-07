"""Archivo de parámetros ROS 2 (YAML), esquema y escaneo del código fuente."""
from __future__ import annotations

import math
import re
from pathlib import Path

import yaml

from .config import SCHEMA_DIR, backup, expand

CPP_TYPES = {
    "double": "double", "float": "double",
    "int": "int", "int64_t": "int", "long": "int",
    "bool": "bool",
    "std::string": "string", "string": "string",
}

# ---------------------------------------------------------------------------
# Lectura


def find_ros_parameters(doc) -> tuple[str | None, dict]:
    """Devuelve (clave del nodo, dict ros__parameters). Acepta /**, nombre o /nombre."""
    if isinstance(doc, dict):
        for key, val in doc.items():
            if isinstance(val, dict) and isinstance(val.get("ros__parameters"), dict):
                return str(key), val["ros__parameters"]
    return None, {}


def load_file(path: Path) -> dict:
    if not path.exists():
        return {"exists": False, "node_key": None, "values": {}, "errors": []}
    text = path.read_text(encoding="utf-8")
    try:
        doc = yaml.safe_load(text) or {}
    except yaml.YAMLError as e:
        return {"exists": True, "node_key": None, "values": {}, "errors": [f"YAML inválido: {e}"]}
    node_key, values = find_ros_parameters(doc)
    errors = []
    if node_key is None:
        errors.append("No se encontró '<nodo>: ros__parameters:' (se espera '/**:' → 'ros__parameters:').")
    if "\t" in text:
        errors.append("El archivo contiene tabuladores; YAML exige espacios.")
    return {"exists": True, "node_key": node_key, "values": values, "errors": errors}


def load_schema(name: str) -> dict:
    path = SCHEMA_DIR / name
    if not name or not path.is_file():
        return {"groups": [], "params": {}}
    data = yaml.safe_load(path.read_text(encoding="utf-8")) or {}
    return {"groups": data.get("groups") or [], "params": data.get("params") or {}}


def _cpp_literal(text: str):
    text = text.strip().rstrip("f")
    if text in ("true", "false"):
        return text == "true"
    m = re.fullmatch(r'"(.*)"', text)
    if m:
        return m.group(1)
    try:
        return int(text) if re.fullmatch(r"-?\d+", text) else float(text)
    except ValueError:
        return None


def scan_source(pkg_dir: Path) -> dict:
    """Extrae declare_parameter<T>("nombre", default) y defaults de structs `T x{v};`."""
    found: dict[str, dict] = {}
    if not pkg_dir.is_dir():
        return found
    files = [*pkg_dir.glob("src/**/*.cpp"), *pkg_dir.glob("include/**/*.hpp"), *pkg_dir.glob("include/**/*.h")]
    struct_defaults: dict[str, object] = {}
    decl_re = re.compile(r'declare_parameter\s*<\s*([\w:]+)\s*>\s*\(\s*"(\w+)"\s*(?:,\s*([^;]*?))?\)\s*;')
    member_re = re.compile(r"^\s*(?:[\w:]+)\s+(\w+)\s*\{\s*([^{}]*?)\s*\}\s*;", re.M)
    texts = {f: f.read_text(encoding="utf-8", errors="replace") for f in files}
    for text in texts.values():
        for m in member_re.finditer(text):
            lit = _cpp_literal(m.group(2))
            if lit is not None:
                struct_defaults[m.group(1)] = lit
    for f, text in texts.items():
        for m in decl_re.finditer(text):
            ctype, name, default = m.groups()
            entry = {"type": CPP_TYPES.get(ctype, "string"), "file": f.name}
            lit = _cpp_literal(default) if default else None
            if lit is None and default:
                ref = re.search(r"\.(\w+)\s*$", default.strip())
                if ref and ref.group(1) in struct_defaults:
                    lit = struct_defaults[ref.group(1)]
            if lit is not None:
                entry["default"] = lit
            found[name] = entry
    return found


def fields(schema: dict, source: dict, values: dict) -> list[dict]:
    names = list(schema["params"].keys())
    names += [n for n in source if n not in names]
    names += [n for n in values if n not in names]
    out = []
    for n in names:
        spec = dict(schema["params"].get(n) or {})
        src = source.get(n) or {}
        if "type" not in spec:
            spec["type"] = src.get("type") or _infer_type(values.get(n))
        if src.get("default") is not None:
            spec["code_default"] = src["default"]
        if src.get("type") and src["type"] != spec["type"]:
            spec["type_conflict"] = f"El código declara {src['type']}, el esquema dice {spec['type']}."
        spec["name"] = n
        spec.setdefault("group", "other")
        spec["in_yaml"] = n in values
        spec["in_code"] = n in source
        out.append(spec)
    return out


def _infer_type(v) -> str:
    if isinstance(v, bool):
        return "bool"
    if isinstance(v, int):
        return "int"
    if isinstance(v, float):
        return "double"
    return "string"


# ---------------------------------------------------------------------------
# Validación y escritura


def coerce(value, ptype: str):
    if ptype == "bool":
        if isinstance(value, str):
            return value.strip().lower() in ("true", "1", "yes", "si", "sí")
        return bool(value)
    if ptype == "int":
        f = float(value)
        if not f.is_integer():
            raise ValueError("debe ser entero")
        return int(f)
    if ptype == "double":
        f = float(value)
        if not math.isfinite(f):
            raise ValueError("debe ser finito")
        return f
    return str(value)


def validate(values: dict, flds: list[dict]) -> tuple[dict, list[str], list[str]]:
    """Devuelve (valores tipados, errores, advertencias)."""
    by_name = {f["name"]: f for f in flds}
    typed, errors, warnings = {}, [], []
    for name, raw in values.items():
        spec = by_name.get(name, {"type": _infer_type(raw)})
        try:
            v = coerce(raw, spec["type"])
        except (TypeError, ValueError) as e:
            errors.append(f"{name}: {e}")
            continue
        if spec["type"] in ("int", "double"):
            if "min" in spec and v < spec["min"]:
                errors.append(f"{name} = {v} < mínimo {spec['min']}")
            if "max" in spec and v > spec["max"]:
                errors.append(f"{name} = {v} > máximo {spec['max']}")
            if "warn_min" in spec and v < spec["warn_min"]:
                warnings.append(f"{name} = {v} por debajo de {spec['warn_min']} (advertencia)")
            if "warn_max" in spec and v > spec["warn_max"]:
                warnings.append(f"{name} = {v} por encima de {spec['warn_max']} (advertencia)")
        if spec.get("options") and v not in spec["options"]:
            errors.append(f"{name} = '{v}' no está en {spec['options']}")
        typed[name] = v
    vmin, vmax = typed.get("airspeed_min_mps"), typed.get("airspeed_max_mps")
    if vmin is not None and vmax is not None and vmin >= vmax:
        errors.append("airspeed_min_mps debe ser menor que airspeed_max_mps")
    return typed, errors, warnings


def effective(values: dict, flds: list[dict]) -> dict:
    """Valor que usará el nodo: el del YAML o, si falta, el default del código (o del esquema)."""
    out = {}
    for f in flds:
        n = f["name"]
        if n in values:
            out[n] = values[n]
        elif f.get("code_default") is not None:
            out[n] = f["code_default"]
        elif f.get("default") is not None:
            out[n] = f["default"]
    return out


def flight_violations(values: dict, flds: list[dict]) -> list[str]:
    """Parámetros fuera de los límites de VUELO del esquema (flight_min / flight_max)."""
    eff = effective(values, flds)
    out = []
    for f in flds:
        n = f["name"]
        v = eff.get(n)
        if not isinstance(v, (int, float)) or isinstance(v, bool):
            continue
        src = "" if n in values else " (default del código)"
        if "flight_min" in f and v < f["flight_min"]:
            out.append(f"{n} = {v}{src} < {f['flight_min']} (límite de vuelo)")
        if "flight_max" in f and v > f["flight_max"]:
            out.append(f"{n} = {v}{src} > {f['flight_max']} (límite de vuelo)")
    return out


def yaml_scalar(v) -> str:
    """Escalar YAML que ROS 2 interpreta con el tipo correcto (double siempre con punto)."""
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, int):
        return str(v)
    if isinstance(v, float):
        s = repr(v)
        return s if any(c in s for c in ".eE") or "inf" in s or "nan" in s else s + ".0"
    return '"' + str(v).replace("\\", "\\\\").replace('"', '\\"') + '"'


def render_new(values: dict) -> str:
    lines = ["/**:", "    ros__parameters:"]
    lines += [f"        {k}: {yaml_scalar(v)}" for k, v in values.items()]
    return "\n".join(lines) + "\n"


def save_file(path: Path, values: dict, bak_dir: Path | None = None) -> dict:
    """Actualiza línea a línea (conserva comentarios y orden); añade claves nuevas al final.

    La copia de seguridad va a bak_dir: no dentro de config/ del paquete, que CMake instala.
    """
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(render_new(values), encoding="utf-8")
        return {"backup": None, "created": True}
    text = path.read_text(encoding="utf-8")
    lines = text.splitlines()
    in_params, params_indent, child_indent, last_param_line = False, None, None, None
    seen: set[str] = set()
    for i, line in enumerate(lines):
        stripped = line.strip()
        indent = len(line) - len(line.lstrip(" "))
        if re.match(r"\s*ros__parameters\s*:\s*(#.*)?$", line):
            in_params, params_indent, last_param_line = True, indent, i
            continue
        if not in_params or not stripped or stripped.startswith("#"):
            continue
        if indent <= params_indent:
            in_params = False
            continue
        m = re.match(r"^(\s*)([\w.]+)(\s*:\s*)([^#]*?)(\s*#.*)?$", line)
        if not m:
            continue
        child_indent = child_indent or len(m.group(1))
        last_param_line = i
        key = m.group(2)
        if key in values and len(m.group(1)) == child_indent:
            lines[i] = f"{m.group(1)}{key}{m.group(3)}{yaml_scalar(values[key])}{m.group(5) or ''}"
            seen.add(key)
    missing = [k for k in values if k not in seen]
    if missing:
        if last_param_line is None:
            raise ValueError("No se encontró 'ros__parameters:' en el archivo existente.")
        pad = " " * (child_indent or ((params_indent if params_indent is not None else 4) + 4))
        new = [f"{pad}{k}: {yaml_scalar(values[k])}" for k in missing]
        lines[last_param_line + 1:last_param_line + 1] = new
    out = "\n".join(lines) + "\n"
    # verificación: el resultado debe re-leerse con los mismos valores
    _, reread = find_ros_parameters(yaml.safe_load(out))
    for k, v in values.items():
        if reread.get(k) != v or type(reread.get(k)) is not type(v):
            raise ValueError(f"Verificación fallida al escribir '{k}' (leído {reread.get(k)!r}).")
    bak = backup(path, bak_dir)
    path.write_text(out, encoding="utf-8")
    return {"backup": str(bak) if bak else None, "created": False, "added": missing}


def package_dir(variables: dict) -> Path:
    return expand(variables.get("workspace", "~/ros2_ws")) / "src" / variables.get("package", "")

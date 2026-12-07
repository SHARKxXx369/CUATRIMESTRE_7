"""Procesamiento de ULog para identificación longitudinal.

process() convierte un ULog en una carpeta de ensayo:
  ulog/<archivo>.ulg          copia del registro original
  csv/<tópico>.csv            tópicos relevantes, con columna t_s (s desde el inicio del log)
  analysis/doublet_<k>.csv    señales alineadas a 50 Hz alrededor de cada doublet detectado
  analysis/summary.json       ventanas StepTest, doublets, métricas y avisos de calidad
  figures/overview.png        vuelo completo con ventanas StepTest y doublets marcados
  figures/doublet_<k>.png     respuesta de cada doublet (δe, q, θ/α, V, h, acoplamiento lateral)
  LEEME.txt                   descripción de columnas y supuestos

Las señales usan el reloj del ULog (µs desde el arranque de PX4): una sola base de tiempo,
sin la traducción del timesync uXRCE-DDS.
"""
from __future__ import annotations

import csv
import json
import math
import shutil
import time
import zipfile
from pathlib import Path

import numpy as np

EXTERNAL_NAV_STATES = set(range(23, 31))  # NAVIGATION_STATE_EXTERNAL1..8
CSV_TOPICS = [
    "actuator_servos", "actuator_motors", "vehicle_angular_velocity", "vehicle_attitude",
    "airspeed_validated", "vehicle_local_position", "vehicle_acceleration", "vehicle_status",
    "vehicle_air_data", "wind", "vehicle_attitude_setpoint", "vehicle_rates_setpoint",
    "estimator_status_flags", "vehicle_gps_position", "battery_status", "rate_ctrl_status",
    "vehicle_control_mode",
]
FS_SEGMENT = 50.0          # Hz de los CSV de doublet
MIN_INPUT_RATE_HZ = 50.0   # por debajo, la forma del doublet queda mal resuelta


# ---------------------------------------------------------------------------- utilidades
# CA_SV_CS<i>_TYPE de PX4 (control allocation): qué superficie mueve cada índice de actuator_servos
SERVO_TYPES = {0: "desactivado", 1: "alerón izq.", 2: "alerón der.", 3: "elevador", 4: "timón",
               5: "elevón izq.", 6: "elevón der.", 7: "cola V izq.", 8: "cola V der.", 9: "flap izq.",
               10: "flap der.", 11: "aerofreno", 12: "personalizado", 13: "cola A izq.", 14: "cola A der.",
               15: "alerón (un canal)", 16: "rueda de dirección", 17: "spoiler izq.", 18: "spoiler der."}
SURFACE_TYPES = {"elevator": {3}, "aileron": {1, 2, 15}, "rudder": {4}}


def servo_roles(px4_params: dict) -> dict[int, int]:
    """{índice de actuator_servos: CA_SV_CS<i>_TYPE} según los parámetros de PX4."""
    n = int(px4_params.get("CA_SV_CS_COUNT", 0) or 0)
    return {i: int(px4_params.get(f"CA_SV_CS{i}_TYPE", 0) or 0) for i in range(n)}


def surface_index(px4_params: dict, surface: str) -> int | None:
    """Primer índice cuyo tipo corresponde a la superficie (elevator/aileron/rudder)."""
    want = SURFACE_TYPES.get(surface, set())
    return next((i for i, t in servo_roles(px4_params).items() if t in want), None)


def read_px4_params(ulog_path: Path) -> dict:
    """Parámetros iniciales de un ULog sin leer los datos (rápido incluso con logs grandes)."""
    from pyulog import ULog
    try:
        u = ULog(str(ulog_path), [], parse_header_only=True)
    except TypeError:  # pyulog antiguo sin parse_header_only
        u = ULog(str(ulog_path), [])
    return dict(u.initial_parameters)


def list_ulogs(folder: Path) -> list[dict]:
    if not folder.is_dir():
        return []
    out = []
    for p in sorted(folder.rglob("*.ulg"), key=lambda x: x.stat().st_mtime, reverse=True):
        st = p.stat()
        out.append({"path": str(p), "name": str(p.relative_to(folder)), "size_mb": round(st.st_size / 1e6, 1),
                    "mtime": time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(st.st_mtime))})
    return out


def _dataset(ulog, name: str):
    ds = [d for d in ulog.data_list if d.name == name]
    if not ds:
        return None
    return sorted(ds, key=lambda d: d.multi_id)[0].data


def _rate_hz(t_us: np.ndarray) -> float:
    if t_us is None or len(t_us) < 2:
        return 0.0
    return float((len(t_us) - 1) / ((t_us[-1] - t_us[0]) * 1e-6))


def _quat_to_euler(q0, q1, q2, q3):
    roll = np.arctan2(2 * (q0 * q1 + q2 * q3), 1 - 2 * (q1 ** 2 + q2 ** 2))
    pitch = np.arcsin(np.clip(2 * (q0 * q2 - q3 * q1), -1.0, 1.0))
    yaw = np.arctan2(2 * (q0 * q3 + q1 * q2), 1 - 2 * (q2 ** 2 + q3 ** 2))
    return roll, pitch, yaw


def _intervals(t: np.ndarray, mask: np.ndarray) -> list[tuple[float, float]]:
    out, start = [], None
    for ti, m in zip(t, mask):
        if m and start is None:
            start = ti
        elif not m and start is not None:
            out.append((float(start), float(ti))); start = None
    if start is not None:
        out.append((float(start), float(t[-1])))
    return out


def _hold(t_src, y_src, t_new):
    """Interpolación de orden cero (la entrada al servo es escalonada)."""
    idx = np.clip(np.searchsorted(t_src, t_new, side="right") - 1, 0, len(t_src) - 1)
    return y_src[idx]


def _write_topic_csv(path: Path, data: dict, t0_us: int, span_us: tuple[int, int] | None = None) -> int:
    keys = ["timestamp"] + sorted(k for k in data if k != "timestamp")
    sel = slice(None)
    if span_us is not None:
        sel = (data["timestamp"] >= span_us[0]) & (data["timestamp"] <= span_us[1])
    cols = [(data["timestamp"][sel].astype(np.float64) - t0_us) * 1e-6] + [data[k][sel].astype(np.float64) for k in keys]
    arr = np.column_stack(cols)
    np.savetxt(path, arr, delimiter=",", fmt="%.9g", header=",".join(["t_s"] + keys), comments="")
    return arr.shape[0]


def _extrema_estimate(t: np.ndarray, y: np.ndarray) -> dict | None:
    """ω_n y ζ preliminares a partir de extremos sucesivos de una respuesta libre oscilatoria.

    Medio periodo amortiguado = separación entre extremos consecutivos de signo opuesto;
    decremento logarítmico δ = ln(|x_k| / |x_{k+1}|) entre extremos consecutivos (medio ciclo),
    ζ = δ' / sqrt(π² + δ'²) con δ' = 2δ (ciclo completo), ω_n = ω_d / sqrt(1 − ζ²).
    """
    if len(y) < 10:
        return None
    y = y - np.median(y[-max(5, len(y) // 5):])  # referencia: final de la ventana
    d = np.diff(y)
    idx = [i for i in range(1, len(d)) if d[i - 1] * d[i] < 0 and abs(y[i]) > 0.05 * np.max(np.abs(y))]
    ext = [(t[i], y[i]) for i in idx]
    # sólo extremos de signo alterno
    alt = []
    for e in ext:
        if not alt or np.sign(e[1]) != np.sign(alt[-1][1]):
            alt.append(e)
        elif abs(e[1]) > abs(alt[-1][1]):
            alt[-1] = e
    if len(alt) < 3:
        return None
    half_periods = np.diff([e[0] for e in alt])
    ratios = [abs(alt[k][1]) / abs(alt[k + 1][1]) for k in range(len(alt) - 1) if abs(alt[k + 1][1]) > 1e-9]
    if not ratios or np.median(half_periods) <= 0:
        return None
    wd = math.pi / float(np.median(half_periods))
    delta_cycle = 2.0 * math.log(max(float(np.median(ratios)), 1.0 + 1e-9))
    zeta = delta_cycle / math.sqrt(4 * math.pi ** 2 + delta_cycle ** 2)
    wn = wd / math.sqrt(max(1e-9, 1 - zeta ** 2))
    return {"omega_d_rad_s": round(wd, 3), "zeta": round(zeta, 3), "omega_n_rad_s": round(wn, 3),
            "extremos_usados": len(alt)}


# ---------------------------------------------------------------------------- proceso
def process(ulog_path: Path, out_dir: Path, params: dict, meta: dict) -> dict:
    import warnings as _w
    from pyulog import ULog
    import matplotlib
    matplotlib.use("Agg")
    # matplotlib de apt + pip mezclados avisa por Axes3D; no se usan gráficas 3D
    _w.filterwarnings("ignore", message=".*Axes3D.*")
    import matplotlib.pyplot as plt

    ulog = ULog(str(ulog_path))
    t0_us = int(ulog.start_timestamp)
    for sub in ("ulog", "csv", "analysis", "figures"):
        (out_dir / sub).mkdir(parents=True, exist_ok=True)
    # reprocesar: borrar salidas anteriores (otro ULog u otro nº de doublets)
    for pattern in ("ulog/*.ulg", "csv/*.csv", "analysis/doublet_*.csv", "analysis/summary.json",
                    "figures/*.png"):
        for old in out_dir.glob(pattern):
            old.unlink()
    shutil.copy2(ulog_path, out_dir / "ulog" / ulog_path.name)

    warnings: list[str] = []
    # Los CSV cubren sólo el vuelo (en el aire, o armado si no hay detector) ± 5 s: PX4 SITL registra desde el arranque y
    # el tiempo en tierra a 250 Hz multiplicaba el tamaño. El ULog completo va en ulog/.
    span_us = None
    vst0 = _dataset(ulog, "vehicle_status")
    if vst0 is not None and "arming_state" in vst0:
        t_v = vst0["timestamp"].astype(np.float64)
        arm_iv = _intervals(t_v, vst0["arming_state"] == 2)
        land = _dataset(ulog, "vehicle_land_detected")
        if land is not None and "landed" in land:  # en el aire es más preciso que armado
            air_iv = _intervals(land["timestamp"].astype(np.float64), land["landed"] == 0)
            if air_iv:
                arm_iv = air_iv
        ext_iv = _intervals(t_v, np.isin(vst0["nav_state"], list(EXTERNAL_NAV_STATES)))
        # intervalos armados que contienen StepTest (si no hubo StepTest: todos los armados)
        keep = [(a, b) for (a, b) in arm_iv if any(ea < b and eb > a for (ea, eb) in ext_iv)] or arm_iv
        if keep:
            span_us = (int(keep[0][0]) - 5_000_000, int(keep[-1][1]) + 5_000_000)
    rates = {}
    for name in CSV_TOPICS:
        d = _dataset(ulog, name)
        if d is None:
            continue
        _write_topic_csv(out_dir / "csv" / f"{name}.csv", d, t0_us, span_us)
        rates[name] = round(_rate_hz(d["timestamp"]), 1)

    ts = lambda d: (d["timestamp"].astype(np.float64) - t0_us) * 1e-6  # noqa: E731
    sv, av, att = _dataset(ulog, "actuator_servos"), _dataset(ulog, "vehicle_angular_velocity"), _dataset(ulog, "vehicle_attitude")
    asp, lp, acc, vst = (_dataset(ulog, n) for n in ("airspeed_validated", "vehicle_local_position", "vehicle_acceleration", "vehicle_status"))
    missing = [n for n, d in (("actuator_servos", sv), ("vehicle_angular_velocity", av), ("vehicle_attitude", att),
                              ("vehicle_local_position", lp), ("vehicle_status", vst)) if d is None]
    if missing:
        raise ValueError("El ULog no contiene: " + ", ".join(missing))
    rcs = _dataset(ulog, "rate_ctrl_status")

    def px4_param(name: str, t_log_s: float):
        """Valor del parámetro PX4 vigente en t_log_s (iniciales + cambios durante el log)."""
        v = ulog.initial_parameters.get(name)
        for (tc, n, val) in ulog.changed_parameters:
            if n == name and (tc - t0_us) * 1e-6 <= t_log_s:
                v = val
        return v

    idx = int(params.get("elevator_servo_index", -1))
    surface = str(params.get("surface_doublet_surface", "elevator"))
    if surface == "aileron":
        idx = int(params.get("aileron_servo_index", -1))
    elif surface == "rudder":
        idx = int(params.get("rudder_servo_index", -1))
    px4_idx = surface_index(ulog.initial_parameters, surface)
    if idx < 0:
        idx = px4_idx if px4_idx is not None else 2
        warnings.append(f"Índice de servo no configurado en el YAML: se usa {idx} "
                        f"({'según CA_SV_CS*_TYPE del ULog' if px4_idx is not None else 'elevador de gz_rc_cessna'}).")
    elif px4_idx is not None and idx != px4_idx:
        t = servo_roles(ulog.initial_parameters).get(idx)
        warnings.append(f"El YAML usa el servo {idx} para '{surface}', pero en este ULog PX4 lo tiene como "
                        f"'{SERVO_TYPES.get(t, t)}'; '{surface}' es el índice {px4_idx} (CA_SV_CS{px4_idx}_TYPE).")
    A = abs(float(params.get("surface_doublet_amplitude", 0.0) or 0.0))
    T = float(params.get("surface_doublet_half_duration_s", 0.5) or 0.5)
    rec = float(params.get("surface_doublet_recovery_s", 2.0) or 2.0)
    thr = 0.5 * abs(A) if A != 0 else 0.01

    t_sv = ts(sv); de = sv[f"control[{idx}]"].astype(np.float64)
    t_av = ts(av); p, q, r = (av[f"xyz[{i}]"].astype(np.float64) for i in range(3))
    t_att = ts(att); phi, theta, psi = _quat_to_euler(*(att[f"q[{i}]"].astype(np.float64) for i in range(4)))
    t_lp = ts(lp); h = -lp["z"].astype(np.float64); vx, vy, vz = (lp[k].astype(np.float64) for k in ("vx", "vy", "vz"))
    gamma = np.arctan2(-vz, np.hypot(vx, vy))
    if asp is not None:
        t_asp = ts(asp); V = asp["calibrated_airspeed_m_s"].astype(np.float64)
    else:
        t_asp = t_lp; V = np.sqrt(vx ** 2 + vy ** 2 + vz ** 2)
        warnings.append("Sin airspeed_validated: V se aproxima con la velocidad respecto al suelo.")
    if acc is not None:
        t_acc = ts(acc); ax, az = acc["xyz[0]"].astype(np.float64), acc["xyz[2]"].astype(np.float64)
    else:
        t_acc, ax, az = t_av, np.zeros_like(p), np.zeros_like(p)

    in_rate = _rate_hz(sv["timestamp"])
    if in_rate < MIN_INPUT_RATE_HZ:
        warnings.append(f"actuator_servos (entrada δe) registrado a {in_rate:.0f} Hz: la forma del doublet queda mal "
                        f"resuelta. Usa SDLOG_PROFILE con los bits 3 (system identification) y 4 (high rate), "
                        f"p. ej. 155, y reinicia PX4.")

    # ventanas StepTest (modo externo)
    t_st = ts(vst)
    windows = _intervals(t_st, np.isin(vst["nav_state"], list(EXTERNAL_NAV_STATES)))
    if not windows:
        warnings.append("No hay ventanas en modo externo (StepTest) en este ULog.")
    # Eventos del EKF dentro de StepTest: rumbo no confiable o reinicio de rumbo. El nodo
    # aborta por "Heading perdido" si duran más que heading_timeout_s; los datos de esa
    # ventana no sirven para identificar.
    if "heading_good_for_control" in lp and "heading_reset_counter" in lp:
        t_lp_all = ts(lp)
        for k, (wa, wb) in enumerate(windows, start=1):
            mw = (t_lp_all >= wa) & (t_lp_all <= wb)
            if not mw.any():
                continue
            bad = t_lp_all[mw][lp["heading_good_for_control"][mw] == 0]
            resets = int(np.ptp(lp["heading_reset_counter"][mw]))
            if len(bad) or resets:
                what = []
                if resets:
                    what.append(f"{resets} reinicio(s) de rumbo")
                if len(bad):
                    what.append(f"rumbo no confiable {bad[0]:.2f}–{bad[-1]:.2f} s")
                warnings.append(f"Ventana StepTest {k}: EKF con {', '.join(what)} (p. ej. alineación del "
                                "magnetómetro en vuelo). Si el nodo abortó por 'Heading perdido', es esto; en SITL "
                                "reinicia PX4 entre vuelos, en hardware revisa la calibración del magnetómetro.")

    # detección de doublets: δe − línea base cruza el umbral (candidato) y luego cada fase
    # mantiene su nivel con el signo correcto: mediana y ≥ 70 % de las muestras más allá de
    # A/2 en [0.1T, 0.9T] (+A) y en [1.1T, 1.9T] (−A). Así los transitorios del controlador
    # FW (visibles con el registro a 250 Hz) no cuentan como doublets.
    sgn = 1.0 if float(params.get("surface_doublet_amplitude", 0.0) or 0.0) >= 0 else -1.0

    def _phase_ok(u, grid, t_from, t_to, base, sign):
        m = (grid >= t_from) & (grid <= t_to)
        if not m.any():
            return False
        d = sign * sgn * (u[m] - base)
        return float(np.median(d)) > thr and float(np.mean(d > thr)) >= 0.7

    # Firma de un doublet real del nodo: PX4 apaga el asignador de control (DirectActuators,
    # vehicle_control_mode.flag_control_allocation_enabled = 0). Si el ULog trae ese tópico, sólo
    # se aceptan candidatos con el asignador apagado cerca; así los movimientos del elevador hechos
    # por el controlador (p. ej. con viento) no cuentan como doublets.
    vcm = _dataset(ulog, "vehicle_control_mode")
    t_off = None
    if vcm is not None and "flag_control_allocation_enabled" in vcm:
        t_off = ts(vcm)[vcm["flag_control_allocation_enabled"] == 0]
        if windows and len(t_off) == 0:
            warnings.append("PX4 nunca apagó el asignador de control (DirectActuators): el nodo no ejecutó "
                            "ningún doublet en este vuelo (p. ej. no se alcanzó el trim o el modo salió antes).")

    def _directo(t0):
        return t_off is None or bool(np.any((t_off >= t0 - 0.6) & (t_off <= t0 + 2 * T + 0.6)))

    doublets = []
    for (wa, wb) in windows:
        grid = np.arange(wa, wb, 0.02)
        if len(grid) < 10:
            continue
        u = _hold(t_sv, de, grid)
        k = 50  # 1 s de historia (a 50 Hz)
        i = k
        while i < len(grid):
            base = float(np.median(u[i - k:i - 10]))
            if sgn * (u[i] - base) > thr:
                t0 = grid[i]
                if (_directo(t0)
                        and _phase_ok(u, grid, t0 + 0.1 * T, t0 + 0.9 * T, base, +1)
                        and _phase_ok(u, grid, t0 + 1.1 * T, t0 + 1.9 * T, base, -1)):
                    doublets.append({"t0": float(t0), "base": base, "window": [float(wa), float(wb)]})
                    i += int((2 * T + rec) / 0.02)
                    continue
            i += 1

    # segmentos por doublet
    results = []
    for n, dblt in enumerate(doublets, start=1):
        t0 = dblt["t0"]
        g = np.arange(t0 - 3.0, t0 + 2 * T + rec + 5.0, 1.0 / FS_SEGMENT)
        cols = {
            "t_rel_s": g - t0,
            "delta_e_norm": _hold(t_sv, de, g),
            "p_rad_s": np.interp(g, t_av, p), "q_rad_s": np.interp(g, t_av, q), "r_rad_s": np.interp(g, t_av, r),
            "phi_rad": np.interp(g, t_att, phi), "theta_rad": np.interp(g, t_att, theta),
            "psi_rad": np.interp(g, t_att, np.unwrap(psi)),
            "V_cas_m_s": np.interp(g, t_asp, V), "h_m": np.interp(g, t_lp, h),
            "gamma_rad": np.interp(g, t_lp, gamma),
            "ax_m_s2": np.interp(g, t_acc, ax), "az_m_s2": np.interp(g, t_acc, az),
        }
        cols["alpha_est_rad"] = cols["theta_rad"] - cols["gamma_rad"]
        pre = (g >= t0 - 1.0) & (g < t0)
        trim = {k: float(np.mean(v[pre])) for k, v in cols.items() if k != "t_rel_s"}
        names = list(cols)
        with open(out_dir / "analysis" / f"doublet_{n}.csv", "w", newline="", encoding="utf-8") as f:
            w = csv.writer(f)
            w.writerow(names)
            for row in zip(*(cols[c] for c in names)):
                w.writerow([f"{x:.6g}" for x in row])

        tr = cols["t_rel_s"]
        pos = (tr >= 0.1 * T) & (tr < 0.9 * T)
        negm = (tr >= 1.1 * T) & (tr < 1.9 * T)
        free = (tr >= 2 * T) & (tr <= 2 * T + rec)
        exc = (tr >= 0) & (tr <= 2 * T + rec)
        A_pos = float(np.median(cols["delta_e_norm"][pos] - trim["delta_e_norm"])) if pos.any() else float("nan")
        A_neg = float(np.median(cols["delta_e_norm"][negm] - trim["delta_e_norm"])) if negm.any() else float("nan")
        dq = cols["q_rad_s"] - trim["q_rad_s"]
        ipk = int(np.argmax(np.abs(np.where(exc, dq, 0))))
        m = {
            "doublet": n, "t0_log_s": round(t0, 3),
            "trim": {"V_m_s": round(trim["V_cas_m_s"], 2), "h_m": round(trim["h_m"], 1),
                     "theta_deg": round(math.degrees(trim["theta_rad"]), 2),
                     "alpha_est_deg": round(math.degrees(trim["alpha_est_rad"]), 2),
                     "delta_e_norm": round(trim["delta_e_norm"], 4)},
            "A_medida_norm": [round(A_pos, 4), round(A_neg, 4)],
            "A_configurada_norm": A, "T_half_s": T, "recuperacion_s": rec,
            "q_pico_rad_s": round(float(dq[ipk]), 4), "t_q_pico_s": round(float(tr[ipk]), 3),
            "dtheta_max_deg": round(math.degrees(float(np.max(np.abs(cols["theta_rad"][exc] - trim["theta_rad"])))), 2),
            "dalpha_max_deg": round(math.degrees(float(np.max(np.abs(cols["alpha_est_rad"][exc] - trim["alpha_est_rad"])))), 2),
            "dV_max_m_s": round(float(np.max(np.abs(cols["V_cas_m_s"][exc] - trim["V_cas_m_s"]))), 2),
            "dh_max_m": round(float(np.max(np.abs(cols["h_m"][exc] - trim["h_m"]))), 2),
            "acoplamiento_lateral": {
                "p_max_rad_s": round(float(np.max(np.abs(cols["p_rad_s"][exc]))), 3),
                "dphi_max_deg": round(math.degrees(float(np.max(np.abs(cols["phi_rad"][exc] - trim["phi_rad"])))), 2)},
            "periodo_corto_preliminar": _extrema_estimate(tr[free], dq[free]),
            "fugoide_preliminar": _extrema_estimate(tr[free], cols["V_cas_m_s"][free]) if rec >= 8 else None,
        }
        if not math.isnan(A_pos) and A > 0 and abs(abs(A_pos) - A) > 0.3 * A:
            m.setdefault("avisos", []).append("Amplitud medida difiere > 30 % de la configurada.")
        if m["acoplamiento_lateral"]["dphi_max_deg"] > 10:
            m.setdefault("avisos", []).append("Alabeo > 10° durante la excitación: acoplamiento lateral significativo.")
        # Integrador de pitch rate antes del doublet. Con DirectActuators PX4 lo reinicia en cada
        # ciclo (FixedwingRateControl, rama sin rates): al devolver el control parte de 0 y, si
        # sostenía parte del trim, aparece un transitorio que contamina la recuperación.
        if rcs is not None and "pitchspeed_integ" in rcs:
            mi = (ts(rcs) >= t0 - 1.0) & (ts(rcs) < t0)
            if mi.any():
                I = float(np.mean(rcs["pitchspeed_integ"][mi]))
                imax = px4_param("FW_PR_IMAX", t0) or 0.0
                trim_p = px4_param("TRIM_PITCH", t0)
                v_trim = px4_param("FW_AIRSPD_TRIM", t0)
                scale = (v_trim / trim["V_cas_m_s"]) ** 2 if (px4_param("FW_ARSP_SCALE_EN", t0) and v_trim
                                                             and trim["V_cas_m_s"] > 1) else 1.0
                m["integrador_pitch_pre"] = {"valor": round(I, 3), "FW_PR_IMAX": round(float(imax), 4),
                                             "TRIM_PITCH": None if trim_p is None else round(float(trim_p), 4),
                                             "par_equivalente": round(I * scale, 3)}
                if abs(I) > 0.15 or (imax and abs(I) >= 0.9 * imax):
                    sug = f"; TRIM_PITCH ≈ {trim_p + I * scale:.2f}" if trim_p is not None else ""
                    m.setdefault("avisos", []).append(
                        f"Integrador de pitch = {I:+.2f}{' (SATURADO)' if imax and abs(I) >= 0.9 * imax else ''} antes "
                        f"del doublet: PX4 lo reinicia al salir de DirectActuators y la recuperación arranca con un "
                        f"transitorio del controlador. Ajustar el trim para que sea ≈ 0{sug}.")
        results.append(m)

        # figura del doublet
        fig, axs = plt.subplots(6, 1, figsize=(9, 12), sharex=True)
        axs[0].step(tr, cols["delta_e_norm"], where="post", color="#2a78d6"); axs[0].set_ylabel("δe [norm]")
        axs[1].plot(tr, cols["q_rad_s"], color="#2a78d6"); axs[1].set_ylabel("q [rad/s]")
        axs[2].plot(tr, np.degrees(cols["theta_rad"]), label="θ", color="#2a78d6")
        axs[2].plot(tr, np.degrees(cols["alpha_est_rad"]), label="α≈θ−γ", color="#eb6834"); axs[2].set_ylabel("[deg]"); axs[2].legend(loc="upper right")
        axs[3].plot(tr, cols["V_cas_m_s"], color="#2a78d6"); axs[3].set_ylabel("V [m/s]")
        axs[4].plot(tr, cols["h_m"], color="#2a78d6"); axs[4].set_ylabel("h [m]")
        axs[5].plot(tr, cols["p_rad_s"], label="p [rad/s]", color="#2a78d6")
        axs[5].plot(tr, cols["phi_rad"], label="φ [rad]", color="#eb6834"); axs[5].set_ylabel("lateral"); axs[5].legend(loc="upper right")
        for a in axs:
            a.axvspan(0, 2 * T, color="0.85", lw=0); a.grid(alpha=0.3)
        axs[-1].set_xlabel("t − t0 [s]")
        fig.suptitle(f"Doublet {n} (t0 = {t0:.2f} s del log) — sombreado: excitación")
        fig.tight_layout(); fig.savefig(out_dir / "figures" / f"doublet_{n}.png", dpi=110); plt.close(fig)

    # figura general
    fig, axs = plt.subplots(3, 1, figsize=(10, 7), sharex=True)
    axs[0].plot(t_asp, V, color="#2a78d6"); axs[0].set_ylabel("V [m/s]")
    axs[1].plot(t_lp, h, color="#2a78d6"); axs[1].set_ylabel("h [m]")
    axs[2].step(t_sv, de, where="post", color="#2a78d6"); axs[2].set_ylabel(f"servo {idx} [norm]")
    for a in axs:
        for (wa, wb) in windows:
            a.axvspan(wa, wb, color="0.88", lw=0)
        for d in doublets:
            a.axvline(d["t0"], color="#eb6834", lw=1)
        a.grid(alpha=0.3)
    axs[-1].set_xlabel("t [s] desde el inicio del log")
    fig.suptitle("Vuelo completo — gris: StepTest activo; naranja: doublets detectados")
    fig.tight_layout(); fig.savefig(out_dir / "figures" / "overview.png", dpi=110); plt.close(fig)

    if windows and not doublets:
        warnings.append("Hubo StepTest activo pero no se detectó ningún doublet (¿enable_surface_doublet=false, "
                        "índice de servo distinto o ensayo abortado antes del STEP?).")

    # avisos por doublet también en la lista general (la interfaz muestra ésta)
    for d in results:
        warnings.extend(f"Doublet {d['doublet']}: {w}" for w in d.get("avisos", []))

    summary = {
        "ulog": ulog_path.name, "procesado": time.strftime("%Y-%m-%d %H:%M:%S"),
        "duracion_log_s": round((ulog.last_timestamp - ulog.start_timestamp) * 1e-6, 1),
        "servo_index": idx, "superficie": surface,
        "frecuencias_registro_hz": rates, "ventanas_steptest_s": [[round(a, 2), round(b, 2)] for a, b in windows],
        "doublets": results, "avisos": warnings,
        "SDLOG_PROFILE": ulog.initial_parameters.get("SDLOG_PROFILE"),
        "csv_intervalo_s": None if span_us is None else [round((span_us[0] - t0_us) * 1e-6, 1),
                                                          round((span_us[1] - t0_us) * 1e-6, 1)],
        **meta,
    }
    (out_dir / "analysis" / "summary.json").write_text(json.dumps(summary, indent=2, ensure_ascii=False), encoding="utf-8")
    (out_dir / "LEEME.txt").write_text(README_TXT, encoding="utf-8")
    return summary


def make_zip(folder: Path) -> Path:
    zpath = folder.parent / f"{folder.name}.zip"
    with zipfile.ZipFile(zpath, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for f in sorted(folder.rglob("*")):
            if f.is_file():
                z.write(f, Path(folder.name) / f.relative_to(folder))
    return zpath


README_TXT = """Ensayo procesado por FlightMode Studio
======================================

ulog/            ULog original de PX4.
csv/             Tópicos relevantes del ULog, sólo del vuelo ± 5 s (en el aire; csv_intervalo_s en
                 summary.json). Columna t_s = segundos desde el inicio del log (reloj de PX4, una
                 sola base de tiempo); 'timestamp' en microsegundos. El ULog completo está en ulog/.
analysis/        doublet_<k>.csv: señales remuestreadas a 50 Hz alrededor de cada doublet
                 (t_rel_s = 0 al inicio de la excitación, de -3 s a 2*T_half + recuperación + 5 s).
                 summary.json: ventanas StepTest, doublets, métricas y avisos.
figures/         overview.png y doublet_<k>.png.
metadata.txt     Notas, checklist y parámetros del YAML al procesar.

Columnas de doublet_<k>.csv
  delta_e_norm   comando normalizado del servo excitado (actuator_servos, orden cero)
  p,q,r_rad_s    velocidad angular en ejes cuerpo FRD (vehicle_angular_velocity)
  phi,theta,psi  ángulos de Euler [rad] a partir del cuaternión de vehicle_attitude
  V_cas_m_s      velocidad calibrada (airspeed_validated)
  h_m            altura = -z de vehicle_local_position (NED)
  gamma_rad      ángulo de trayectoria = atan2(-vz, sqrt(vx^2 + vy^2))
  alpha_est_rad  ESTIMACIÓN alpha ≈ theta - gamma: válida con viento nulo, alas niveladas y
                 beta pequeño. No es una medición de ángulo de ataque.
  ax,az_m_s2     aceleración específica en ejes cuerpo (vehicle_acceleration)

Métricas preliminares (summary.json)
  periodo_corto_preliminar / fugoide_preliminar: omega_n y zeta por extremos sucesivos de la
  respuesta tras el doublet (q para el periodo corto; V para el fugoide si la recuperación
  >= 8 s). OJO: en la recuperación vuelven los controladores de PX4, así que es respuesta en
  LAZO CERRADO; suele estar muy amortiguada y entonces no hay 3 extremos alternos (null).
  Son una primera aproximación; la identificación formal requiere el modelo y el método del
  manual (error de ecuación / error de salida).
"""

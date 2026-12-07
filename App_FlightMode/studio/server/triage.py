"""Revisión rápida de un vuelo (ULog): ¿qué pasó? — modos, RC, velocidad contra pérdida, actitud.

Resume lo que hubo que revisar a mano tras los choques del 23 oct: si hubo pérdida de RC,
failsafe, velocidad por debajo de la de pérdida, alabeo/cabeceo extremos, detector de fallas,
batería y mensajes de PX4. Escribe <stem>.json y <stem>.png en la carpeta indicada.
"""
from __future__ import annotations

import json
import math
from pathlib import Path

import numpy as np

NAV = {0: "MANUAL", 1: "ALTCTL", 2: "POSCTL", 3: "MISSION", 4: "LOITER", 5: "RTL", 10: "ACRO", 12: "DESCEND",
       13: "TERMINATION", 14: "OFFBOARD", 15: "STAB", 17: "TAKEOFF", 18: "LAND", 19: "FOLLOW", 20: "PRECLAND",
       21: "ORBIT", 22: "VTOL_TAKEOFF", **{23 + k: f"EXTERNO{k + 1}" for k in range(8)}}
KEYWORDS = ("ailsafe", "RC ", "manual control", "Manual control", "Takeoff", "Landing", "crash", "Critical",
            "Disarm", "Armed", "mode", "unresponsive", "No response")


def _ds(u, name):
    ds = [d for d in u.data_list if d.name == name]
    return sorted(ds, key=lambda d: d.multi_id)[0].data if ds else None


def _intervals(t, mask):
    out, start = [], None
    for ti, m in zip(t, mask):
        if m and start is None:
            start = ti
        elif not m and start is not None:
            out.append((float(start), float(ti))); start = None
    if start is not None:
        out.append((float(start), float(t[-1])))
    return out


def triage(ulog_path: Path, out_dir: Path) -> dict:
    from pyulog import ULog
    u = ULog(str(ulog_path))
    t0 = u.start_timestamp
    T = lambda d: (d["timestamp"].astype(np.int64) - int(t0)) / 1e6  # noqa: E731
    P = u.initial_parameters
    v_stall = float(P.get("FW_AIRSPD_STALL", 0) or 0)
    v_min = float(P.get("FW_AIRSPD_MIN", 0) or 0)
    alerts: list[str] = []
    s: dict = {"ulog": ulog_path.name, "duracion_s": round((u.last_timestamp - t0) / 1e6, 1),
               "FW_AIRSPD_STALL": v_stall or None, "FW_AIRSPD_MIN": v_min or None}

    # vuelos (detector de aterrizaje)
    ld = _ds(u, "vehicle_land_detected")
    air = []
    if ld is not None:
        air = [(a, b) for a, b in _intervals(T(ld), ld["landed"] == 0) if b - a > 0.5]
    s["vuelos"] = [{"despegue_s": round(a, 1), "aterrizaje_s": round(b, 1), "duracion_s": round(b - a, 1)} for a, b in air]
    in_air = (lambda t: np.zeros_like(t, dtype=bool)) if not air else \
        (lambda t: np.any([(t >= a) & (t <= b) for a, b in air], axis=0))

    # modos y failsafe
    vs = _ds(u, "vehicle_status")
    modes, fs_times = [], []
    if vs is not None:
        prev = None
        for t, n, arm, fs in zip(T(vs), vs["nav_state"], vs["arming_state"], vs["failsafe"]):
            key = (int(n), int(arm), int(fs))
            if key != prev:
                modes.append({"t_s": round(max(float(t), 0.0), 1), "modo": NAV.get(int(n), str(n)),
                              "armado": int(arm) == 2, "failsafe": bool(fs)})
                if fs and (prev is None or not prev[2]):
                    fs_times.append(round(max(float(t), 0.0), 1))
                prev = key
    s["modos"] = modes[:80]
    if fs_times:
        alerts.append(f"Failsafe de PX4 activado en t = {', '.join(map(str, fs_times))} s")

    # RC
    rc = _ds(u, "input_rc")
    if rc is not None:
        lost = bool(rc["rc_lost"].any())
        s["rc"] = {"perdido": lost, "tramas_perdidas": int(rc["rc_lost_frame_count"].max()),
                   "tramas_totales": int(rc["rc_total_frame_count"].max())}
        if lost:
            i = int(np.argmax(rc["rc_lost"] > 0))
            alerts.append(f"Pérdida de RC (input_rc.rc_lost) en t = {T(rc)[i]:.1f} s")
    ff = _ds(u, "failsafe_flags")
    if ff is not None and "manual_control_signal_lost" in ff and ff["manual_control_signal_lost"].any():
        i = int(np.argmax(ff["manual_control_signal_lost"] > 0))
        alerts.append(f"PX4 marcó manual_control_signal_lost en t = {T(ff)[i]:.1f} s")

    # velocidad aerodinámica en el aire
    asv = _ds(u, "airspeed_validated")
    if asv is not None and air:
        ta, cas = T(asv), asv["calibrated_airspeed_m_s"].astype(float)
        m = in_air(ta)
        valid = m & np.isfinite(cas)
        if m.any() and not valid.any():
            alerts.append("airspeed_validated inválida (NaN) durante todo el vuelo: revisar pitot/calibración")
        if valid.any():
            i = int(np.nanargmin(np.where(valid, cas, np.nan)))
            s["cas_aire"] = {"min": round(float(cas[i]), 1), "t_min_s": round(float(ta[i]), 1),
                             "mediana": round(float(np.median(cas[valid])), 1)}
            if v_stall:
                below = valid & (cas < v_stall)
                dt = float(np.median(np.diff(ta))) if len(ta) > 1 else 0.1
                secs = round(float(below.sum()) * dt, 1)
                s["cas_aire"]["s_bajo_pérdida"] = secs
                if secs >= 0.5:
                    first = float(ta[below][0])
                    alerts.append(f"CAS por debajo de FW_AIRSPD_STALL = {v_stall:g} m/s durante {secs} s "
                                  f"(desde t = {first:.1f} s; mínimo {cas[i]:.1f} m/s): vuelo en pérdida")

    # actitud en el aire
    att = _ds(u, "vehicle_attitude")
    if att is not None and air:
        q = [att[f"q[{k}]"].astype(float) for k in range(4)]
        roll = np.degrees(np.arctan2(2 * (q[0] * q[1] + q[2] * q[3]), 1 - 2 * (q[1] ** 2 + q[2] ** 2)))
        pitch = np.degrees(np.arcsin(np.clip(2 * (q[0] * q[2] - q[3] * q[1]), -1, 1)))
        tt = T(att); m = in_air(tt)
        if m.any():
            ir, ip = int(np.argmax(np.abs(roll) * m)), int(np.argmax(np.abs(pitch) * m))
            s["actitud_aire"] = {"roll_max_deg": round(float(abs(roll[ir])), 0), "t_roll_s": round(float(tt[ir]), 1),
                                 "pitch_max_deg": round(float(abs(pitch[ip])), 0), "t_pitch_s": round(float(tt[ip]), 1)}
            if abs(roll[ir]) > 60:
                alerts.append(f"|Alabeo| de {abs(roll[ir]):.0f}° en t = {tt[ir]:.1f} s (pérdida de control)")
            if abs(pitch[ip]) > 45:
                alerts.append(f"|Cabeceo| de {abs(pitch[ip]):.0f}° en t = {tt[ip]:.1f} s")

    # descenso / impacto
    lp = _ds(u, "vehicle_local_position")
    if lp is not None and air:
        tl = T(lp); m = in_air(tl)
        if m.any():
            vz = lp["vz"].astype(float)
            iv = int(np.argmax(vz * m))
            s["descenso_max_m_s"] = round(float(vz[iv]), 1)
            s["altura_aire_m"] = [round(float(np.min(-lp["z"][m])), 0), round(float(np.max(-lp["z"][m])), 0)]
            if vz[iv] > 8:
                alerts.append(f"Descenso de {vz[iv]:.1f} m/s en t = {tl[iv]:.1f} s (posible impacto)")

    fd = _ds(u, "failure_detector_status")
    if fd is not None:
        flags = [k for k in fd if k.startswith("fd_") and fd[k].any()]
        if flags:
            s["detector_fallas"] = {k: round(float(T(fd)[np.argmax(fd[k] > 0)]), 1) for k in flags}
            alerts.append("Detector de fallas: " + ", ".join(f"{k} en t = {v} s" for k, v in s["detector_fallas"].items()))

    bs = _ds(u, "battery_status")
    if bs is not None and len(bs["voltage_v"]):
        v = bs["voltage_v"].astype(float); v = v[v > 1]
        if len(v):
            s["bateria"] = {"v_max": round(float(v.max()), 2), "v_min": round(float(v.min()), 2),
                            "i_max_a": round(float(bs["current_a"].max()), 1)}

    msgs = []
    for m in u.logged_messages:
        lvl = int(m.log_level) - 48 if m.log_level >= 48 else int(m.log_level)
        if lvl <= 4 or any(k in m.message for k in KEYWORDS):
            msgs.append({"t_s": round(max((m.timestamp - t0) / 1e6, 0.0), 1), "nivel": lvl, "texto": m.message.strip()})
    s["mensajes"] = msgs[:60]
    s["alertas"] = alerts
    s["veredicto"] = ("sin vuelo (siempre en tierra)" if not air else
                      "revisar: " + str(len(alerts)) + " alerta(s)" if alerts else "vuelo sin anomalías detectadas")

    out_dir.mkdir(parents=True, exist_ok=True)
    stem = ulog_path.stem
    if air:
        _figure(u, T, air, v_stall, out_dir / f"{stem}.png")
        s["figura"] = f"{stem}.png"
    (out_dir / f"{stem}.json").write_text(json.dumps(s, indent=2, ensure_ascii=False), encoding="utf-8")
    return s


def _figure(u, T, air, v_stall, path: Path) -> None:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    a, b = air[0][0] - 5, air[-1][1] + 3
    sel = lambda t: (t >= a) & (t <= b)  # noqa: E731
    fig, ax = plt.subplots(5, 1, figsize=(10, 12), sharex=True)
    mc = _ds(u, "manual_control_setpoint")
    if mc is not None:
        t = T(mc); m = sel(t)
        for k, lab in (("roll", "stick alabeo"), ("pitch", "stick cabeceo"), ("yaw", "stick guiñada"), ("throttle", "acelerador")):
            if k in mc:
                ax[0].plot(t[m], mc[k][m], label=lab)
        ax[0].legend(ncol=4, fontsize=8)
    ax[0].set_ylabel("RC")
    sv, mo = _ds(u, "actuator_servos"), _ds(u, "actuator_motors")
    if sv is not None:
        t = T(sv); m = sel(t)
        for i in range(4):
            k = f"control[{i}]"
            if k in sv and np.isfinite(sv[k][m]).any():
                ax[1].plot(t[m], sv[k][m], label=f"servo {i}")
    if mo is not None:
        t = T(mo); m = sel(t)
        ax[1].plot(t[m], mo["control[0]"][m], "k", label="motor")
    ax[1].set_ylabel("salidas"); ax[1].legend(ncol=5, fontsize=8)
    att = _ds(u, "vehicle_attitude")
    if att is not None:
        q = [att[f"q[{k}]"].astype(float) for k in range(4)]; t = T(att); m = sel(t)
        ax[2].plot(t[m], np.degrees(np.arctan2(2 * (q[0] * q[1] + q[2] * q[3]), 1 - 2 * (q[1] ** 2 + q[2] ** 2)))[m], label="alabeo")
        ax[2].plot(t[m], np.degrees(np.arcsin(np.clip(2 * (q[0] * q[2] - q[3] * q[1]), -1, 1)))[m], label="cabeceo")
        ax[2].legend(fontsize=8)
    ax[2].set_ylabel("°")
    asv, lp = _ds(u, "airspeed_validated"), _ds(u, "vehicle_local_position")
    if asv is not None:
        t = T(asv); m = sel(t); ax[3].plot(t[m], asv["calibrated_airspeed_m_s"][m], label="CAS")
    if lp is not None:
        t = T(lp); m = sel(t)
        ax[3].plot(t[m], np.hypot(lp["vx"], lp["vy"])[m], label="vel. suelo")
        ax[4].plot(t[m], -lp["z"][m], label="altura")
    if v_stall:
        ax[3].axhline(v_stall, color="r", ls="--", lw=1, label="FW_AIRSPD_STALL")
    ax[3].set_ylabel("m/s"); ax[3].legend(fontsize=8)
    ax[4].set_ylabel("m"); ax[4].set_xlabel("t [s] desde el inicio del log")
    for x in ax:
        x.grid(alpha=0.3)
        for (p, q_) in air:
            x.axvspan(p, q_, color="0.93", lw=0)
    fig.suptitle(f"{path.stem} — gris: en el aire")
    fig.tight_layout(); fig.savefig(path, dpi=100); plt.close(fig)


if __name__ == "__main__":   # uso: python3 -m server.triage log.ulg [carpeta_salida]
    import sys
    r = triage(Path(sys.argv[1]), Path(sys.argv[2] if len(sys.argv) > 2 else "."))
    print(json.dumps({k: r[k] for k in ("veredicto", "alertas", "vuelos")}, indent=2, ensure_ascii=False))

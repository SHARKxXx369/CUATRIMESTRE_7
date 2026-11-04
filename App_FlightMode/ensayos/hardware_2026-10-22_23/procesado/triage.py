"""Resumen rápido de ULogs: vuelo, modos, failsafes, mensajes, actitud.
uso: python triage.py <log.ulg> [...] [--full]"""
import sys, numpy as np
from pyulog import ULog

NAV = {0:"MANUAL",1:"ALTCTL",2:"POSCTL",3:"MISSION",4:"LOITER",5:"RTL",10:"ACRO",12:"DESCEND",
       13:"TERMINATION",14:"OFFBOARD",15:"STAB",17:"TAKEOFF",18:"LAND",19:"FOLLOW",20:"PRECLAND",
       21:"ORBIT",22:"VTOL_TO"}
for k in range(8): NAV[23+k] = f"EXT{k+1}"
full = "--full" in sys.argv

def ds(u, name, i=0):
    try: return u.get_dataset(name, i).data
    except Exception: return None

for path in [a for a in sys.argv[1:] if not a.startswith("--")]:
    u = ULog(path)
    t0 = u.start_timestamp
    T = lambda t: (np.asarray(t) - t0) / 1e6
    dur = (u.last_timestamp - t0) / 1e6
    print("=" * 100); print(path.split("\\")[-1], f"dur {dur:.0f} s")
    ld = ds(u, "vehicle_land_detected")
    air = None
    if ld is not None:
        lnd = ld["landed"]; ch = np.flatnonzero(np.diff(lnd.astype(int)))
        evs = [(T(ld["timestamp"][c+1]), "despega" if lnd[c+1] == 0 else "aterriza") for c in ch]
        print("  land:", ", ".join(f"{t:.1f}s {e}" for t, e in evs) or ("siempre en tierra" if lnd[0] else "siempre en aire"))
        if (lnd == 0).any(): air = (T(ld["timestamp"][lnd == 0][0]), T(ld["timestamp"][lnd == 0][-1]))
    vs = ds(u, "vehicle_status")
    if vs is not None:
        prev = None; seq = []
        for t, n, a, fs in zip(vs["timestamp"], vs["nav_state"], vs["arming_state"], vs["failsafe"]):
            key = (n, a, fs)
            if key != prev:
                seq.append(f"{T(t):.1f}s {NAV.get(int(n), n)}{' ARM' if a == 2 else ''}{' FS' if fs else ''}")
                prev = key
        print("  modos:", " | ".join(seq[:60]))
    if air is None and not full: continue
    lo, hi = air if air else (0, dur)
    va = ds(u, "vehicle_attitude")
    if va is not None:
        q = np.vstack([va[f"q[{i}]"] for i in range(4)]).T; tt = T(va["timestamp"])
        w, x, y, z = q.T
        roll = np.degrees(np.arctan2(2*(w*x+y*z), 1-2*(x*x+y*y))); pitch = np.degrees(np.arcsin(np.clip(2*(w*y-z*x), -1, 1)))
        m = (tt >= lo) & (tt <= hi)
        if m.any():
            ir = np.argmax(np.abs(roll[m])); ip = np.argmax(np.abs(pitch[m]))
            print(f"  actitud en aire: |roll|max {abs(roll[m][ir]):.0f}° @{tt[m][ir]:.1f}s  |pitch|max {abs(pitch[m][ip]):.0f}° @{tt[m][ip]:.1f}s")
    asv = ds(u, "airspeed_validated")
    if asv is not None:
        tt = T(asv["timestamp"]); m = (tt >= lo) & (tt <= hi)
        if m.any(): print(f"  airspeed CAS en aire: min {asv['calibrated_airspeed_m_s'][m].min():.1f} med {np.median(asv['calibrated_airspeed_m_s'][m]):.1f} max {asv['calibrated_airspeed_m_s'][m].max():.1f} m/s")
    lp = ds(u, "vehicle_local_position")
    if lp is not None:
        tt = T(lp["timestamp"]); m = (tt >= lo) & (tt <= hi)
        if m.any(): print(f"  altura (−z) en aire: {(-lp['z'][m]).min():.0f}..{(-lp['z'][m]).max():.0f} m   v_z max bajada {lp['vz'][m].max():.1f} m/s")
    bs = ds(u, "battery_status")
    if bs is not None and len(bs["voltage_v"]):
        v = bs["voltage_v"]; print(f"  batería: {v.max():.2f} → min {v[v > 1].min() if (v > 1).any() else 0:.2f} V, I max {bs['current_a'].max():.0f} A")
    ff = ds(u, "failsafe_flags")
    if ff is not None:
        flags = [k for k in ff.keys() if k not in ("timestamp",) and ff[k].dtype != np.float32 and ff[k].any() and k != "mode_req_angular_velocity"]
        flags = [k for k in flags if not k.startswith("mode_req") ]
        out = []
        for k in flags:
            i = np.flatnonzero(ff[k])[0]; out.append(f"{k}@{T(ff['timestamp'][i]):.1f}s")
        print("  failsafe_flags activos:", ", ".join(out) or "ninguno")
    mc = ds(u, "manual_control_setpoint")
    if mc is not None:
        tt = T(mc["timestamp"]); g = np.diff(tt); i = np.argmax(g) if len(g) else 0
        print(f"  RC manual_control: {len(tt)} muestras, mayor hueco {g.max() if len(g) else 0:.2f}s @{tt[i]:.1f}s")
    fd = ds(u, "failure_detector_status")
    if fd is not None:
        ks = [k for k in fd.keys() if k.startswith("fd_") and fd[k].any()]
        if ks: print("  failure_detector:", ", ".join(f"{k}@{T(fd['timestamp'][np.flatnonzero(fd[k])[0]]):.1f}s" for k in ks))
    msgs = [(T(m.timestamp), m.log_level, m.message) for m in u.logged_messages]
    imp = [x for x in msgs if x[1] <= 4 or any(s in x[2] for s in ("ailsafe","mode","Mode","RC","ext","Manual","Takeoff","land","Land","crash","Critical"))]
    print("  mensajes:")
    for t, l, s in imp[:80]:
        print(f"    {t:7.1f}s [{l}] {s}")

"""Serie temporal alrededor de un intervalo: RC, servos, motor, actitud, tasas.
uso: python detalle.py log.ulg t_ini t_fin [paso_s] [png]"""
import sys, numpy as np
from pyulog import ULog
import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt

u = ULog(sys.argv[1]); a, b = float(sys.argv[2]), float(sys.argv[3])
step = float(sys.argv[4]) if len(sys.argv) > 4 else 0.5
png = sys.argv[5] if len(sys.argv) > 5 else None
t0 = u.start_timestamp
def g(n, i=0):
    try: d = u.get_dataset(n, i).data; return (d["timestamp"].astype(np.int64) - t0) / 1e6, d
    except Exception: return None, None
def at(t, d, k, tq):
    return np.interp(tq, t, d[k].astype(float)) if t is not None and k in d else np.full_like(tq, np.nan)

tq = np.arange(a, b, step)
tm, mc = g("manual_control_setpoint")
ts, sv = g("actuator_servos")
tmo, mo = g("actuator_motors")
ta, at_ = g("vehicle_attitude")
tr, rt = g("vehicle_angular_velocity")
tl, lp = g("vehicle_local_position")
tas, asv = g("airspeed_validated")
tsa, sa = g("airspeed")
q = np.vstack([at_[f"q[{i}]"] for i in range(4)]).T; w, x, y, z = q.T
roll = np.degrees(np.arctan2(2*(w*x+y*z), 1-2*(x*x+y*y))); pitch = np.degrees(np.arcsin(np.clip(2*(w*y-z*x), -1, 1)))
yaw = np.degrees(np.arctan2(2*(w*z+x*y), 1-2*(y*y+z*z)))
R = lambda arr: np.interp(tq, ta, arr)
gs = np.hypot(at(tl, lp, "vx", tq), at(tl, lp, "vy", tq))
cols = {
 "rcRoll": at(tm, mc, "roll", tq), "rcPitch": at(tm, mc, "pitch", tq), "rcYaw": at(tm, mc, "yaw", tq), "rcThr": at(tm, mc, "throttle", tq),
 "s0": at(ts, sv, "control[0]", tq), "s1": at(ts, sv, "control[1]", tq), "s2": at(ts, sv, "control[2]", tq), "s3": at(ts, sv, "control[3]", tq),
 "mot": at(tmo, mo, "control[0]", tq),
 "roll": R(roll), "pitch": R(pitch), "yaw": R(yaw),
 "p": np.degrees(at(tr, rt, "xyz[0]", tq)), "q": np.degrees(at(tr, rt, "xyz[1]", tq)), "r": np.degrees(at(tr, rt, "xyz[2]", tq)),
 "alt": -at(tl, lp, "z", tq), "vz": at(tl, lp, "vz", tq), "gs": gs,
 "ias_raw": at(tsa, sa, "indicated_airspeed_m_s", tq),
}
print("t     " + " ".join(f"{k:>7}" for k in cols))
for i, t in enumerate(tq):
    print(f"{t:5.1f} " + " ".join(f"{cols[k][i]:7.2f}" for k in cols))
if png:
    fig, ax = plt.subplots(5, 1, figsize=(11, 13), sharex=True)
    m = lambda t: (t >= a) & (t <= b)
    for k, lab in (("roll", "stick roll"), ("pitch", "stick pitch"), ("yaw", "stick yaw"), ("throttle", "throttle")):
        ax[0].plot(tm[m(tm)], mc[k][m(tm)], label=lab)
    ax[0].set_ylabel("RC (−1..1)"); ax[0].legend(ncol=4, fontsize=8)
    for i in range(4):
        k = f"control[{i}]"
        if k in sv and np.isfinite(sv[k]).any(): ax[1].plot(ts[m(ts)], sv[k][m(ts)], label=f"servo {i+1}")
    ax[1].plot(tmo[m(tmo)], mo["control[0]"][m(tmo)], "k", label="motor")
    ax[1].set_ylabel("salidas"); ax[1].legend(ncol=5, fontsize=8)
    ax[2].plot(ta[m(ta)], roll[m(ta)], label="roll"); ax[2].plot(ta[m(ta)], pitch[m(ta)], label="pitch"); ax[2].set_ylabel("actitud (°)"); ax[2].legend(fontsize=8)
    for i, lab in enumerate("pqr"): ax[3].plot(tr[m(tr)], np.degrees(rt[f"xyz[{i}]"][m(tr)]), label=lab)
    ax[3].set_ylabel("tasas (°/s)"); ax[3].legend(fontsize=8)
    ax[4].plot(tl[m(tl)], -lp["z"][m(tl)], label="altura (m)"); ax[4].plot(tq, gs, label="vel. suelo (m/s)")
    ax[4].set_ylabel("m, m/s"); ax[4].legend(fontsize=8); ax[4].set_xlabel("t (s)")
    for x in ax: x.grid(alpha=.3)
    fig.tight_layout(); fig.savefig(png, dpi=110); print("png", png)

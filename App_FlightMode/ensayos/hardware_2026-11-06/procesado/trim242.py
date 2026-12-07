"""Trim de superficies en vuelo nivelado, viento y velocidad (log 242)."""
import sys
import numpy as np
from pyulog import ULog

u = ULog(sys.argv[1]); t0 = u.start_timestamp
D = lambda n: next(d.data for d in u.data_list if d.name == n)
T = lambda d: (d["timestamp"].astype(np.int64) - t0) / 1e6
sv, at, av, asv, lp, mo, mc = (D(n) for n in ("actuator_servos", "vehicle_attitude", "vehicle_angular_velocity",
                                              "airspeed_validated", "vehicle_local_position", "actuator_motors",
                                              "manual_control_setpoint"))
g = np.arange(50, 255, 0.1)   # en el aire, sin lanzamiento ni aproximación final
I = lambda d, k: np.interp(g, T(d), d[k].astype(float))
q = [I(at, f"q[{k}]") for k in range(4)]
roll = np.degrees(np.arctan2(2 * (q[0] * q[1] + q[2] * q[3]), 1 - 2 * (q[1] ** 2 + q[2] ** 2)))
p = np.degrees(I(av, "xyz[0]")); r = np.degrees(I(av, "xyz[2]"))
cas = I(asv, "calibrated_airspeed_m_s")
s0, s1, s2 = I(sv, "control[0]"), I(sv, "control[1]"), I(sv, "control[2]")
mot = I(mo, "control[0]"); stick_roll = I(mc, "roll")
lvl = (np.abs(roll) < 5) & (np.abs(p) < 8) & (np.abs(r) < 8) & (cas > 9)
print(f"tramos nivelados: {lvl.sum() / 10:.0f} s de {len(g) / 10:.0f} s")
print(f"  alerón (servo 0): mediana {np.median(s0[lvl]):+.2f}  (p25 {np.percentile(s0[lvl], 25):+.2f}, p75 {np.percentile(s0[lvl], 75):+.2f})")
print(f"  elevador (servo 1): mediana {np.median(s1[lvl]):+.2f}")
print(f"  timón (servo 2): mediana {np.median(s2[lvl]):+.2f}")
print(f"  stick alabeo del piloto: mediana {np.median(stick_roll[lvl]):+.2f}   motor {np.median(mot[lvl]):.2f}")
print(f"todo el tramo: alabeo medio {np.mean(roll):+.1f} deg (derecha +), stick alabeo medio {np.mean(stick_roll):+.2f}")
print(f"CAS en el tramo: mediana {np.median(cas):.1f}, p5 {np.percentile(cas, 5):.1f}, mín {cas.min():.1f} m/s; "
      f"tiempo < 9 m/s: {(cas < 9).sum() / 10:.0f} s, < 8 m/s: {(cas < 8).sum() / 10:.0f} s")
try:
    w = D("wind")
    m = (T(w) > 50) & (T(w) < 255)
    wn, we = w["windspeed_north"][m], w["windspeed_east"][m]
    sp = np.hypot(wn, we); dirn = (np.degrees(np.arctan2(-we, -wn)) + 360) % 360
    print(f"viento EKF: {np.median(sp):.1f} m/s (p90 {np.percentile(sp, 90):.1f}) desde {np.median(dirn):.0f}°")
except StopIteration:
    print("sin tópico wind")
P = u.initial_parameters
print("params:", {k: P.get(k) for k in ("FW_AIRSPD_STALL", "FW_AIRSPD_MIN", "FW_AIRSPD_TRIM", "TRIM_ROLL", "TRIM_PITCH",
                                         "TRIM_YAW", "SENS_DPRES_OFF", "CA_SV_CS0_TRIM", "PWM_MAIN_MAX4", "PWM_MAIN_MIN4")})

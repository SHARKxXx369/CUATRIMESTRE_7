"""Compara lanzamientos: velocidad suelo, CAS, motor, cabeceo y alabeo en los primeros segundos."""
import sys
import numpy as np
from pyulog import ULog

D0 = r"D:\ESCUELA\UNAQ\CUATRIMESTRE_7\App_FlightMode\ensayos\hardware_2026-11-06\ulog\\"
CASES = [("234 (fallido)", "log_234_2026-11-06-19-47-18.ulg", 334.8),
         ("240 (fallido)", "log_240_2026-11-06-19-57-50.ulg", 21.7),
         ("242 (bueno)", "log_242_2026-11-06-20-04-40.ulg", 43.9)]
for label, f, tk in CASES:
    u = ULog(D0 + f); t0 = u.start_timestamp
    D = lambda n: next(d.data for d in u.data_list if d.name == n)
    T = lambda d: (d["timestamp"].astype(np.int64) - t0) / 1e6
    at, lp, asv, mo, mc = (D(n) for n in ("vehicle_attitude", "vehicle_local_position", "airspeed_validated",
                                          "actuator_motors", "manual_control_setpoint"))
    print(f"== {label}: despegue detectado t={tk} s")
    print("   t_rel  vsuelo   CAS   motor  stickP  cabeceo  alabeo   altura")
    for dt in (-1.0, 0.0, 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 5.0):
        t = tk + dt
        q = [np.interp(t, T(at), at[f"q[{k}]"]) for k in range(4)]
        roll = np.degrees(np.arctan2(2 * (q[0] * q[1] + q[2] * q[3]), 1 - 2 * (q[1] ** 2 + q[2] ** 2)))
        pitch = np.degrees(np.arcsin(np.clip(2 * (q[0] * q[2] - q[3] * q[1]), -1, 1)))
        gs = np.hypot(np.interp(t, T(lp), lp["vx"]), np.interp(t, T(lp), lp["vy"]))
        print(f"   {dt:+5.1f}  {gs:6.1f} {np.interp(t, T(asv), asv['calibrated_airspeed_m_s']):6.1f} "
              f"{np.interp(t, T(mo), mo['control[0]']):6.2f} {np.interp(t, T(mc), mc['pitch']):6.2f} "
              f"{pitch:7.1f} {roll:7.1f} {-np.interp(t, T(lp), lp['z']):7.1f}")

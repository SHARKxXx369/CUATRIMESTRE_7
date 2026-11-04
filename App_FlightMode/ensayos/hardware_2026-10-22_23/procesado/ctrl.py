"""Parámetros FW relevantes y lazo de roll (setpoints vs medido) en un intervalo.
uso: python ctrl.py log.ulg t_ini t_fin"""
import sys, re, numpy as np
from pyulog import ULog
u = ULog(sys.argv[1]); a, b = float(sys.argv[2]), float(sys.argv[3]); t0 = u.start_timestamp
P = u.initial_parameters
pat = re.compile(r"^(FW_(AIRSPD|ARSP|R|P|Y|RR|PR|YR|MAN|ACRO|PSP|RSP|THR|DTRIM|SPOILERS|W_EN|USE_AIRSPD)|ASPD_|SENS_DPRES|CBRK_AIRSPD|CA_SV|CA_AIRFRAME|PWM_MAIN_REV|PWM_MAIN_FUNC|PWM_AUX_REV|PWM_AUX_FUNC|RC_MAP|COM_RC|NAV_RCL|COM_FAIL|FD_|IMU_GYRO_CUTOFF|IMU_DGYRO|SENS_BOARD_ROT|CAL_AIR|SYS_AUTOSTART|MC_AIRMODE)")
for k in sorted(P):
    if pat.match(k): print(f"  {k:22s} {P[k]}")
ch = [(m.timestamp, m.key, m.value) for m in u.changed_parameters if m.timestamp > t0 + 1e6]
if ch: print("  cambios en vuelo:", ch[:20])
def g(n, i=0):
    try: d = u.get_dataset(n, i).data; return (d["timestamp"].astype(np.int64) - t0) / 1e6, d
    except Exception as e: return None, None
tq = np.arange(a, b, 0.25)
f = lambda t, d, k: np.interp(tq, t, d[k].astype(float)) if t is not None and k in d else np.full_like(tq, np.nan)
tas, asv = g("airspeed_validated"); trs, rs = g("vehicle_rates_setpoint"); tat, ats = g("vehicle_attitude_setpoint")
tvr, vr = g("vehicle_angular_velocity"); tts, ts_ = g("vehicle_torque_setpoint"); tcm, cm = g("vehicle_control_mode")
if tas is not None: print("  airspeed_validated campos:", [k for k in asv if "air" in k or "source" in k or "valid" in k])
q = None
if tat is not None:
    qd = np.vstack([ats[f"q_d[{i}]"] for i in range(4)]).T; w, x, y, z = qd.T
    rsp = np.degrees(np.arctan2(2*(w*x+y*z), 1-2*(x*x+y*y)))
    rsp = np.interp(tq, tat, rsp)
else: rsp = np.full_like(tq, np.nan)
print("t     CAS   TAS  src  roll_sp  p_sp    p     tq_x")
for i, t in enumerate(tq):
    print(f"{t:5.2f} {f(tas,asv,'calibrated_airspeed_m_s')[i]:5.1f} {f(tas,asv,'true_airspeed_m_s')[i]:5.1f} {f(tas,asv,'airspeed_source')[i]:4.0f} {rsp[i]:7.1f} {np.degrees(f(trs,rs,'roll')[i]):6.0f} {np.degrees(f(tvr,vr,'xyz[0]')[i]):6.0f} {f(tts,ts_,'xyz[0]')[i]:6.2f}")

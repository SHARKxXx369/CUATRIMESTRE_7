"""Mensajes de PX4 relacionados con DDS / modos externos, con hora local (GPS)."""
import sys, glob, datetime as dt
import numpy as np
from pyulog import ULog

KEYS = ("uxrce", "dds", "xrce", "egistration", "external", "ext mode", "StepTest", "mode", "Failsafe", "failsafe")
for p in sorted(glob.glob(sys.argv[1] + "/*.ulg")):
    name = p.replace("\\", "/").split("/")[-1]
    u = ULog(p, ["vehicle_gps_position", "vehicle_status"])
    g = next((d.data for d in u.data_list if d.name == "vehicle_gps_position"), None)
    boot = None
    if g is not None and (g["time_utc_usec"] > 0).any():
        m = g["time_utc_usec"] > 0
        boot = float(np.median(g["time_utc_usec"][m].astype(np.int64) - g["timestamp"][m].astype(np.int64)))
    loc = lambda ts: (dt.datetime.fromtimestamp((boot + ts) / 1e6) if boot else None)
    vs = next((d.data for d in u.data_list if d.name == "vehicle_status"), None)
    ext = int((vs["nav_state"] >= 23).sum()) if vs is not None else 0
    print(f"### {name}  muestras en modo externo: {ext}")
    for msg in u.logged_messages:
        if any(k in msg.message for k in KEYS):
            t = loc(msg.timestamp)
            print(f"   {t:%H:%M:%S} {msg.message.strip()[:150]}" if t else f"   ? {msg.message.strip()[:150]}")

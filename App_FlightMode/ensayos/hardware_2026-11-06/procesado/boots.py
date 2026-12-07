"""Hora de arranque de PX4 por ULog usando el GPS: boot_utc = time_utc_usec - timestamp."""
import sys, glob, datetime as dt
import numpy as np
from pyulog import ULog

rows = []
for p in sorted(glob.glob(sys.argv[1] + "/*.ulg")):
    name = p.replace("\\", "/").split("/")[-1]
    u = ULog(p, ["vehicle_gps_position", "sensor_gps"])
    g = next((d.data for d in u.data_list if d.name in ("vehicle_gps_position", "sensor_gps")), None)
    if g is None or not (g["time_utc_usec"] > 0).any():
        rows.append((None, name, u)); continue
    m = g["time_utc_usec"] > 0
    boot_us = float(np.median(g["time_utc_usec"][m].astype(np.int64) - g["timestamp"][m].astype(np.int64)))
    rows.append((dt.datetime.fromtimestamp(boot_us / 1e6, dt.timezone.utc), name, u))
prev = None
for boot, name, u in sorted(rows, key=lambda r: r[1]):
    if boot is None:
        print(f"{name:34s} sin hora GPS"); continue
    loc = boot - dt.timedelta(hours=6)
    s = loc + dt.timedelta(microseconds=int(u.start_timestamp)); e = loc + dt.timedelta(microseconds=int(u.last_timestamp))
    gap = "" if prev is None else f"   Δarranque {(boot - prev).total_seconds():+.1f} s"
    print(f"{name:34s} arranque PX4 {loc:%H:%M:%S.%f}"[:-3] + f" local · log {s:%H:%M:%S}–{e:%H:%M:%S}{gap}")
    prev = boot

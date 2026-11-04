"""Lista y descarga ULogs de PX4 por MAVLink (LOG_REQUEST_*).
uso: python bajar_logs.py COM3 <dir_salida> [--list] [--last N] [--ids 1,2]"""
import sys, time, os, argparse, datetime
from pymavlink import mavutil

ap = argparse.ArgumentParser()
ap.add_argument("port"); ap.add_argument("out")
ap.add_argument("--list", action="store_true")
ap.add_argument("--last", type=int, default=0)
ap.add_argument("--ids", default="")
a = ap.parse_args()

m = mavutil.mavlink_connection(a.port, baud=115200, source_system=254)
m.wait_heartbeat(timeout=10)
print("heartbeat sys", m.target_system, flush=True)

m.mav.log_request_list_send(m.target_system, m.target_component, 0, 0xFFFF)
entries = {}
t0 = time.time()
while time.time() - t0 < 5:
    msg = m.recv_match(type="LOG_ENTRY", blocking=True, timeout=1)
    if msg is None:
        if entries: break
        continue
    entries[msg.id] = msg
    t0 = time.time()
    if msg.num_logs and len(entries) >= msg.num_logs: break

for i in sorted(entries):
    e = entries[i]
    ts = datetime.datetime.utcfromtimestamp(e.time_utc).strftime("%Y-%m-%d %H:%M:%S") if e.time_utc else "sin fecha"
    print(f"id {i:4d}  {e.size/1e6:7.1f} MB  {ts} UTC", flush=True)
if a.list: sys.exit(0)

ids = [int(x) for x in a.ids.split(",") if x] or sorted(entries)[-a.last:]
os.makedirs(a.out, exist_ok=True)
CH = 90
for i in ids:
    e = entries[i]
    ts = datetime.datetime.utcfromtimestamp(e.time_utc).strftime("%Y-%m-%d-%H-%M-%S") if e.time_utc else "nodate"
    path = os.path.join(a.out, f"log_{i}_{ts}.ulg")
    buf = bytearray(e.size); got = [False] * ((e.size + CH - 1) // CH)
    tstart = time.time()
    while not all(got):
        miss = [k for k, g in enumerate(got) if not g]
        # pide el primer hueco contiguo
        k0 = miss[0]; k1 = k0
        while k1 + 1 < len(got) and not got[k1 + 1]: k1 += 1
        m.mav.log_request_data_send(m.target_system, m.target_component, i, k0 * CH, (k1 - k0 + 1) * CH)
        idle = time.time()
        while time.time() - idle < 1.0:
            d = m.recv_match(type="LOG_DATA", blocking=True, timeout=0.5)
            if d is None or d.id != i: continue
            k = d.ofs // CH
            if k < len(got) and not got[k]:
                buf[d.ofs:d.ofs + d.count] = bytes(d.data[:d.count]); got[k] = True
            idle = time.time()
            if k >= k1: break
        done = sum(got)
        if done % 2000 < 50:
            el = time.time() - tstart
            print(f"  id {i}: {100*done/len(got):5.1f}%  {done*CH/max(el,1e-3)/1e3:.0f} kB/s", flush=True)
    with open(path, "wb") as f: f.write(buf)
    print("guardado", path, flush=True)
m.mav.log_request_end_send(m.target_system, m.target_component)

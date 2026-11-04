#!/usr/bin/env python3
"""Puente ROS 2 <-> JSON (stdin/stdout) para FlightMode Studio.

Se ejecuta con el entorno ROS ya cargado (python3 del sistema + rclpy), no dentro
del servidor web.

Salida (stdout, una línea JSON por evento):
  {"topic": t, "event": "subscribed", "type": ...}
  {"topic": t, "t": epoch, "v": valor}     (muestras, limitadas a --max-hz por tópico;
                                             los cambios de valor no numérico se emiten siempre)
  {"event": "reply", "id": n, ...}          (respuesta a un comando)
  {"event": "rates", "t": epoch, "rates": {t: {"hz": f, "gap": s, "n": total}}}
                                            (cada 1 s, para los tópicos de --rate-topics:
                                             frecuencia en los últimos 3 s y mayor hueco
                                             entre mensajes; suscripción cruda, sin decodificar)

Comandos (stdin, una línea JSON):
  {"id": n, "cmd": "trigger", "service": "/step_test_node/abort", "timeout": 3}
      Llama a un std_srvs/Trigger con el cliente ya descubierto (sin el arranque
      de la CLI ros2, ~ms en lugar de segundos).
  {"id": n, "cmd": "graph", "node": "/step_test_node"}
      Suscripciones del nodo con su número de publicadores, y alternativas con
      publicador para las que no tienen (p. ej. <tópico>_v1 en PX4 v1.16+).

    python3 ros_bridge.py /step_test_node/state /step_test_node/commanded_value
"""
import argparse
import json
import queue
import sys
import threading
import time
from collections import deque

import rclpy
from rclpy.node import Node
from rclpy.qos import qos_profile_sensor_data
from rosidl_runtime_py.convert import message_to_ordereddict
from rosidl_runtime_py.utilities import get_message
from std_srvs.srv import Trigger

IGNORED_TOPICS = {"/parameter_events", "/rosout"}


def emit(obj):
    sys.stdout.write(json.dumps(obj, default=str) + "\n")
    sys.stdout.flush()


class Bridge(Node):
    def __init__(self, topics, max_hz, rate_topics=()):
        super().__init__("flightmode_studio_bridge")
        self.pending = set(topics)
        self.rate_pending = set(rate_topics)
        self.rate_stamps = {t: deque(maxlen=2000) for t in rate_topics}
        self.rate_total = {t: 0 for t in rate_topics}
        self.min_dt = 1.0 / max_hz
        self.last_t = {}
        self.last_v = {}
        self.subs = []
        self.clients_ = {}
        self.inflight = {}  # id -> (future, deadline)
        self.commands = queue.Queue()
        self.create_timer(1.0, self.discover)
        self.create_timer(0.02, self.process_commands)
        if rate_topics:
            self.create_timer(1.0, self.emit_rates)
        self.discover()

    # ---- telemetría ------------------------------------------------------------
    def discover(self):
        if not self.pending and not self.rate_pending:
            return
        types = dict(self.get_topic_names_and_types())
        for topic in list(self.rate_pending):
            if topic not in types:
                continue
            cls = get_message(types[topic][0])
            qos = qos_profile_sensor_data if topic.startswith("/fmu/") else 10
            # raw=True: sólo se cuentan llegadas, sin deserializar (barato en la Pi)
            self.subs.append(self.create_subscription(cls, topic, lambda m, t=topic: self.on_rate(t), qos, raw=True))
            self.rate_pending.discard(topic)
        for topic in list(self.pending):
            if topic not in types:
                continue
            type_name = types[topic][0]
            cls = get_message(type_name)
            qos = qos_profile_sensor_data if topic.startswith("/fmu/") else 10
            self.subs.append(
                self.create_subscription(cls, topic, lambda m, t=topic: self.on_msg(t, m), qos)
            )
            self.pending.discard(topic)
            emit({"topic": topic, "event": "subscribed", "type": type_name})

    def on_msg(self, topic, msg):
        value = msg.data if hasattr(msg, "data") else message_to_ordereddict(msg)
        now = time.monotonic()
        numeric = isinstance(value, (int, float)) and not isinstance(value, bool)
        changed = not numeric and value != self.last_v.get(topic)
        if not changed and now - self.last_t.get(topic, 0.0) < self.min_dt:
            return
        self.last_t[topic] = now
        self.last_v[topic] = value
        emit({"topic": topic, "t": time.time(), "v": value})

    def on_rate(self, topic):
        self.rate_stamps[topic].append(time.monotonic())
        self.rate_total[topic] += 1

    def emit_rates(self):
        now = time.monotonic()
        out = {}
        for topic, st in self.rate_stamps.items():
            if topic in self.rate_pending:
                out[topic] = {"hz": None, "gap": None, "n": 0}   # aún no aparece en el grafo
                continue
            recent = [x for x in st if now - x <= 3.0]
            gap = now - st[-1] if st else None
            if len(recent) > 1:
                gaps = [b - a for a, b in zip(recent, recent[1:])]
                gap = max(max(gaps), now - recent[-1])
            out[topic] = {"hz": round(len(recent) / 3.0, 2), "gap": None if gap is None else round(gap, 2),
                          "n": self.rate_total[topic]}
        emit({"event": "rates", "t": time.time(), "rates": out})

    # ---- comandos (se ejecutan en el hilo del executor) ---------------------------
    def process_commands(self):
        while True:
            try:
                cmd = self.commands.get_nowait()
            except queue.Empty:
                break
            try:
                handler = {"trigger": self.cmd_trigger, "graph": self.cmd_graph}[cmd.get("cmd")]
                handler(cmd)
            except Exception as e:  # nunca tumbar el puente por un comando
                emit({"event": "reply", "id": cmd.get("id"), "ok": False, "message": f"{type(e).__name__}: {e}"})
        now = time.monotonic()
        for cid, (future, deadline) in list(self.inflight.items()):
            if future.done():
                del self.inflight[cid]
                res = future.result()
                emit({"event": "reply", "id": cid, "ok": bool(res.success), "message": res.message})
            elif now > deadline:
                del self.inflight[cid]
                future.cancel()
                emit({"event": "reply", "id": cid, "ok": False, "message": "Sin respuesta del servicio (timeout)"})

    def cmd_trigger(self, cmd):
        srv = cmd["service"]
        client = self.clients_.get(srv) or self.clients_.setdefault(srv, self.create_client(Trigger, srv))
        if not client.service_is_ready():
            emit({"event": "reply", "id": cmd["id"], "ok": False, "message": f"Servicio {srv} no disponible"})
            return
        self.inflight[cmd["id"]] = (client.call_async(Trigger.Request()), time.monotonic() + float(cmd.get("timeout", 3)))

    def cmd_graph(self, cmd):
        full = cmd["node"]
        ns, _, name = full.rpartition("/")
        ns = ns or "/"
        nodes = {(n_ns.rstrip("/") + "/" + n) if n_ns != "/" else "/" + n for n, n_ns in self.get_node_names_and_namespaces()}
        if full not in nodes:
            emit({"event": "reply", "id": cmd["id"], "ok": False, "message": f"El nodo {full} no está en el grafo"})
            return
        all_topics = [t for t, _ in self.get_topic_names_and_types()]
        subs = []
        for topic, types in self.get_subscriber_names_and_types_by_node(name, ns):
            if topic in IGNORED_TOPICS:
                continue
            pubs = self.count_publishers(topic)
            alternatives = []
            if pubs == 0:
                alternatives = [t for t in all_topics if t.startswith(topic + "_v") and self.count_publishers(t) > 0]
            subs.append({"topic": topic, "type": types[0] if types else None, "publishers": pubs, "alternatives": alternatives})
        emit({"event": "reply", "id": cmd["id"], "ok": True, "subscriptions": subs})


def read_stdin(bridge):
    for line in sys.stdin:
        try:
            bridge.commands.put(json.loads(line))
        except ValueError:
            pass


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("topics", nargs="*")
    ap.add_argument("--max-hz", type=float, default=20.0)
    ap.add_argument("--rate-topics", nargs="*", default=[])
    args = ap.parse_args()
    rclpy.init()
    node = Bridge(args.topics, args.max_hz, args.rate_topics)
    threading.Thread(target=read_stdin, args=(node,), daemon=True).start()
    emit({"event": "ready"})
    try:
        rclpy.spin(node)
    except (KeyboardInterrupt, rclpy.executors.ExternalShutdownException):
        pass


if __name__ == "__main__":
    main()

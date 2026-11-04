"""
servidor_sitl.py — la página REAL (pagina.html) contra el firmware REAL (banco_core.c)
con la planta simulada, en tiempo real. Abre http://127.0.0.1:8765

  python correr_sitl.py --dll     (una vez, compila build/banco_sitl.dll)
  python servidor_sitl.py [puerto]
"""
import ctypes
import pathlib
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlsplit

AQUI = pathlib.Path(__file__).resolve().parent
PAGINA = AQUI.parent.parent / "05_codigo_fuente_y_pruebas" / "pagina.html"
lib = ctypes.CDLL(str(AQUI / "build" / ("banco_sitl.dll" if sys.platform == "win32" else "banco_sitl.so")))
lib.sitl_crear.restype = ctypes.c_void_p
lib.sitl_paso.argtypes = [ctypes.c_void_p, ctypes.c_int]
lib.sitl_http.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p]
lib.sitl_http.restype = ctypes.c_char_p
lib.sitl_archivo.argtypes = [ctypes.c_void_p, ctypes.c_int]
lib.sitl_archivo.restype = ctypes.c_char_p

sim = lib.sitl_crear()
candado = threading.Lock()


def reloj():
    """Avanza la simulación al ritmo del reloj real."""
    t = time.monotonic()
    while True:
        time.sleep(0.01)
        ahora = time.monotonic()
        ms = int((ahora - t) * 1000)
        if ms:
            t += ms / 1000
            with candado:
                lib.sitl_paso(sim, ms)


class Manejador(BaseHTTPRequestHandler):
    def responder(self, codigo, tipo, cuerpo, extra=None):
        self.send_response(codigo)
        self.send_header("Content-Type", tipo)
        self.send_header("Cache-Control", "no-store")
        for k, v in (extra or {}).items():
            self.send_header(k, v)
        self.end_headers()
        self.wfile.write(cuerpo)

    def do_GET(self):
        u = urlsplit(self.path)
        if u.path == "/":
            return self.responder(200, "text/html; charset=utf-8", PAGINA.read_bytes())
        if u.path == "/descargar":
            bar = "f=bar" in u.query
            with candado:
                datos = lib.sitl_archivo(sim, 1 if bar else 0)
            nombre = "barrido_banco.csv" if bar else "telemetria_banco.csv"
            return self.responder(200, "text/csv", datos, {"Content-Disposition": f"attachment; filename={nombre}"})
        with candado:
            r = lib.sitl_http(sim, u.path.encode(), u.query.encode())
        if r is None:
            return self.responder(404, "text/plain", b"No encontrado")
        self.responder(200, "application/json", r)

    def log_message(self, *a):
        pass


threading.Thread(target=reloj, daemon=True).start()
PUERTO = int(sys.argv[1]) if len(sys.argv) > 1 else 8765
print(f"SITL en http://127.0.0.1:{PUERTO}  (Ctrl+C para salir)")
ThreadingHTTPServer(("127.0.0.1", PUERTO), Manejador).serve_forever()

"""
correr_sitl.py — compila el SITL con gcc y corre las pruebas.

  python correr_sitl.py           -> pruebas automáticas (sale con código 1 si algo falla)
  python correr_sitl.py --dll     -> además compila banco_sitl.dll para servidor_sitl.py
"""
import pathlib
import subprocess
import sys

AQUI = pathlib.Path(__file__).resolve().parent
COMUN = AQUI.parent / "comun"
BUILD = AQUI / "build"
BUILD.mkdir(exist_ok=True)
EXE = ".exe" if sys.platform == "win32" else ""

FLAGS = ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", f"-I{COMUN}", f"-I{AQUI}"]
FUENTES = [str(COMUN / "banco_core.c"), str(COMUN / "bme280.c"), str(AQUI / "sitl.c")]


def gcc(args):
    print("gcc", " ".join(a for a in args if not a.startswith("-I")))
    subprocess.run(["gcc", *args], check=True)


gcc(FLAGS + FUENTES + [str(AQUI / "pruebas.c"), "-lm", "-o", str(BUILD / f"pruebas{EXE}")])
if "--dll" in sys.argv:
    lib = "banco_sitl.dll" if sys.platform == "win32" else "banco_sitl.so"
    gcc(FLAGS + ["-shared", "-fPIC"] + FUENTES + ["-lm", "-o", str(BUILD / lib)])

r = subprocess.run([str(BUILD / f"pruebas{EXE}")])
sys.exit(r.returncode)

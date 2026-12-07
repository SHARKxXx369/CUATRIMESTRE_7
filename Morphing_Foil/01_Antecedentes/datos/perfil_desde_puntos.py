"""Convierte puntos digitalizados de un perfil en coordenadas normalizadas (Selig .dat)
y las compara contra un perfil de referencia.

Entrada: CSV con columnas x_mm,y_mm (WebPlotDigitizer, calibrado en mm), con los puntos
en cualquier orden y en cualquier orientación de la foto. Se toman como borde de ataque y
borde de fuga los dos puntos más alejados entre sí (la cuerda).

Uso:
  python perfil_desde_puntos.py medicion_raiz.csv --nombre BIX3_RAIZ --ref s3021.dat
  python perfil_desde_puntos.py medicion_raiz.csv --ba 3 --bf 87   (índices de BA y BF)

Salida: <nombre>.dat (formato Selig: del BF por el extradós al BA y de regreso por el
intradós) y un resumen con cuerda, espesor, curvatura y diferencia contra la referencia.
"""
import argparse
import csv
import sys
from pathlib import Path

import numpy as np

AQUI = Path(__file__).parent


def leer_csv(ruta):
    pts = []
    with open(ruta, newline="", encoding="utf-8-sig") as f:
        for fila in csv.reader(f):
            try:
                pts.append((float(fila[0]), float(fila[1])))
            except (ValueError, IndexError):
                continue  # encabezado o línea vacía
    return np.array(pts)


def leer_selig(ruta):
    pts = []
    for linea in Path(ruta).read_text().splitlines():
        p = linea.split()
        try:
            pts.append((float(p[0]), float(p[1])))
        except (ValueError, IndexError):
            continue
    return np.array(pts)


def normalizar(pts, i_ba=None, i_bf=None):
    """Traslada el BA al origen, gira la cuerda a horizontal y escala a cuerda 1."""
    if i_ba is None or i_bf is None:
        d = np.linalg.norm(pts[:, None, :] - pts[None, :, :], axis=2)
        i, j = np.unravel_index(np.argmax(d), d.shape)
        # El BA es el extremo romo: cerca de él (primer 15 % de la cuerda) el perfil ya es
        # grueso, mientras que cerca del BF el espesor tiende a cero.
        eje = (pts[j] - pts[i]) / d[i, j]
        normal = np.array([-eje[1], eje[0]])
        s = (pts - pts[i]) @ eje / d[i, j]
        n = (pts - pts[i]) @ normal
        ancho_i = np.ptp(n[s < 0.15])
        ancho_j = np.ptp(n[s > 0.85])
        i_ba, i_bf = (i, j) if ancho_i >= ancho_j else (j, i)
    ba, bf = pts[i_ba], pts[i_bf]
    cuerda = np.linalg.norm(bf - ba)
    ang = np.arctan2(bf[1] - ba[1], bf[0] - ba[0])
    R = np.array([[np.cos(-ang), -np.sin(-ang)], [np.sin(-ang), np.cos(-ang)]])
    q = (pts - ba) @ R.T / cuerda
    return q, cuerda


def separar(q):
    """Separa extradós (y >= línea BA-BF) e intradós y los ordena por x."""
    # Los extremos (0,0) y (1,0) quedan en ambas superficies
    ext = q[q[:, 1] >= -1e-9]
    intr = q[q[:, 1] <= 1e-9]
    return ext[np.argsort(ext[:, 0])], intr[np.argsort(intr[:, 0])]


def area(s):
    y, x = s[:, 1], s[:, 0]
    return float(np.sum((x[1:] - x[:-1]) * (y[1:] + y[:-1]) / 2))


def superficies(p, x):
    """Interpola extradós e intradós de un perfil Selig sobre x."""
    i = int(np.argmin(p[:, 0]))
    ext = p[: i + 1][::-1]
    intr = p[i:]
    return np.interp(x, ext[:, 0], ext[:, 1]), np.interp(x, intr[:, 0], intr[:, 1])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv")
    ap.add_argument("--nombre", default=None)
    ap.add_argument("--ref", default=str(AQUI / "s3021.dat"))
    ap.add_argument("--ba", type=int, default=None, help="índice del punto del borde de ataque")
    ap.add_argument("--bf", type=int, default=None, help="índice del punto del borde de fuga")
    a = ap.parse_args()
    try:
        sys.stdout.reconfigure(encoding="utf-8")
    except AttributeError:
        pass

    pts = leer_csv(a.csv)
    if len(pts) < 20:
        raise SystemExit(f"Solo hay {len(pts)} puntos; digitaliza al menos 40 (más densos en el borde de ataque).")
    q, cuerda = normalizar(pts, a.ba, a.bf)
    ext, intr = separar(q)
    # Si la foto estaba volteada (extradós abajo), el "intradós" tendría más área: se invierte
    if -area(intr) > area(ext):
        q[:, 1] *= -1
        ext, intr = separar(q)

    x = 0.5 * (1 - np.cos(np.linspace(0, np.pi, 81)))  # distribución coseno
    yu = np.interp(x, ext[:, 0], ext[:, 1])
    yl = np.interp(x, intr[:, 0], intr[:, 1])
    t, c = yu - yl, (yu + yl) / 2

    nombre = a.nombre or Path(a.csv).stem
    salida = Path(a.csv).with_name(nombre + ".dat")
    with open(salida, "w") as f:
        f.write(nombre + "\n")
        for xi, yi in zip(x[::-1], yu[::-1]):
            f.write(f" {xi:.5f}  {yi:.5f}\n")
        for xi, yi in zip(x[1:], yl[1:]):
            f.write(f" {xi:.5f}  {yi:.5f}\n")

    print(f"{nombre}: {len(pts)} puntos, cuerda = {cuerda:.1f} mm")
    print(f"  espesor máx. = {t.max()*100:.2f} % en x/c = {x[t.argmax()]*100:.1f} %  ({t.max()*cuerda:.1f} mm)")
    print(f"  curvatura máx. = {c.max()*100:.2f} % en x/c = {x[c.argmax()]*100:.1f} %")
    print(f"  intradós: {'plano o casi plano' if np.max(np.abs(yl[x > 0.3])) < 0.005 else 'curvo'} desde 30 % de la cuerda")
    print(f"  archivo: {salida}")

    if a.ref and Path(a.ref).exists():
        r = leer_selig(a.ref)
        ru, rl = superficies(r, x)
        rt, rc = ru - rl, (ru + rl) / 2
        rms = np.sqrt(np.mean(np.concatenate([(yu - ru) ** 2, (yl - rl) ** 2])))
        print(f"\nContra {Path(a.ref).stem}: espesor {rt.max()*100:.2f} %, curvatura {rc.max()*100:.2f} %")
        print(f"  diferencia RMS = {rms*100:.2f} % de la cuerda ({rms*cuerda:.2f} mm);"
              f" máxima = {np.max(np.abs(np.concatenate([yu - ru, yl - rl])))*100:.2f} %")
        veredicto = "muy parecido" if rms < 0.004 else "parecido" if rms < 0.008 else "distinto"
        print(f"  veredicto: {veredicto} (criterio: < 0.4 % muy parecido, < 0.8 % parecido)")


if __name__ == "__main__":
    main()

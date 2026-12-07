"""Comparación con XFOIL: borde de fuga morfante (tipo FishBAC) contra flap con bisagra.

Perfil base: S3021 (aproximación del perfil del Bixler 3; ver 01_Antecedentes/06).
Para cada deflexión equivalente delta (grados, + hacia abajo) se generan dos geometrías
con el mismo desplazamiento del borde de fuga:
  - "morph": la línea media se curva de forma continua desde x_s hasta el BF con
    dz(x) = -w * ((x - x_s)/(1 - x_s))**2,  w = (1 - x_s)*sin(delta)
    (forma de una viga en voladizo con momento en el extremo, que es como se deforma
    la espina de un FishBAC accionada por tendones);
  - "flap": flap simple con bisagra en x_s, a la mitad del espesor (comando FLAP de XFOIL).

Salidas en resultados/: polares (CSV), Cp de los casos morph para los momentos de
bisagra, y resumen.csv con CL, CD, L/D y Cm por caso.

Uso:  python morph_xfoil.py [--xfoil RUTA] [--rapido]
Requiere XFOIL 6.99 (bin/xfoil.exe, de https://web.mit.edu/drela/Public/web/xfoil/).
"""
import argparse
import csv
import os
import subprocess
import sys
from pathlib import Path

import numpy as np

AQUI = Path(__file__).resolve().parent
RES = AQUI / "resultados"
PERFIL = AQUI.parent / "01_Antecedentes" / "datos" / "s3021.dat"

XS_DEF = 0.70                  # inicio de la zona morfante (fracción de cuerda)
XS = XS_DEF
DELTAS = [-10, -5, 0, 5, 10, 15]
REYNOLDS = [70_000, 100_000, 130_000]
NCRIT = 9
ALFAS = (-4.0, 13.0, 0.5)
ITER = 120


def xfoil(comandos, exe, cwd, timeout=180):
    """Ejecuta XFOIL sin gráficos. Si se agota el tiempo (puntos en pérdida que no
    convergen), se detiene y se conserva lo que haya escrito en la polar."""
    entrada = "PLOP\nG F\n\n" + "\n".join(comandos) + "\n\nQUIT\n"
    try:
        r = subprocess.run([str(exe)], input=entrada, text=True, capture_output=True,
                           cwd=cwd, timeout=timeout)
        return r.stdout
    except subprocess.TimeoutExpired:
        return ""


def leer_dat(ruta):
    pts = []
    for linea in Path(ruta).read_text().splitlines():
        p = linea.split()
        try:
            pts.append((float(p[0]), float(p[1])))
        except (ValueError, IndexError):
            continue
    return np.array(pts)


def escribir_dat(ruta, nombre, pts):
    with open(ruta, "w") as f:
        f.write(nombre + "\n")
        for x, y in pts:
            f.write(f" {x:.6f}  {y:.6f}\n")


def morph(pts, delta_deg, xs=XS):
    """Curva la zona x > xs desplazando ambas superficies con dz(x)."""
    w = (1 - xs) * np.sin(np.radians(delta_deg))
    q = pts.copy()
    m = q[:, 0] > xs
    s = (q[m, 0] - xs) / (1 - xs)
    q[m, 1] -= w * s ** 2
    return q


def leer_polar(ruta):
    filas = []
    leyendo = False
    for linea in Path(ruta).read_text().splitlines():
        if linea.strip().startswith("------"):
            leyendo = True
            continue
        if leyendo and linea.strip():
            v = linea.split()
            filas.append([float(t) for t in v[:5]])  # alpha CL CD CDp CM
    return np.array(filas) if filas else np.zeros((0, 5))


def main():
    global XS
    ap = argparse.ArgumentParser()
    ap.add_argument("--xfoil", default=os.environ.get("XFOIL", str(AQUI / "bin" / "xfoil.exe")))
    ap.add_argument("--rapido", action="store_true", help="solo Re = 100 000")
    ap.add_argument("--xs", type=float, default=XS_DEF, help="inicio de la zona morfante (x/c)")
    a = ap.parse_args()
    XS = a.xs
    sufijo = f"_xs{round(XS*100):02d}"
    exe = Path(a.xfoil)
    if not exe.exists():
        sys.exit(f"No se encontró XFOIL en {exe}")
    RES.mkdir(exist_ok=True)
    trabajo = RES / "_xfoil"
    trabajo.mkdir(exist_ok=True)
    reynolds = [100_000] if a.rapido else REYNOLDS

    # Perfil base repanelizado por XFOIL (160 puntos)
    escribir_dat(trabajo / "base.dat", "S3021", leer_dat(PERFIL))
    xfoil(["LOAD base.dat", "PANE", "SAVE base_pane.dat", "Y"], exe, trabajo)
    base = leer_dat(trabajo / "base_pane.dat")

    casos = []
    for tipo in ("morph", "flap"):
        for d in DELTAS:
            nombre = f"{tipo}_{d:+03d}{sufijo}"
            if tipo == "morph" or d == 0:
                escribir_dat(trabajo / f"{nombre}.dat", nombre, morph(base, d, XS))
                carga = [f"LOAD {nombre}.dat", "PANE"]
            else:
                carga = ["LOAD base_pane.dat", "GDES", "FLAP", f"{XS}", "999", "0.5", f"{d}",
                         "X", "", "PANE"]
            (trabajo / f"{nombre}_geo.dat").unlink(missing_ok=True)
            xfoil(carga + [f"SAVE {nombre}_geo.dat"], exe, trabajo)  # geometría usada
            for re in reynolds:
                casos.append((tipo, d, nombre, carga, re))

    def correr(caso):
        tipo, d, nombre, carga, re = caso
        pol = trabajo / f"{nombre}_Re{re//1000}k.pol"
        pol.unlink(missing_ok=True)
        base_oper = carga + ["OPER", f"VISC {re}", "VPAR", f"N {NCRIT}", "", f"ITER {ITER}"]
        xfoil(base_oper + ["PACC", pol.name, "", f"ASEQ 0 {ALFAS[1]} {ALFAS[2]}",
                           "INIT", f"ASEQ 0 {ALFAS[0]} -{ALFAS[2]}", "PACC"],
              exe, trabajo, timeout=240)
        if tipo == "morph":
            # Cp a alfa de crucero (2°) y de maniobra (6°) para el momento de bisagra.
            # Solo se acepta si la última solución convergió; si no, se reintenta.
            for alf in (2, 6):
                cp = trabajo / f"cp_{nombre}_Re{re//1000}k_a{alf}.txt"
                cp.unlink(missing_ok=True)
                intentos = ([f"ASEQ 0 {alf} 1"], ["ITER 250", f"ASEQ 0 {alf} 0.25"],
                            ["ITER 250", f"ASEQ {alf + 4} {alf} -0.5"], ["ITER 300", f"ALFA {alf}"])
                for k, it in enumerate(intentos):
                    out = xfoil(base_oper + it + [f"CPWR {cp.name}"], exe, trabajo, timeout=120)
                    # el bloque del ángulo final empieza en su primera impresión "a = alf";
                    # "VISCAL:  Convergence failed" después de ella indica que no convergió
                    bloque = out.split(f"a = {alf:6.3f}", 1)
                    if len(bloque) == 2 and "VISCAL:  Convergence failed" not in bloque[1] and cp.exists():
                        break
                    cp.unlink(missing_ok=True)
                else:
                    print(f"  sin convergencia para Cp: {nombre} Re={re} alfa={alf}")
        return caso, leer_polar(pol)

    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(max_workers=max(2, (os.cpu_count() or 4) - 1)) as ex:
        resultados = list(ex.map(correr, casos))

    resumen = []
    for (tipo, d, nombre, carga, re), p in resultados:
        if len(p) == 0:
            print(f"{nombre} Re={re}: sin convergencia")
            continue
        p = p[np.argsort(p[:, 0])]
        _, idx = np.unique(p[:, 0], return_index=True)
        p = p[idx]
        np.savetxt(RES / f"polar_{nombre}_Re{re//1000}k.csv", p, delimiter=",",
                   header="alpha,CL,CD,CDp,CM", comments="", fmt="%.5f")
        ld = p[:, 1] / p[:, 2]
        i2 = np.argmin(np.abs(p[:, 0] - 2))
        resumen.append(dict(tipo=tipo, delta=d, Re=re, xs=XS,
                            CL_a2=p[i2, 1], CD_a2=p[i2, 2], CM_a2=p[i2, 4],
                            CLmax=p[:, 1].max(), alfa_CLmax=p[np.argmax(p[:, 1]), 0],
                            LDmax=ld.max(), CL_LDmax=p[np.argmax(ld), 1],
                            n_puntos=len(p)))
        print(f"{nombre} Re={re//1000}k: CL(2°)={p[i2,1]:.3f} CD={p[i2,2]:.4f} "
              f"CLmax={p[:,1].max():.3f} L/Dmax={ld.max():.1f}")

    with open(RES / f"resumen{sufijo}.csv", "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(resumen[0].keys()))
        w.writeheader()
        w.writerows(resumen)
    print(f"\n{len(resumen)} polares en {RES}")


if __name__ == "__main__":
    main()

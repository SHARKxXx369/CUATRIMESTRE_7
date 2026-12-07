"""Geometria del perfil y del ala del Bixler 3, y numeros de Reynolds.

Uso:  python geometria_ala.py [perfil.dat]
Lee coordenadas en formato Selig (UIUC) y calcula espesor y curvatura maximos.
Los datos del ala vienen del reporte AA241X de Stanford (2017) y deben
remplazarse por mediciones propias cuando se midan las alas de la UNAQ.
"""
import sys
from pathlib import Path

import numpy as np

AQUI = Path(__file__).parent


def leer_selig(ruta):
    pts = []
    for linea in Path(ruta).read_text().splitlines():
        partes = linea.split()
        if len(partes) < 2:
            continue
        try:
            pts.append((float(partes[0]), float(partes[1])))
        except ValueError:
            continue  # encabezado
    return np.array(pts)


def geometria_perfil(p):
    i = int(np.argmin(p[:, 0]))
    extrados = p[: i + 1][::-1]
    intrados = p[i:]
    x = np.linspace(0, 1, 2001)
    yu = np.interp(x, extrados[:, 0], extrados[:, 1])
    yl = np.interp(x, intrados[:, 0], intrados[:, 1])
    t = yu - yl
    c = (yu + yl) / 2
    return {
        "t_max": t.max(), "x_t": x[t.argmax()],
        "f_max": c.max(), "x_f": x[c.argmax()],
    }


def atmosfera(h_m, t_c):
    """Presion ISA a la altitud h y densidad con la temperatura real t_c."""
    p = 101325 * (1 - 2.25577e-5 * h_m) ** 5.25588
    T = t_c + 273.15
    rho = p / (287.05 * T)
    mu = 1.458e-6 * T ** 1.5 / (T + 110.4)  # Sutherland
    return rho, mu


def main():
    perfil = sys.argv[1] if len(sys.argv) > 1 else AQUI / "s3021.dat"
    g = geometria_perfil(leer_selig(perfil))
    print(f"Perfil {Path(perfil).stem}: t/c = {g['t_max']*100:.2f} % en x/c = {g['x_t']*100:.1f} %;"
          f" curvatura = {g['f_max']*100:.2f} % en x/c = {g['x_f']*100:.1f} %")

    # Ala del Bixler 3 (reporte AA241X, medida)
    b, cr, ct, S, m = 1.55, 0.205, 0.09, 0.2738, 1.048
    lam = ct / cr
    S_trap = (cr + ct) / 2 * b
    c_media = S / b
    # Hipotesis: tramo interior de cuerda constante y tramo exterior trapezoidal
    f_int = (S / b - (cr + ct) / 2) / (cr - (cr + ct) / 2)
    print(f"\nAla: b = {b} m, c_raiz = {cr} m, c_punta = {ct} m, S = {S} m2")
    print(f"  conicidad = {lam:.3f}; AR = {b*b/S:.2f}; cuerda media S/b = {c_media:.4f} m")
    print(f"  S de un trapecio simple = {S_trap:.4f} m2 (no coincide con S medida)")
    print(f"  Si el tramo interior es de cuerda constante, ocupa {f_int*100:.0f} % de la envergadura")
    print(f"  Carga alar W/S = {m*9.81/S:.1f} N/m2 ({m*1000/S/100:.2f} g/dm2)")

    casos = [("Nivel del mar ISA (15 C)", 0, 15),
             ("Queretaro 1900 m, 10 C", 1900, 10),
             ("Queretaro 1900 m, 25 C", 1900, 25)]
    print("\nReynolds (raiz / cuerda media / punta) y velocidad de perdida con CLmax = 1.0:")
    for nombre, h, tc in casos:
        rho, mu = atmosfera(h, tc)
        vs = np.sqrt(2 * m * 9.81 / (rho * S * 1.0))
        print(f"  {nombre}: rho = {rho:.3f} kg/m3, Vs = {vs:.1f} m/s")
        for V in (8, 10, 13, 16):
            r = [rho * V * c / mu for c in (cr, c_media, ct)]
            print(f"    V = {V:>2} m/s: Re = {r[0]:>7.0f} / {r[1]:>7.0f} / {r[2]:>7.0f}")


if __name__ == "__main__":
    main()

"""Péndulo bifilar del SRA (13-nov-2026): periodo cuadro a cuadro y momento de inercia en guiñada.

Uso:  python pendulo_bifilar.py          (desde cualquier carpeta)
Requiere: opencv-python, numpy, scipy, matplotlib, openpyxl

Marcadores:
  - Cámara de abajo: luz de navegación roja en la punta del botalón (se mueve
    tangencialmente al girar el avión). Solo se usan los máximos: en el otro
    extremo del recorrido la luz queda tapada.
  - Cámara de frente: cable rojo bajo la torreta de la cámara (máximos y mínimos).
Cada pico se ubica en el cuadro donde ocurre y se refina con una parábola sobre
±6 cuadros (resolución sub-cuadro). El tiempo de cada cuadro es su marca de
tiempo real del contenedor MP4 (los teléfonos graban a ~59.7-60 fps variables).
"""
import json
from pathlib import Path

import cv2
import numpy as np
import openpyxl
from scipy.signal import find_peaks, savgol_filter
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

RAIZ = Path(__file__).resolve().parents[1]
FIG = RAIZ / "analisis" / "figuras"
FIG.mkdir(parents=True, exist_ok=True)

# ---------------- Datos geométricos (croquis, cm -> m) ----------------
D = 2.61                       # separación entre hilos
L_IZQ = 0.828 + 0.223          # hilo + eslinga triangular, lado izquierdo
L_DER = 0.828 + 0.202          # lado derecho
L = (L_IZQ + L_DER) / 2
U_D = 0.01                     # incertidumbre de la cinta, m
U_L = (L_IZQ - L_DER) / 2      # se toma la asimetría como incertidumbre
G = 9.78                       # g local, Querétaro (~1 850 m s.n.m., 20.6° N)

# ---------------- Pruebas: videos y ventana con oscilación libre ----------------
PRUEBAS = {
    1: ("P1_frente_20261113_105521.mp4", (33.6, 60.2), "P1_abajo_VID_20261113_105459.mp4", (55.0, 122.8)),
    2: ("P2_frente_20261113_105758.mp4", (0.8, 16.3),  "P2_abajo_VID_20261113_105706.mp4", (52.5, 112.0)),
    3: ("P3_frente_20261113_105952.mp4", (1.9, 10.15), "P3_abajo_VID_20261113_105928.mp4", (23.0, 46.8)),
    4: ("P4_frente_20261113_110048.mp4", (0.0, 10.1),  "P4_abajo_VID_20261113_110042.mp4", (4.8, 24.5)),
}


def masa_total():
    """Suma los componentes (celdas numéricas; subtotales y TOTAL son fórmulas) y la
    compara con la celda 'TOTAL en KG' del Excel (valor en gramos pese a la etiqueta)."""
    f = RAIZ / "datos" / "Pesos_SRA_nov2026.xlsx"
    ws = openpyxl.load_workbook(f).active
    wv = openpyxl.load_workbook(f, data_only=True).active
    g = sum(c.value for c in ws["B"] if isinstance(c.value, (int, float)))
    fila = next(c.row for c in ws["A"] if str(c.value).strip().upper().startswith("TOTAL EN"))
    tot = wv.cell(fila, 2).value
    if tot is not None and abs(tot - g) > 0.5:
        print(f"AVISO: TOTAL del Excel = {tot} g, suma de componentes = {g} g")
    return g / 1000


def rastrear(video, frente):
    """Devuelve t (s), x (px) del centroide del marcador rojo en cada cuadro."""
    cache = RAIZ / "analisis" / "cache" / (video.stem + ".npz")
    cache.parent.mkdir(exist_ok=True)
    if cache.exists():
        d = np.load(cache)
        return d["t"], d["x"], float(d["fps"])
    cap = cv2.VideoCapture(str(video))
    fps = cap.get(cv2.CAP_PROP_FPS)
    W, H = cap.get(3), cap.get(4)
    s = 640 / max(W, H)
    t, x = [], []
    while True:
        ok, fr = cap.read()
        if not ok:
            break
        t.append(cap.get(cv2.CAP_PROP_POS_MSEC) / 1000)
        sm = cv2.resize(fr, (int(W * s), int(H * s)))
        hsv = cv2.cvtColor(sm, cv2.COLOR_BGR2HSV)
        rojo = ((hsv[..., 0] < 10) | (hsv[..., 0] > 165)) & (hsv[..., 1] > 110) & (hsv[..., 2] > 60)
        m = rojo.astype(np.uint8)
        if frente:                      # cable rojo: centroide en la mitad superior
            m[int(sm.shape[0] * 0.55):] = 0
            M = cv2.moments(m)
            x.append(M["m10"] / M["m00"] / s if M["m00"] > 20 else np.nan)
        else:                           # luz de navegación: mancha roja más grande
            n, _, st, cen = cv2.connectedComponentsWithStats(m)
            x.append(cen[1 + np.argmax(st[1:, 4]), 0] / s if n > 1 else np.nan)
    t, x = np.array(t), np.array(x)
    np.savez(cache, t=t, x=x, fps=fps)
    return t, x, fps


def picos(t, x, signo):
    """Picos con refinamiento parabólico. Devuelve lista de (cuadro, t_cuadro, t_refinado)."""
    ok = ~np.isnan(x)
    i = np.arange(len(t))
    xs = savgol_filter(np.interp(i, i[ok], x[ok]), 11, 3) * signo
    pk, _ = find_peaks(xs, distance=84, prominence=15)
    out = []
    for k in pk:
        w = np.arange(k - 6, k + 7)
        w = w[(w >= 0) & (w < len(t))]
        if len(w) < 13 or not ok[w].all():
            continue
        a, b, _ = np.polyfit(t[w] - t[k], x[w] * signo, 2)
        if a >= 0 or abs(-b / (2 * a)) > 0.1:
            continue
        out.append((int(k), float(t[k]), float(t[k] - b / (2 * a))))
    return out


def periodo(tp):
    """Regresión lineal t_n = T·n + t0 (usa todos los picos). Devuelve T y u(T)."""
    n = np.arange(len(tp))
    T, t0 = np.polyfit(n, tp, 1)
    r = tp - (T * n + t0)
    return T, np.std(r, ddof=2) / np.sqrt(np.sum((n - n.mean()) ** 2))


def inercia(m, T, uT, um=0.0):
    I = m * G * D**2 * T**2 / (16 * np.pi**2 * L)
    rel = np.sqrt((um / m) ** 2 + (2 * U_D / D) ** 2 + (2 * uT / T) ** 2 + (U_L / L) ** 2)
    return I, I * rel


def main():
    m = masa_total()
    res = {"masa_kg": m, "D_m": D, "L_m": L, "L_izq_m": L_IZQ, "L_der_m": L_DER, "g": G, "pruebas": {}}
    fig, ax = plt.subplots(4, 1, figsize=(7.5, 9))
    for n, (vf, wf, vb, wb) in PRUEBAS.items():
        r = {}
        for nombre, video, (a, b), frente in (("frente", vf, wf, True), ("abajo", vb, wb, False)):
            t, x, fps = rastrear(RAIZ / f"videos_{nombre}" / video, frente)
            x = x.copy(); x[(t < a) | (t > b)] = np.nan
            lista = []
            for s in ((1, -1) if frente else (1,)):
                pk = picos(t, x, s)
                if len(pk) >= 3:
                    T, uT = periodo(np.array([p[2] for p in pk]))
                    lista.append(dict(signo=s, picos=pk, T=T, uT=uT))
            r[nombre] = dict(video=video, fps=fps, series=lista)
            if not frente:
                pk = lista[0]["picos"]
                ax[n - 1].plot(t - a, x, lw=0.6, color="tab:blue")
                tp = [p[2] - a for p in pk]
                ax[n - 1].plot(tp, [x[p[0]] for p in pk], "o", ms=3, color="tab:red")
                ax[n - 1].axvspan(tp[0], tp[5], color="tab:orange", alpha=0.18)
                ax[n - 1].set_title(f"Prueba {n}: luz de navegación (cámara de abajo)  "
                                    f"T = {lista[0]['T']:.4f} s", fontsize=9)
                ax[n - 1].set_ylabel("x [px]", fontsize=8)
                ax[n - 1].tick_params(labelsize=7)
                ax[n - 1].grid(alpha=0.3)
        # primeros 5 periodos (cámara de abajo)
        pk = r["abajo"]["series"][0]["picos"]
        r["cinco_T"] = dict(cuadro_ini=pk[0][0], cuadro_fin=pk[5][0],
                           t_ini=pk[0][2], t_fin=pk[5][2], dt=pk[5][2] - pk[0][2],
                           dt_cuadros=pk[5][1] - pk[0][1])
        Tb, uTb = r["abajo"]["series"][0]["T"], r["abajo"]["series"][0]["uT"]
        r["T"], r["uT"] = Tb, uTb
        r["I"], r["uI"] = inercia(m, Tb, uTb)
        res["pruebas"][n] = r
    ax[-1].set_xlabel("t desde el inicio de la ventana [s]  (sombreado: primeros 5 periodos)", fontsize=8)
    fig.tight_layout()
    fig.savefig(FIG / "senales_abajo.pdf")

    Ts = np.array([res["pruebas"][n]["T"] for n in PRUEBAS])
    T_m, uT_m = Ts.mean(), Ts.std(ddof=1) / np.sqrt(len(Ts))
    res["T_prom"], res["uT_prom"], res["T_desv"] = T_m, uT_m, Ts.std(ddof=1)
    res["I_prom"], res["uI_prom"] = inercia(m, T_m, Ts.std(ddof=1))
    res["T_columpio"] = 2 * np.pi * np.sqrt(L / G)
    res["r_giro"] = np.sqrt(res["I_prom"] / m)
    (RAIZ / "analisis" / "resultados.json").write_text(json.dumps(res, indent=1, default=float), encoding="utf-8")

    print(f"m = {m:.3f} kg   D = {D} m   L = {L:.4f} m   g = {G}")
    for n, r in res["pruebas"].items():
        c = r["cinco_T"]
        fr = " | ".join(f"frente{'max' if s['signo'] > 0 else 'min'} T={s['T']:.4f}" for s in r["frente"]["series"])
        print(f"P{n}: 5T cuadros {c['cuadro_ini']}->{c['cuadro_fin']}  {c['t_ini']:.3f}->{c['t_fin']:.3f} s "
              f"= {c['dt']:.3f} s (sin refinar {c['dt_cuadros']:.3f})  T={r['T']:.4f}±{r['uT']:.4f} "
              f"({len(r['abajo']['series'][0]['picos'])} picos)  I={r['I']:.1f}±{r['uI']:.1f}   [{fr}]")
    print(f"T prom = {T_m:.4f} ± {uT_m:.4f} s (desv {Ts.std(ddof=1):.4f})   I = {res['I_prom']:.1f} ± {res['uI_prom']:.1f} kg m²")
    print(f"T columpio = {res['T_columpio']:.4f} s   r_giro = {res['r_giro']:.3f} m")


if __name__ == "__main__":
    main()

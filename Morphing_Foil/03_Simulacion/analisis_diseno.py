"""Análisis del ala morfante: aerodinámica (XFOIL), momentos de bisagra, dimensionamiento
del actuador (servo, carretes, tubo de torsión, tendones), alabeo y efecto de los flaps.

Requiere haber corrido morph_xfoil.py con --xs 0.60, 0.65 y 0.70.
Lee los parámetros de 02_Concepto/parametros_diseno.py.
Escribe resultados/analisis.json, resultados/tablas.md y figuras en 02_Concepto/img/.
"""
import json
import sys
from pathlib import Path

import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

AQUI = Path(__file__).resolve().parent
sys.path.insert(0, str(AQUI.parent / "02_Concepto"))
import parametros_diseno as P  # noqa: E402

RES = AQUI / "resultados"
XF = RES / "_xfoil"
IMG = AQUI.parent / "02_Concepto" / "img"
IMG.mkdir(parents=True, exist_ok=True)
AZUL = "#0B2E59"
GRIS = "#8a8f98"
plt.rcParams.update({"font.family": "serif", "font.size": 9, "axes.grid": True,
                     "grid.alpha": 0.3, "axes.spines.top": False, "axes.spines.right": False})
DELTAS = (-10, -5, 0, 5, 10, 15)
NOMBRE = {"aleron": "Alerón", "flap": "Flap"}


def suf(xs):
    return f"_xs{round(xs * 100):02d}"


def polar(tipo, d, re, xs):
    f = RES / f"polar_{tipo}_{d:+03d}{suf(xs)}_Re{re // 1000}k.csv"
    return np.loadtxt(f, delimiter=",", skiprows=1) if f.exists() else None


def cl_en(p, alfa):
    return float(np.interp(alfa, p[:, 0], p[:, 1]))


def cd_a_cl(p, cl):
    """CD a un CL dado, en la rama antes de CLmax."""
    i = int(np.argmax(p[:, 1]))
    r = p[: i + 1]
    r = r[np.argsort(r[:, 1])]
    if cl < r[0, 1] or cl > r[-1, 1]:
        return np.nan
    return float(np.interp(cl, r[:, 1], r[:, 2]))


def momento_bisagra(cp_file, xs):
    """Momento de las presiones de la zona x > xs respecto a (xs, línea media), por q·c².
    Positivo = tiende a subir el borde de fuga."""
    d = np.loadtxt(cp_file, skiprows=3)
    x, y, cp = d[:, 0], d[:, 1], d[:, 2]
    xm, ym = (x[1:] + x[:-1]) / 2, (y[1:] + y[:-1]) / 2
    dx, dy = np.diff(x), np.diff(y)
    cpm = (cp[1:] + cp[:-1]) / 2
    fx, fy = -cpm * dy, cpm * dx          # contorno antihorario: n = (dy, -dx); F = -Cp n ds
    m = xm > xs
    yh = float(P.media_rel(xs))
    return float(np.sum((xm[m] - xs) * fy[m] - (ym[m] - yh) * fx[m]))


def fmt(v, n=4):
    return "—" if v is None or np.isnan(v) else f"{v:.{n}f}"


def main():
    salida, tablas = {}, []
    S = P.area_total_m2()
    b = P.ENVERGADURA / 1000
    W = P.MASA_KG * 9.81
    salida["planta"] = dict(S_m2=S, AR=b * b / S, semiala_mm=P.SEMIALA)
    re_ref = 100_000

    # ------------------------------------------------ 1. sección
    RS = {}
    for seg, xs in P.XS.items():
        res = {}
        for tipo in ("morph", "flap"):
            for dd in DELTAS:
                p = polar(tipo, dd, re_ref, xs)
                if p is not None:
                    res[(tipo, dd)] = dict(CL_a2=cl_en(p, 2), CLmax=float(p[:, 1].max()),
                                           CD_CL05=cd_a_cl(p, 0.5), CD_CL09=cd_a_cl(p, 0.9),
                                           CD_CL12=cd_a_cl(p, 1.2))
        RS[seg] = res
        salida[f"seccion_{seg}_Re100k"] = {f"{k[0]}_{k[1]:+d}": v for k, v in res.items()}
        tablas += [f"### Sección S3021 con zona morfante desde x/c = {xs:.2f} ({NOMBRE[seg].lower()}), Re = 100 000, Ncrit = 9\n",
                   "| δ equivalente | C_L a α = 2° (morfante / bisagra) | C_L,máx (morfante / bisagra) | C_D a C_L = 0.9 (morfante / bisagra) | C_D a C_L = 1.2 (morfante / bisagra) |",
                   "|---|---|---|---|---|"]
        for dd in DELTAS:
            m, f = res.get(("morph", dd)), res.get(("flap", dd))
            if m and f:
                tablas.append(f"| {dd:+d}° | {m['CL_a2']:.3f} / {f['CL_a2']:.3f} | {m['CLmax']:.3f} / {f['CLmax']:.3f} | "
                              f"{fmt(m['CD_CL09'])} / {fmt(f['CD_CL09'])} | {fmt(m['CD_CL12'])} / {fmt(f['CD_CL12'])} |")
        tablas.append("")
    p0 = polar("morph", 0, re_ref, P.XS["aleron"])
    a2d = (cl_en(p0, 4) - cl_en(p0, 0)) / np.radians(4)
    salida["a2d_rad"] = a2d

    # ------------------------------------------------ 2. momentos de bisagra
    q_d = 0.5 * P.RHO_SL * P.V_DISENO ** 2
    CH = {}
    for seg, xs in P.XS.items():
        hm = {}
        for dd in DELTAS:
            for alf in (2, 6):
                f = XF / f"cp_morph_{dd:+03d}{suf(xs)}_Re130k_a{alf}.txt"
                if f.exists():
                    hm[(dd, alf)] = momento_bisagra(f, xs)
        CH[seg] = hm
        salida[f"Ch_bisagra_{seg}"] = {f"d{k[0]:+d}_a{k[1]}": v for k, v in hm.items()}
    tablas += ["### Coeficiente de momento de bisagra de la zona morfante, Re = 130 000\n",
               "Positivo = la presión tiende a subir el borde de fuga. Referido a q·c², respecto al inicio de la zona morfante.\n",
               f"| δ | Alerón (x_s = {P.XS['aleron']:.2f}), α = 2° / 6° | Flap (x_s = {P.XS['flap']:.2f}), α = 2° / 6° |",
               "|---|---|---|"]
    for dd in DELTAS:
        a_, f_ = CH["aleron"], CH["flap"]
        tablas.append(f"| {dd:+d}° | {a_.get((dd, 2), np.nan):+.4f} / {a_.get((dd, 6), np.nan):+.4f} | "
                      f"{f_.get((dd, 2), np.nan):+.4f} / {f_.get((dd, 6), np.nan):+.4f} |")

    # ------------------------------------------------ 3. actuador por segmento
    EI = P.ESPINA_E * (P.ESPINA_T / 1000) ** 3 / 12        # N·m²/m
    J = np.pi * ((P.TUBO_D[0] / 1000) ** 4 - (P.TUBO_D[1] / 1000) ** 4) / 32
    GJ = P.TUBO_G * J
    tita0 = np.radians(P.SERVO_RECORRIDO_DEG)
    act = {}
    tablas += ["\n### Dimensionamiento del actuador por segmento\n",
               f"Espina de PETG de {P.ESPINA_T} mm (EI = {EI:.4f} N·m²/m); q de diseño = {q_d:.0f} Pa (V = {P.V_DISENO:.0f} m/s, ρ = 1.225; "
               f"flaps de más de +3° solo hasta {P.V_FLAPS:.0f} m/s); "
               f"tubo de torsión de carbono de {P.TUBO_D[0]:.0f} × {P.TUBO_D[1]:.0f} mm; tendón: {P.TENDON['nombre']}.\n",
               "| Segmento | Envergadura | Cuerda | x_s | δ máx. | M elástico | M aerodinámico | Par del servo | Margen KST X08 Plus (6 V) | Radios de carretes | Giro del servo | Torsión del tubo | Tensión máx. del tendón | Estiramiento / recorrido |",
               "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|"]
    for seg, (y0, y1) in P.SEGMENTOS["B"].items():
        xs = P.XS[seg]
        lo, hi = P.DEFLEXION[seg]
        q_fe = 0.5 * P.RHO_SL * P.V_FLAPS ** 2

        def q_de(dd):   # los flaps de más de +3° solo se usan hasta V_FLAPS
            return q_fe if (seg == "flap" and dd > 3) else q_d
        # C_h equivalente referido a q_d (el máximo dentro del rango de deflexión de cada segmento)
        ch_max = max(abs(v) * q_de(dd) / q_d for (dd, _), v in CH[seg].items() if lo - 5 <= dd <= hi)
        ys = np.linspace(y0, y1, 301)
        cs = P.cuerda(ys) / 1000
        L = (1 - xs) * cs
        dmax = max(abs(v) for v in P.DEFLEXION[seg])
        sd = np.sin(np.radians(dmax))
        phi = np.arctan(2 * sd)                              # giro de la tangente en el BF
        Me = np.trapezoid(2 * EI * sd / L, ys / 1000)        # N·m, segmento completo
        Ma = np.trapezoid(ch_max * q_d * cs ** 2, ys / 1000)
        yc = np.linspace(y0, y1, P.N_CARRETES[seg] + 2)[1:-1]
        cc = P.cuerda(yc)
        h_t = P.espesor_rel(xs) * cc / 2 - P.HOLGURA_TENDON - P.PIEL_T    # brazo del tendón (mm)
        r = h_t * phi / tita0                                # radios para el mismo δ en todo el segmento
        escala = max(1.0, P.CARRETE_R_MIN / r.min())
        r = r * escala
        tita = tita0 / escala
        tau = (Me + Ma) * phi / tita                         # balance de energía
        torsion = np.degrees(tau * (y1 - y0) / 1000 / (2 * GJ))
        margen = P.SERVO["par_6V_Nm"] / tau
        reparto = cc ** 2 / np.sum(cc ** 2)
        T = (Me + Ma) * reparto / (h_t / 1000)               # N por carrete
        Lt = (P.X_ANCLA - P.X_TUBO) * cc / 1000
        estir = T * Lt / (P.TENDON["E_Pa"] * P.TENDON["area_mm2"] * 1e-6) * 1000
        recorrido = r * tita
        ratio = float(np.max(estir / recorrido))
        act[seg] = dict(y0=y0, y1=y1, x_s=xs, cuerda_mm=(float(P.cuerda(y0)), float(P.cuerda(y1))),
                        delta_max=dmax, M_elastico_Nm=Me, M_aero_Nm=Ma, par_servo_Nm=tau, margen_6V=margen,
                        y_carretes_mm=[round(float(v)) for v in yc], radios_carrete_mm=[round(float(v), 2) for v in r],
                        brazo_tendon_mm=[round(float(v), 2) for v in h_t], giro_servo_deg=float(np.degrees(tita)),
                        torsion_tubo_deg=torsion, tension_tendon_N=[round(float(v), 1) for v in T],
                        estiramiento_mm=[round(float(v), 3) for v in estir],
                        recorrido_tendon_mm=[round(float(v), 3) for v in recorrido],
                        estiramiento_sobre_recorrido=ratio)
        tablas.append(f"| {NOMBRE[seg]} | {y1 - y0:.0f} mm | {P.cuerda(y0):.0f} → {P.cuerda(y1):.0f} mm | {xs:.2f} | {lo:+.0f}° / {hi:+.0f}° | "
                      f"{Me:.3f} N·m | {Ma:.3f} N·m | {tau:.3f} N·m ({tau * 100 / 9.81:.2f} kg·cm) | {margen:.1f}× | "
                      f"{', '.join(f'{v:.1f}' for v in r)} mm | ±{np.degrees(tita):.0f}° | {torsion:.2f}° | {T.max():.0f} N | {ratio * 100:.0f} % |")
    salida["actuador"] = act

    # ------------------------------------------------ 4. alabeo (teoría de franjas)
    def tasa(dcl, y0, y1, V):
        yy = np.linspace(y0, y1, 400)
        yc_ = (yy + P.ANCHO_FUSELAJE / 2) / 1000
        num = np.trapezoid(dcl * P.cuerda(yy) / 1000 * yc_, yc_)
        yall = np.linspace(0, P.SEMIALA, 800)
        ya = (yall + P.ANCHO_FUSELAJE / 2) / 1000
        den = np.trapezoid(P.cuerda(yall) / 1000 * ya ** 2, ya)
        ph = b * num / (2 * a2d * den)
        return ph, np.degrees(2 * V * ph / b)

    y0a, y1a = P.SEGMENTOS["A"]["aleron"]
    ra = RS["aleron"]
    dcl_m = (ra[("morph", 10)]["CL_a2"] - ra[("morph", -10)]["CL_a2"]) / 2
    dcl_f = (ra[("flap", 10)]["CL_a2"] - ra[("flap", -10)]["CL_a2"]) / 2
    ph_m, p_m = tasa(dcl_m, y0a, y1a, P.V_CRUCERO)
    ph_f, p_f = tasa(dcl_f, y0a, y1a, P.V_CRUCERO)
    salida["alabeo"] = dict(dCl_morph10=dcl_m, dCl_bisagra10=dcl_f, phat_morph=ph_m, phat_bisagra=ph_f,
                            p_morph_degs=p_m, p_bisagra_degs=p_f)
    tablas += [f"\n### Alabeo con ±10° equivalentes (teoría de franjas, sin pérdidas de punta, V = {P.V_CRUCERO:.0f} m/s)\n",
               "| Superficie | ΔC_l de sección | p·b/2V | Tasa de alabeo |", "|---|---|---|---|",
               f"| Alerón morfante (y = {y0a:.0f}–{y1a:.0f} mm, {100 * (1 - P.XS['aleron']):.0f} % de cuerda) | {dcl_m:.3f} | {ph_m:.3f} | {p_m:.0f} °/s |",
               f"| Alerón con bisagra del mismo tamaño | {dcl_f:.3f} | {ph_f:.3f} | {p_f:.0f} °/s |"]

    # ------------------------------------------------ 5. flaps (versión B)
    y0f, y1f = P.SEGMENTOS["B"]["flap"]
    yf = np.linspace(y0f, y1f, 200)
    frac = 2 * np.trapezoid(P.cuerda(yf), yf) / 1e6 / S
    rf = RS["flap"]
    CLmax0 = 0.9 * rf[("morph", 0)]["CLmax"]
    Vs0 = float(np.sqrt(2 * W / (P.RHO_QRO * S * CLmax0)))
    fl = {}
    for dd in (10, 15):
        CLm = CLmax0 + 0.9 * (rf[("morph", dd)]["CLmax"] - rf[("morph", 0)]["CLmax"]) * frac
        fl[dd] = dict(CLmax3D=CLm, Vs_QRO=float(np.sqrt(2 * W / (P.RHO_QRO * S * CLm))))
    salida["flaps"] = dict(fraccion_area=frac, CLmax3D_limpio=CLmax0, Vs_limpio_QRO=Vs0,
                           con_flap={str(k): v for k, v in fl.items()})
    tablas += [f"\n### Flaps morfantes (versión B): {frac * 100:.0f} % del área del ala\n",
               f"Masa de {P.MASA_KG} kg, Querétaro (ρ = {P.RHO_QRO}). C_L,máx del ala ≈ 0.9 × C_L,máx de sección (estimación).\n",
               "| Configuración | C_L,máx del ala | Velocidad de pérdida |", "|---|---|---|",
               f"| Flaps a 0° | {CLmax0:.2f} | {Vs0:.1f} m/s |"]
    for dd, v in fl.items():
        tablas.append(f"| Flaps a +{dd}° | {v['CLmax3D']:.2f} | {v['Vs_QRO']:.1f} m/s ({(1 - v['Vs_QRO'] / Vs0) * 100:.0f} % menos) |")

    # ------------------------------------------------ 6. crucero
    CLc = 2 * W / (P.RHO_QRO * P.V_CRUCERO ** 2 * S)
    opt = [(dd, cd_a_cl(polar("morph", dd, re_ref, P.XS["flap"]), CLc)) for dd in (-5, 0, 5)]
    salida["crucero"] = dict(CL_crucero=CLc, CD_por_delta={str(k): v for k, v in opt})
    tablas += [f"\n### Crucero: C_L = {CLc:.2f} (13 m/s, Querétaro, {P.MASA_KG} kg). C_D de sección con borde morfante (x_s = {P.XS['flap']:.2f})\n",
               "| δ | C_D |", "|---|---|"] + [f"| {dd:+d}° | {v:.4f} |" for dd, v in opt]

    # ------------------------------------------------ figuras
    xa = P.XS["aleron"]
    fig, ax = plt.subplots(figsize=(7.5, 2.6))
    for tipo, est in (("morph", "-"), ("flap", "--")):
        for dd in (-10, 0, 15):
            g = XF / f"{tipo}_{dd:+03d}{suf(xa)}_geo.dat"
            if g.exists():
                pts = np.loadtxt(g, skiprows=1)
                ax.plot(pts[:, 0], pts[:, 1], est, color=AZUL if tipo == "morph" else GRIS, lw=1,
                        label=("Morfante" if tipo == "morph" else "Flap con bisagra") if dd == 15 else None)
    ax.axvline(xa, color=GRIS, lw=0.6, ls=":")
    ax.text(xa + 0.005, 0.08, f"inicio de la zona morfante (x/c = {xa:.2f})", fontsize=7, color=GRIS)
    ax.set_aspect("equal"); ax.set_xlabel("x/c"); ax.set_ylabel("y/c")
    ax.set_title("S3021: borde de fuga morfante contra flap con bisagra (−10°, 0°, +15°)", color=AZUL, fontsize=9)
    ax.legend(loc="lower left", fontsize=7, frameon=False)
    fig.tight_layout(); fig.savefig(IMG / "perfil_morph_vs_flap.png", dpi=200); plt.close(fig)

    fig, axs = plt.subplots(1, 2, figsize=(7.5, 3.2))
    for dd, al in ((0, 1.0), (5, 0.75), (10, 0.55), (15, 0.4)):
        pm, pf = polar("morph", dd, re_ref, xa), polar("flap", dd, re_ref, xa)
        axs[0].plot(pm[:, 0], pm[:, 1], color=AZUL, alpha=al, lw=1.2, label=f"morfante {dd:+d}°")
        axs[0].plot(pf[:, 0], pf[:, 1], "--", color=GRIS, alpha=al, lw=1, label=f"bisagra {dd:+d}°" if dd else None)
        axs[1].plot(pm[:, 2], pm[:, 1], color=AZUL, alpha=al, lw=1.2)
        axs[1].plot(pf[:, 2], pf[:, 1], "--", color=GRIS, alpha=al, lw=1)
    axs[0].set_xlabel("α (°)"); axs[0].set_ylabel("C_L"); axs[0].legend(fontsize=6, frameon=False, ncol=2)
    axs[1].set_xlabel("C_D"); axs[1].set_ylabel("C_L"); axs[1].set_xlim(0, 0.06)
    fig.suptitle(f"Polares XFOIL, x_s = {xa:.2f}, Re = 100 000, Ncrit = 9 (azul: morfante; gris: bisagra)", color=AZUL, fontsize=9)
    fig.tight_layout(); fig.savefig(IMG / "polares_morph_vs_flap.png", dpi=200); plt.close(fig)

    fig, axs = plt.subplots(2, 1, figsize=(7.5, 4.4), sharex=True)
    for ax, ver in zip(axs, ("A", "B")):
        yy = np.linspace(0, P.SEMIALA, 300)
        le, te = P.x_ba(yy), P.x_ba(yy) + P.cuerda(yy)
        ax.fill_between(yy, -le, -te, color="#eef1f5", lw=0)
        ax.plot(yy, -le, color=AZUL, lw=1); ax.plot(yy, -te, color=AZUL, lw=1)
        ax.plot([0, 0], [-le[0], -te[0]], color=AZUL, lw=1)
        ax.plot([P.SEMIALA] * 2, [-le[-1], -te[-1]], color=AZUL, lw=1)
        ax.plot(yy, -(P.x_ba(yy) + 0.25 * P.cuerda(yy)), color=GRIS, lw=0.8, ls="-.")
        for seg, (y0, y1) in P.SEGMENTOS[ver].items():
            ys = np.linspace(y0, y1, 100)
            ax.fill_between(ys, -(P.x_ba(ys) + P.XS[seg] * P.cuerda(ys)), -(P.x_ba(ys) + P.cuerda(ys)),
                            color=AZUL, alpha=0.35 if seg == "aleron" else 0.2, lw=0)
            ym = (y0 + y1) / 2
            ax.text(ym, -(P.x_ba(np.array(ym)) + 0.88 * P.cuerda(np.array(ym))),
                    "alerón morfante" if seg == "aleron" else "flap morfante", ha="center", fontsize=7,
                    color="white" if seg == "aleron" else AZUL)
            xt0 = P.x_ba(np.array(y0)) + P.X_TUBO * P.cuerda(np.array(y0))
            xt1 = P.x_ba(np.array(y1)) + P.X_TUBO * P.cuerda(np.array(y1))
            ax.plot([y0, y1], [-xt0, -xt1], color=AZUL, lw=1.6)
            ax.add_patch(plt.Rectangle((y0 - P.SERVO["alto"], -xt0 - P.SERVO["largo"] / 2), P.SERVO["alto"],
                                       P.SERVO["largo"], color=AZUL, lw=0))
            for yc_ in np.linspace(y0, y1, P.N_CARRETES[seg] + 2)[1:-1]:
                xc_ = P.x_ba(np.array(yc_)) + P.X_TUBO * P.cuerda(np.array(yc_))
                ax.plot([yc_, yc_], [-xc_, -(P.x_ba(np.array(yc_)) + P.X_ANCLA * P.cuerda(np.array(yc_)))],
                        color=AZUL, lw=0.6, ls="--")
        ax.set_aspect("equal"); ax.set_ylabel("x (mm)")
        ax.set_title(f"Versión {ver}: " + ("alerones morfantes" if ver == "A" else "alerones y flaps morfantes"),
                     color=AZUL, fontsize=9, loc="left")
    axs[1].set_xlabel("y desde la raíz de la semiala (mm)")
    axs[0].text(5, 8, "·-· cuarto de cuerda (larguero)   ■ servo   — tubo de torsión   - - tendones   sombreado: zona morfante",
                fontsize=6.5, color=GRIS, va="bottom")
    fig.tight_layout(); fig.savefig(IMG / "planta_versiones.png", dpi=200); plt.close(fig)

    (RES / "analisis.json").write_text(json.dumps(salida, indent=2, ensure_ascii=False, default=float), encoding="utf-8")
    (RES / "tablas.md").write_text("\n".join(tablas) + "\n", encoding="utf-8")
    print("\n".join(tablas))


if __name__ == "__main__":
    main()

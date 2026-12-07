"""CAD paramétrico del ala morfante para el Bixler 3 (semiala izquierda), versiones A y B.

Ejes: X = cuerda (hacia el borde de fuga), Y = envergadura (desde la raíz de la semiala),
Z = vertical (extradós hacia arriba). Unidades: mm.

Piezas por versión:
  - ala_rigida: cuerpo de la semiala (para imprimir en LW-PLA por tramos o como molde de
    núcleo de espuma), con alojamiento del tubo-larguero, varilla exterior, bolsillos de
    servo, paso del tubo de torsión, canal de cables y bolsillo del conector de raíz;
  - espina_<segmento>: espina tipo FishBAC con larguerillos (PETG), con orificios para los
    tendones;
  - piel_<segmento>: piel elastomérica de la zona morfante (silicón o TPU 85A);
  - carretes_<segmento>: carretes de tendón sobre el tubo de torsión (PETG o nylon).

Requiere CadQuery (pip install cadquery). Lee 02_Concepto/parametros_diseno.py y los radios
de carrete de 03_Simulacion/resultados/analisis.json.

Uso: python ala_morfante_cad.py [--version A|B|ambas] [--sin-stl]
Salida: salida/<version>/*.step, *.stl, masas.json y vistas PNG.
"""
import argparse
import json
import sys
from pathlib import Path

import numpy as np
import cadquery as cq

AQUI = Path(__file__).resolve().parent
sys.path.insert(0, str(AQUI.parent / "02_Concepto"))
import parametros_diseno as P  # noqa: E402

ANALISIS = AQUI.parent / "03_Simulacion" / "resultados" / "analisis.json"
V = cq.Vector

# ----------------------------------------------------------------- utilidades de sección
XN_EXT = P.EXTRADOS[:, 0]
XN_INT = P.INTRADOS[:, 0]


TE_MM = 0.4      # espesor del borde de fuga (el S3021 lo tiene cerrado; 0.4 mm es imprimible)


def zu(u, c=P.C_RAIZ):
    return np.interp(u, P.EXTRADOS[:, 0], P.EXTRADOS[:, 1]) + 0.5 * TE_MM / c * np.asarray(u)


def zl(u, c=P.C_RAIZ):
    return np.interp(u, P.INTRADOS[:, 0], P.INTRADOS[:, 1]) - 0.5 * TE_MM / c * np.asarray(u)


def zc(u):
    return (zu(u) + zl(u)) / 2


def a3d(y, u, z_rel=None, z_mm=None):
    """Punto 3D a la estación y, posición relativa u de la cuerda y altura relativa (o en mm)."""
    c = float(P.cuerda(y))
    x = float(P.x_ba(y)) + u * c
    z = z_mm if z_mm is not None else z_rel * c
    return V(x, y, z)


def seccion_perfil(y, u0=0.0, u1=1.0, n=90):
    """Contorno cerrado del perfil entre u0 y u1 (u0 = 0: perfil completo)."""
    s = 0.5 * (1 - np.cos(np.linspace(0, np.pi, n)))
    u = u0 + (u1 - u0) * s
    if u0 == 0:
        # perfil completo: del BF por el extradós al BA y de regreso por el intradós;
        # el polígono se cierra con la arista del BF (espesor TE_MM)
        sup = [a3d(y, ui, zu(ui)) for ui in u[::-1]]
        inf = [a3d(y, ui, zl(ui)) for ui in u[1:]]
    else:
        # tramo u0..u1: extradós de u0 a u1 y de regreso por el intradós; cierra en u0
        sup = [a3d(y, ui, zu(ui)) for ui in u]
        inf = [a3d(y, ui, zl(ui)) for ui in u[::-1]]
    return cq.Wire.makePolygon(sup + inf, close=True)


def loft(wires):
    return cq.Solid.makeLoft(wires, True)


def cilindro(p0, p1, d):
    p0, p1 = V(*p0), V(*p1)
    eje = p1 - p0
    return cq.Solid.makeCylinder(d / 2, eje.Length, p0, eje.normalized())


def caja(xc, yc, zc_, dx, dy, dz):
    return cq.Solid.makeBox(dx, dy, dz, V(xc - dx / 2, yc - dy / 2, zc_ - dz / 2))


AVISOS = []


def restar(a, b, nombre=""):
    """Resta booleana robusta: reintenta con tolerancia difusa y con un desplazamiento mínimo."""
    for intento in range(3):
        try:
            if intento == 0:
                r = a.cut(b)
            elif intento == 1:
                r = a.cut(b, tol=1e-3)
            else:
                r = a.cut(b.translate(V(0.013, 0.011, 0.007)))
            if r.isValid() and r.Volume() > 0:
                return r
        except Exception:
            pass
    AVISOS.append(f"no se pudo restar: {nombre}")
    return a


# ----------------------------------------------------------------- ala rígida
def ala_rigida(version, radios):
    est = [0.0, P.Y_QUIEBRE, P.SEMIALA]
    cuerpo = None
    for a, b in zip(est[:-1], est[1:]):
        s = loft([seccion_perfil(a), seccion_perfil(b)])
        cuerpo = s if cuerpo is None else cuerpo.fuse(s)

    # recortar la zona morfante de cada segmento (se reemplaza por el módulo FishBAC)
    for seg, (y0, y1) in P.SEGMENTOS[version].items():
        xs = P.XS[seg]
        w = []
        for y in (y0, y1):
            c = float(P.cuerda(y)); xb = float(P.x_ba(y))
            w.append(cq.Wire.makePolygon([V(xb + xs * c, y, -40), V(xb + 1.2 * c, y, -40),
                                          V(xb + 1.2 * c, y, 40), V(xb + xs * c, y, 40)], close=True))
        cuerpo = restar(cuerpo, loft(w), "op1")
    # larguero: tubo de 8 mm en el tramo interior y varilla de 4 mm hacia la punta
    zt = float(zc(0.25)) * P.C_RAIZ
    cuerpo = restar(cuerpo, cilindro((P.X_CUARTO, -1, zt), (P.X_CUARTO, 300, zt), 8.2), "op2")
    z280 = float(zc(0.25) * P.cuerda(280)); z700 = float(zc(0.25) * P.cuerda(700))
    cuerpo = restar(cuerpo, cilindro((P.X_CUARTO, 280, z280), (P.X_CUARTO, 700, z700), 4.2), "op3")
    # bolsillo del conector de raíz (MPX de 6 pines) y canal de cables
    xcon = float(P.x_ba(0)) + 0.50 * P.C_RAIZ
    zcon = float(zc(0.50)) * P.C_RAIZ
    cuerpo = restar(cuerpo, caja(xcon, 7.5, zcon, 20.5, 15, 10.5), "op4")
    for seg, (y0, y1) in P.SEGMENTOS[version].items():
        # tubo de torsión y bolsillo del servo (eje del servo en la dirección de la envergadura)
        p0 = a3d(y0, P.X_TUBO, zc(P.X_TUBO)); p1 = a3d(y1, P.X_TUBO, zc(P.X_TUBO))
        cuerpo = restar(cuerpo, cilindro((p0.x, p0.y - 2, p0.z), (p1.x, p1.y + 2, p1.z), 6.6), "op5")
        ys = y0 - P.SERVO["alto"] / 2 - 1
        ps = a3d(ys, P.X_TUBO, zc(P.X_TUBO))
        cuerpo = restar(cuerpo, caja(ps.x, ys, ps.z, P.SERVO["largo"] + 0.6, P.SERVO["alto"] + 0.6,
                                     P.SERVO["espesor"] + 0.6), f"bolsillo del servo {seg}")
        # canal de cables (5 mm) desde la raíz hasta el servo, a x/c = 0.50
        q0 = a3d(0, 0.50, zc(0.50)); q1 = a3d(ys, 0.50, zc(0.50))
        if q1.y > 5:
            cuerpo = restar(cuerpo, cilindro((q0.x, -1, q0.z), (q1.x, q1.y, q1.z), 5.0), "op6")
            cuerpo = restar(cuerpo, cilindro((q1.x, q1.y, q1.z), (ps.x, ps.y, ps.z), 5.0), "op7")
        # ventanas de los carretes (para girar libres dentro del ala)
        for yk, rk in zip(radios[seg]["y"], radios[seg]["r"]):
            pk = a3d(yk, P.X_TUBO, zc(P.X_TUBO))
            cuerpo = restar(cuerpo, cilindro((pk.x, yk - 4, pk.z), (pk.x, yk + 4, pk.z), 2 * rk + 3), "op8")
            # canal de los tendones desde el carrete hasta el inicio de la zona morfante
            xs = P.XS[seg]
            pe = a3d(yk, xs + 0.01, zc(xs))
            cuerpo = restar(cuerpo, caja((pk.x + pe.x) / 2, yk, (pk.z + pe.z) / 2, abs(pe.x - pk.x) + 2, 2.0,
                                         max(2 * rk + 1, 3.0)), f"canal de tendones {seg} y={yk}")
    return cuerpo


# ----------------------------------------------------------------- módulo FishBAC
def peine(y, xs, n_larg, ts, wt, piel):
    """Contorno de la espina con larguerillos a la estación y (polígono cerrado)."""
    c = float(P.cuerda(y))
    u0, u1 = xs, 0.985
    ui = np.linspace(u0 + 1.0 / c, 0.93, n_larg)            # el primero es la pared de anclaje
    tsr = ts / c
    sup, inf = [], []

    def esp_top(u):
        return zc(u) + tsr / 2

    def esp_bot(u):
        return zc(u) - tsr / 2

    sup.append((u0, esp_top(u0)))
    for k, u in enumerate(ui):
        w = (2.0 if k == 0 else wt) / c                      # pared de anclaje de 2 mm
        top = zu(u) - piel / c
        bot = zl(u) + piel / c
        sup += [(u - w / 2, esp_top(u - w / 2)), (u - w / 2, top), (u + w / 2, top), (u + w / 2, esp_top(u + w / 2))]
        inf += [(u - w / 2, esp_bot(u - w / 2)), (u - w / 2, bot), (u + w / 2, bot), (u + w / 2, esp_bot(u + w / 2))]
    sup.append((u1, esp_top(u1)))
    inf.append((u1, esp_bot(u1)))
    pts = sup + inf[::-1] + [(u0, esp_bot(u0))]
    return cq.Wire.makePolygon([a3d(y, u, z) for u, z in pts], close=True)


def espina(seg, y0, y1, radios):
    xs = P.XS[seg]
    L0 = (1 - xs) * float(P.cuerda(y0))
    n = int(round((0.93 - xs) * float(P.cuerda(y0)) / P.LARGUERILLO_PASO)) + 1
    sol = loft([peine(y0, xs, n, P.ESPINA_T, P.LARGUERILLO_T, P.PIEL_T),
                peine(y1, xs, n, P.ESPINA_T, P.LARGUERILLO_T, P.PIEL_T)])
    # orificios de los tendones (superior e inferior) en cada estación de carrete
    for yk, hk in zip(radios[seg]["y"], radios[seg]["h"]):
        c = float(P.cuerda(yk))
        for s in (+1, -1):
            pa = a3d(yk, xs - 0.01, zc(xs) + s * hk / c)
            pb = a3d(yk, P.X_ANCLA, zc(P.X_ANCLA) + s * 0.8 / c)
            sol = restar(sol, cilindro((pa.x, pa.y, pa.z), (pb.x, pb.y, pb.z), 1.2), f"tendón {seg} y={yk}")
    return sol, n, L0


def piel(seg, y0, y1):
    xs = P.XS[seg]
    ext = loft([seccion_perfil(y, xs, 1.0, 60) for y in (y0, y1)])
    # hueco interior: perfil reducido en el espesor de la piel, truncado donde no cabe
    def interior(y):
        c = float(P.cuerda(y))
        t = P.PIEL_T / c
        u = np.linspace(xs - 0.01, 1.0, 60)
        ok = (zu(u) - zl(u)) > 2 * t + 0.6 / c
        u = u[ok]
        sup = [a3d(y, ui, zu(ui) - t) for ui in u[::-1]]
        inf = [a3d(y, ui, zl(ui) + t) for ui in u]
        return cq.Wire.makePolygon(sup + inf, close=True)
    return restar(ext, loft([interior(y0), interior(y1)]), f"piel {seg}")


def carretes(seg, radios):
    sol = None
    for yk, rk in zip(radios[seg]["y"], radios[seg]["r"]):
        pk = a3d(yk, P.X_TUBO, zc(P.X_TUBO))
        cuerpo = cilindro((pk.x, yk - 3, pk.z), (pk.x, yk + 3, pk.z), 2 * rk)
        cuerpo = cuerpo.fuse(cilindro((pk.x, yk - 3.6, pk.z), (pk.x, yk - 3, pk.z), 2 * rk + 2))
        cuerpo = cuerpo.fuse(cilindro((pk.x, yk + 3, pk.z), (pk.x, yk + 3.6, pk.z), 2 * rk + 2))
        cuerpo = restar(cuerpo, cilindro((pk.x, yk - 5, pk.z), (pk.x, yk + 5, pk.z), P.TUBO_D[0] + 0.15), "op9")
        sol = cuerpo if sol is None else sol.fuse(cuerpo)
    return sol


# ----------------------------------------------------------------- vistas
def vista_png(piezas, ruta, titulo):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from mpl_toolkits.mplot3d.art3d import Poly3DCollection
    fig = plt.figure(figsize=(9, 4.2))
    ax = fig.add_subplot(111, projection="3d")
    colores = {"ala_rigida": "#d9dee6", "espina": "#0B2E59", "piel": "#6f86a6", "carretes": "#c58b2b"}
    for nombre, sol in piezas.items():
        verts, tris = sol.tessellate(0.4, 0.3)
        vv = np.array([(v.x, v.y, v.z) for v in verts])
        col = next((c for k, c in colores.items() if nombre.startswith(k)), "#999999")
        alpha = 0.35 if nombre.startswith(("ala", "piel")) else 1.0
        pc = Poly3DCollection([vv[list(t)] for t in tris], facecolor=col, edgecolor="none", alpha=alpha)
        ax.add_collection3d(pc)
    ax.set_xlim(-20, 230); ax.set_ylim(-10, 740); ax.set_zlim(-60, 60)
    ax.set_box_aspect((250, 750, 120), zoom=1.9)
    ax.view_init(elev=38, azim=-125)
    ax.set_axis_off()
    ax.set_title(titulo, color="#0B2E59", fontsize=10, family="serif")
    fig.tight_layout()
    fig.savefig(ruta, dpi=170)
    plt.close(fig)


def corte_png(seg, yk, rk, hk, ruta, servo=False):
    """Corte transversal acotado del módulo morfante en la estación yk."""
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    AZ, GR = "#0B2E59", "#8a8f98"
    c = float(P.cuerda(yk)); xs = P.XS[seg]
    u = np.linspace(0, 1, 400)
    fig, ax = plt.subplots(figsize=(9, 2.9))
    # perfil y zona rígida
    ax.fill_between(u[u <= xs] * c, zl(u[u <= xs]) * c, zu(u[u <= xs]) * c, color="#e6eaf0", lw=0)
    ax.plot(u * c, zu(u) * c, color=AZ, lw=0.8); ax.plot(u * c, zl(u) * c, color=AZ, lw=0.8)
    # piel
    um = u[u >= xs]
    ax.plot(um * c, zu(um) * c, color="#6f86a6", lw=2.2, label=f"piel elastomérica {P.PIEL_T} mm")
    ax.plot(um * c, zl(um) * c, color="#6f86a6", lw=2.2)
    # espina y larguerillos
    ue = np.linspace(xs, 0.985, 100)
    ax.plot(ue * c, zc(ue) * c, color=AZ, lw=1.6, label=f"espina PETG {P.ESPINA_T} mm")
    n = int(round((0.93 - xs) * float(P.cuerda(P.SEGMENTOS['B'][seg][0])) / P.LARGUERILLO_PASO)) + 1
    for k, ui in enumerate(np.linspace(xs + 1.0 / c, 0.93, n)):
        ax.plot([ui * c] * 2, [zl(ui) * c + P.PIEL_T, zu(ui) * c - P.PIEL_T], color=AZ, lw=2.0 if k == 0 else 0.8)
    # tendones
    xc_ = P.X_TUBO * c; zc0 = float(zc(P.X_TUBO)) * c
    for s in (+1, -1):
        za = float(zc(xs)) * c + s * hk
        zb = float(zc(P.X_ANCLA)) * c + s * 0.8
        ax.plot([xc_, xs * c, P.X_ANCLA * c], [zc0 + s * rk, za, zb], color="#c58b2b", lw=1.0,
                label="tendones Dyneema 0.6 mm" if s > 0 else None)
    # carrete, tubo, larguero, servo
    ax.add_patch(plt.Circle((xc_, zc0), rk, fill=False, color="#c58b2b", lw=1.2))
    ax.add_patch(plt.Circle((xc_, zc0), P.TUBO_D[0] / 2, color=GR, alpha=0.6))
    ax.add_patch(plt.Circle((0.25 * c, float(zc(0.25)) * c), 4.0 if yk < 300 else 2.0, color=GR, alpha=0.6))
    if servo:
        ax.add_patch(plt.Rectangle((xc_ - P.SERVO["largo"] / 2, zc0 - P.SERVO["espesor"] / 2), P.SERVO["largo"],
                                   P.SERVO["espesor"], fill=False, ls="--", color=AZ))
    # cotas
    ax.annotate("", xy=(xs * c, -0.06 * c), xytext=(c, -0.06 * c), arrowprops=dict(arrowstyle="<->", color=GR, lw=0.7))
    ax.text((xs + 1) / 2 * c, -0.075 * c, f"zona morfante {100 * (1 - xs):.0f} % = {(1 - xs) * c:.0f} mm", ha="center",
            va="top", fontsize=7, color=GR)
    ax.annotate("", xy=(0, -0.10 * c), xytext=(c, -0.10 * c), arrowprops=dict(arrowstyle="<->", color=GR, lw=0.7))
    ax.text(c / 2, -0.115 * c, f"cuerda {c:.0f} mm (y = {yk:.0f} mm)", ha="center", va="top", fontsize=7, color=GR)
    ax.annotate(f"carrete r = {rk:.1f} mm sobre tubo de {P.TUBO_D[0]:.0f} mm", xy=(xc_, zc0 + rk),
                xytext=(xc_ - 0.15 * c, float(zu(P.X_TUBO)) * c + 0.035 * c), fontsize=6.5, color="#8a5d12",
                arrowprops=dict(arrowstyle="-", color="#8a5d12", lw=0.5))
    ax.text(xs * c + 2, float(zc(xs)) * c + hk + 1.5, f"brazo {hk:.1f} mm", fontsize=6.5, color="#8a5d12")
    ax.set_aspect("equal"); ax.axis("off")
    ax.set_ylim(-0.14 * c, 0.12 * c)
    ax.legend(loc="upper right", fontsize=6.5, frameon=False)
    ax.set_title(f"Corte del {'alerón' if seg == 'aleron' else 'flap'} morfante en y = {yk:.0f} mm", color=AZ, fontsize=9,
                 family="serif", loc="left")
    fig.tight_layout(); fig.savefig(ruta, dpi=200); plt.close(fig)


# ----------------------------------------------------------------- principal
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--version", default="ambas", choices=["A", "B", "ambas"])
    ap.add_argument("--sin-stl", action="store_true")
    ap.add_argument("--solo-cortes", action="store_true")
    a = ap.parse_args()
    an = json.loads(ANALISIS.read_text(encoding="utf-8"))["actuador"]
    radios = {s: dict(y=v["y_carretes_mm"], r=v["radios_carrete_mm"], h=v["brazo_tendon_mm"]) for s, v in an.items()}
    img = AQUI.parent / "02_Concepto" / "img"
    for seg in ("aleron", "flap"):
        k = 0
        corte_png(seg, radios[seg]["y"][k], radios[seg]["r"][k], radios[seg]["h"][k], img / f"corte_{seg}.png")
    if a.solo_cortes:
        return

    dens = dict(petg=1.27, tpu=1.21, silicon=1.15, lwpla_cascara=0.45 * 0.75)  # g/cm³; LW-PLA: g/cm² por mm
    resumen = {}
    for ver in (["A", "B"] if a.version == "ambas" else [a.version]):
        out = AQUI / "salida" / ver
        out.mkdir(parents=True, exist_ok=True)
        piezas = {"ala_rigida": ala_rigida(ver, radios)}
        info = {}
        for seg, (y0, y1) in P.SEGMENTOS[ver].items():
            esp, n, L0 = espina(seg, y0, y1, radios)
            piezas[f"espina_{seg}"] = esp
            piezas[f"piel_{seg}"] = piel(seg, y0, y1)
            piezas[f"carretes_{seg}"] = carretes(seg, radios)
            info[seg] = dict(larguerillos=n, longitud_morfante_raiz_mm=round(L0, 1))
        masas = {}
        for nombre, sol in piezas.items():
            vol = sol.Volume() / 1000.0                          # cm³
            if nombre == "ala_rigida":
                area = sol.Area() / 100.0                        # cm²
                masas[nombre] = dict(volumen_cm3=round(vol, 1), area_cm2=round(area, 1),
                                     masa_g_impresa_LWPLA=round(area * 0.045 * 0.75 * 1.25, 1),
                                     nota="cáscara de 0.45 mm de LW-PLA espumado (0.75 g/cm³) + 25 % de costillas internas")
            elif nombre.startswith("piel"):
                masas[nombre] = dict(volumen_cm3=round(vol, 2), masa_g_silicon=round(vol * dens["silicon"], 1))
            elif nombre.startswith("espina"):
                seg = nombre.split("_", 1)[1]
                y0, y1 = P.SEGMENTOS[ver][seg]
                L_med = (1 - P.XS[seg]) * float((P.cuerda(y0) + P.cuerda(y1)) / 2)
                placa = P.ESPINA_T * L_med * (y1 - y0) / 1000.0     # cm³ de la espina sola
                aligerada = placa + P.LARGUERILLO_ALIGERADO * (vol - placa)
                masas[nombre] = dict(volumen_cm3=round(vol, 2), masa_g_PETG=round(vol * dens["petg"], 1),
                                     masa_g_PETG_con_ventanas=round(aligerada * dens["petg"], 1))
            else:
                masas[nombre] = dict(volumen_cm3=round(vol, 2), masa_g_PETG=round(vol * dens["petg"], 1))
            cq.exporters.export(cq.Workplane().add(sol), str(out / f"{nombre}.step"))
            if not a.sin_stl and nombre != "ala_rigida":
                cq.exporters.export(cq.Workplane().add(sol), str(out / f"{nombre}.stl"), tolerance=0.05, angularTolerance=0.1)
        ensamble = cq.Assembly(name=f"ala_morfante_{ver}")
        for nombre, sol in piezas.items():
            ensamble.add(sol, name=nombre)
        ensamble.save(str(out / f"ensamble_version_{ver}.step"))
        (out / "masas.json").write_text(json.dumps(dict(masas=masas, segmentos=info), indent=2, ensure_ascii=False),
                                        encoding="utf-8")
        vista_png(piezas, out / f"vista_version_{ver}.png",
                  f"Versión {ver}: " + ("alerón morfante" if ver == "A" else "alerón y flap morfantes") + " (semiala izquierda)")
        resumen[ver] = masas
        print(f"Versión {ver}:")
        for k, v in masas.items():
            print(f"  {k}: {v}")
        print(f"  segmentos: {info}")
    if AVISOS:
        print("AVISOS:")
        for aviso in AVISOS:
            print("  " + aviso)


if __name__ == "__main__":
    main()

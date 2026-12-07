"""Diagrama de cableado del ala morfante (versiones A y B) para el Bixler 3 de la UNAQ.

Genera img/cableado_version_A.png e img/cableado_version_B.png.
Asignación de salidas (sin cruces en el mazo):
  MAIN1 CS0 alerón izq. · MAIN2 CS1 elevador · MAIN3 CS2 timón · MAIN4 Motor 1 (ESC)
  MAIN5 CS4 flap izq. (B) · MAIN6 CS3 alerón der. · MAIN7 CS5 flap der. (B) · MAIN8 libre
"""
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch

IMG = Path(__file__).resolve().parent / "img"
AZ, GR, ROJO, NEGRO = "#0B2E59", "#8a8f98", "#b03a2e", "#222222"
plt.rcParams.update({"font.family": "serif", "font.size": 7})


def caja(ax, x, y, w, h, texto="", color=AZ, relleno="#eef1f5", fs=7):
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0.02,rounding_size=0.1",
                                fc=relleno, ec=color, lw=1))
    if texto:
        ax.text(x + w / 2, y + h / 2, texto, ha="center", va="center", fontsize=fs, color=NEGRO)


def linea(ax, pts, color, lw=1.3, ls="-"):
    xs, ys = zip(*pts)
    ax.plot(xs, ys, color=color, lw=lw, ls=ls, solid_capstyle="round", solid_joinstyle="round")


def dibujar(version):
    B = version == "B"
    fig, ax = plt.subplots(figsize=(11, 6.4))
    ax.set_xlim(0, 22); ax.set_ylim(0, 12.6); ax.axis("off")

    # ------------------------------------------------ potencia
    caja(ax, 0.3, 9.4, 2.6, 1.1, "Batería LiPo 4S\n14.0–16.8 V")
    caja(ax, 3.6, 9.4, 2.9, 1.1, "Módulo de potencia\nde la Pixhawk 6X")
    caja(ax, 3.6, 11.2, 2.9, 0.9, "ESC\n(señal desde MAIN4)")
    caja(ax, 0.3, 11.2, 2.6, 0.9, "Motor propulsor\n(sin cambios)", color=GR)
    caja(ax, 3.6, 7.5, 2.9, 1.1, "UBEC conmutado\n6.0 V · ≥ 5 A continuos")
    linea(ax, [(2.9, 9.95), (3.6, 9.95)], ROJO, 2.2)
    linea(ax, [(5.05, 10.5), (5.05, 11.2)], ROJO, 2.0)
    linea(ax, [(5.05, 9.4), (5.05, 8.6)], ROJO, 1.6)
    linea(ax, [(2.9, 11.65), (3.6, 11.65)], GR, 1.6)
    ax.text(3.25, 11.85, "3 fases", ha="center", fontsize=5.8, color=GR)
    ax.text(0.3, 9.05, "Potencia: 12–14 AWG.\nEl cable rojo (BEC) del ESC\nno se conecta a la Pixhawk.",
            fontsize=6, color=GR, va="top")

    # ------------------------------------------------ Pixhawk
    caja(ax, 7.4, 2.4, 3.6, 9.7, relleno="#f7f8fa")
    ax.text(9.2, 11.7, "Pixhawk 6X", ha="center", fontsize=9.5, color=AZ, weight="bold")
    ax.text(9.2, 11.3, "PX4 v1.17 · I/O PWM OUT (MAIN)", ha="center", fontsize=6.3, color=GR)
    linea(ax, [(6.5, 9.95), (7.4, 9.95)], AZ, 1.4)
    ax.text(6.95, 10.1, "POWER1", ha="center", fontsize=5.8, color=GR)
    linea(ax, [(6.5, 8.05), (6.95, 8.05), (6.95, 2.9), (7.4, 2.9)], ROJO, 1.6)
    ax.text(4.1, 7.2, "+6 V y GND al riel (+/−) de MAIN,\ncon capacitor de 1000 µF / 10 V", fontsize=6,
            color=ROJO, va="top")

    salidas = [("MAIN1", "CS0 · alerón morfante izq.", True, AZ),
               ("MAIN2", "CS1 · elevador", True, GR),
               ("MAIN3", "CS2 · timón", True, GR),
               ("MAIN4", "Motor 1 · ESC", True, GR),
               ("MAIN5", "CS4 · flap morfante izq.", B, AZ),
               ("MAIN6", "CS3 · alerón morfante der.", True, AZ),
               ("MAIN7", "CS5 · flap morfante der.", B, AZ),
               ("MAIN8", "libre", True, GR)]
    ys = [10.6 - 0.95 * i for i in range(8)]
    for (pin, txt, act, col), y in zip(salidas, ys):
        al = 1.0 if act else 0.25
        ax.text(10.85, y, pin, ha="right", va="center", fontsize=7, color=NEGRO, alpha=al, weight="bold")
        ax.text(7.6, y, txt, ha="left", va="center", fontsize=6.2, color=col, alpha=al)
    ax.text(9.2, 2.65, "Servos a 50 Hz. RC, telemetría, Pitot y\nRaspberry Pi 5 sin cambios.",
            ha="center", fontsize=5.8, color=GR)

    # ------------------------------------------------ mazo del fuselaje (carriles sin cruces)
    conL = (13.4, 7.0, 1.5, 3.0)
    conR = (13.4, 2.6, 1.5, 3.0)
    caja(ax, *conL, "Conector\nMPX 6 pines\nraíz izq.", fs=6.5)
    caja(ax, *conR, "Conector\nMPX 6 pines\nraíz der.", fs=6.5)
    yLa, yLf, yRa, yRf = 9.1, 7.5, 4.7, 3.1
    rutas = [(ys[0], yLa, 11.6, True), (ys[4], yLf, 11.6, B), (ys[5], yRa, 12.4, True), (ys[6], yRf, 11.6, B)]
    for y0, y1, xl, act in rutas:
        if act:
            linea(ax, [(11.0, y0), (xl, y0), (xl, y1), (13.4, y1)], AZ)
    ax.text(11.1, 2.05, "Fuselaje: extensiones de 26 AWG trenzadas,\n"
                        "~300 mm de la Pixhawk a cada conector,\nlejos de los cables del ESC y del motor.",
            fontsize=6, color=GR, va="top")

    # ------------------------------------------------ semialas
    def semiala(y0, lado, ya, yf):
        caja(ax, 15.6, y0, 6.1, 3.6, relleno="#ffffff")
        ax.text(18.65, y0 + 3.25, f"Semiala {lado}", ha="center", fontsize=8, color=AZ, weight="bold")
        caja(ax, 18.9, ya - 0.45, 2.6, 0.9, "Servo KST X08 Plus\nalerón morfante", fs=6.2)
        linea(ax, [(14.9, ya), (18.9, ya)], AZ)
        ax.text(15.8, ya + 0.12, "26 AWG · ~450 mm · canal de 5 mm", fontsize=5.6, color=GR, va="bottom")
        if B:
            caja(ax, 18.9, yf - 0.45, 2.6, 0.9, "Servo KST X08 Plus\nflap morfante", fs=6.2)
            linea(ax, [(14.9, yf), (18.9, yf)], AZ)
            ax.text(15.8, yf + 0.12, "26 AWG · ~100 mm", fontsize=5.6, color=GR, va="bottom")
        else:
            ax.text(20.2, yf, "pines 4–6 del conector\nreservados para la versión B", ha="center",
                    va="center", fontsize=5.8, color=GR)

    semiala(6.6, "izquierda", yLa, yLf)
    semiala(2.2, "derecha", yRa, yRf)
    ax.text(15.6, 2.05, "Pinout del conector (ambos lados):\n1 GND · 2 +6 V · 3 señal alerón ·\n"
                        "4 GND · 5 +6 V · 6 señal flap", fontsize=6, color=NEGRO, va="top")
    titulo = "Versión A: alerones morfantes" if not B else "Versión B: alerones y flaps morfantes"
    ax.text(0.3, 0.55, f"Cableado del ala morfante del Bixler 3 · {titulo}", fontsize=9.5, color=AZ)
    fig.tight_layout()
    fig.savefig(IMG / f"cableado_version_{version}.png", dpi=200)
    plt.close(fig)


if __name__ == "__main__":
    IMG.mkdir(exist_ok=True)
    for v in ("A", "B"):
        dibujar(v)
    print("listo")

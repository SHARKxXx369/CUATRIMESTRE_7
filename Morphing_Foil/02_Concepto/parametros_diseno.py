"""Parámetros del ala morfante para el Bixler 3 (fuente única para análisis y CAD).

Unidades: mm, g, N, s, salvo indicación. y = 0 en la raíz de la semiala (cara que toca
el fuselaje), positiva hacia la punta. x = 0 en el borde de ataque de la raíz.

La planta es la HIPÓTESIS del documento 01_Antecedentes/06 (tramo interior de cuerda
constante y tramo exterior trapezoidal, cuarto de cuerda recto). Se debe sustituir por
la medición real (procedimiento 09) antes de fabricar.
"""
from pathlib import Path

import numpy as np

RAIZ = Path(__file__).resolve().parents[1]          # Morphing_Foil/
PERFIL_DAT = RAIZ / "01_Antecedentes" / "datos" / "s3021.dat"

# ---------------------------------------------------------------- planta
ENVERGADURA = 1550.0          # punta a punta, con fuselaje (fabricante)
ANCHO_FUSELAJE = 90.0         # w_f (Stanford)
SEMIALA = (ENVERGADURA - ANCHO_FUSELAJE) / 2       # 730 mm
C_RAIZ = 205.0
C_PUNTA = 90.0
Y_QUIEBRE = 360.0             # fin del tramo de cuerda constante (por medir)
X_CUARTO = 0.25 * C_RAIZ      # línea del cuarto de cuerda (recta, flecha 0)


def cuerda(y):
    y = np.asarray(y, dtype=float)
    t = np.clip((y - Y_QUIEBRE) / (SEMIALA - Y_QUIEBRE), 0, 1)
    return np.where(y <= Y_QUIEBRE, C_RAIZ, C_RAIZ + (C_PUNTA - C_RAIZ) * t)


def x_ba(y):
    """Borde de ataque, con el cuarto de cuerda recto."""
    return X_CUARTO - 0.25 * cuerda(y)


def area_total_m2():
    y = np.linspace(0, SEMIALA, 2001)
    semi = np.trapezoid(cuerda(y), y)
    return (2 * semi + ANCHO_FUSELAJE * C_RAIZ) / 1e6


# ---------------------------------------------------------------- perfil
def _perfil():
    pts = []
    for linea in PERFIL_DAT.read_text().splitlines():
        p = linea.split()
        try:
            pts.append((float(p[0]), float(p[1])))
        except (ValueError, IndexError):
            continue
    p = np.array(pts)
    i = int(np.argmin(p[:, 0]))
    ext, intr = p[: i + 1][::-1], p[i:]
    return p, ext, intr


PERFIL, EXTRADOS, INTRADOS = _perfil()


def espesor_rel(xc):
    yu = np.interp(xc, EXTRADOS[:, 0], EXTRADOS[:, 1])
    yl = np.interp(xc, INTRADOS[:, 0], INTRADOS[:, 1])
    return yu - yl


def media_rel(xc):
    yu = np.interp(xc, EXTRADOS[:, 0], EXTRADOS[:, 1])
    yl = np.interp(xc, INTRADOS[:, 0], INTRADOS[:, 1])
    return (yu + yl) / 2


# ---------------------------------------------------------------- borde morfante
# Iteración 2 (15 nov 2026). La iteración 1 (x_s = 0.70 en todo, espina de 1.0 mm,
# alerón de y = 395 a 695 mm) no cerraba: par del servo 3 veces mayor que el disponible
# y brazo del tendón de 0.6 mm en la punta. Ver 02_Concepto/02_diseno_ala_morfante.md.
XS = {"aleron": 0.60, "flap": 0.65}   # inicio de la zona morfante (fracción de cuerda)
X_ANCLA = 0.96                # anclaje de los tendones en la espina (fracción de cuerda)
X_TUBO = 0.40                 # eje del tubo de torsión y de los carretes
ESPINA_T = 0.6                # espesor de la espina (mm), PETG
ESPINA_E = 2.1e9              # módulo de Young del PETG impreso (Pa), valor típico
LARGUERILLO_PASO = 7.0        # separación de los larguerillos (mm)
LARGUERILLO_T = 0.6           # espesor de los larguerillos (mm)
PIEL_T = 0.3                  # piel elastomérica (mm): látex o silicón; con 0.6 mm pesaba 21 g por alerón
LARGUERILLO_ALIGERADO = 0.5   # fracción de material que queda en los larguerillos con ventanas
HOLGURA_TENDON = 0.6          # el tendón corre en una ranura de los larguerillos bajo la piel (mm)

# Segmentos morfantes (y inicial, y final) por versión
SEGMENTOS = {
    "A": {"aleron": (380.0, 620.0)},
    "B": {"flap": (20.0, 340.0), "aleron": (380.0, 620.0)},
}
DEFLEXION = {"aleron": (-10.0, 10.0), "flap": (-3.0, 15.0)}   # grados equivalentes, + abajo
N_CARRETES = {"aleron": 3, "flap": 3}

# Tendón: trenza de Dyneema (UHMWPE) presestirada de 0.6 mm. Módulo efectivo y área de
# fibra conservadores (la trenza es menos rígida que la fibra). Con 0.4 mm el
# estiramiento llegaba al 25 % del recorrido del tendón (iteración 2).
TENDON = dict(nombre="Dyneema 0.6 mm presestirado", E_Pa=50e9, area_mm2=0.17, rotura_N=400.0)

# ---------------------------------------------------------------- actuador
SERVO = dict(nombre="KST X08 Plus", masa_g=9.0, espesor=8.0, largo=23.5, alto=16.8,
             par_6V_Nm=3.85 * 9.81 / 100, par_74V_Nm=4.84 * 9.81 / 100,
             v_min=3.8, v_max=8.4)
SERVO_RECORRIDO_DEG = 45.0    # ± grados de giro del servo para el recorrido completo
CARRETE_R_MIN = 3.5           # radio mínimo del carrete (mm): tubo de 6 mm + pared + tendón
TUBO_D = (6.0, 4.0)           # tubo de torsión de carbono enrollado, D x d (mm)
TUBO_G = 15e9                 # módulo de cortante del tubo enrollado (Pa), valor típico

# ---------------------------------------------------------------- condiciones
RHO_SL = 1.225
RHO_QRO = 0.99                # Querétaro, 1,900 m, 10 °C
MASA_KG = 1.20                # configuración UNAQ estimada (por pesar); Stanford: 1.048
V_CRUCERO = 13.0
V_MAX = 22.0
V_DISENO = 25.0               # velocidad de diseño de cargas (picada moderada)
V_FLAPS = 16.0                # velocidad máxima con flaps de más de +3° (V_FE)

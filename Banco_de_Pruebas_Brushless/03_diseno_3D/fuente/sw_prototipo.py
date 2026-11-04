"""
sw_prototipo.py — genera en SolidWorks el prototipo conceptual v4 (dos etapas flotantes).
Crea un .SLDPRT por pieza y un ensamble en 03_diseno_3D/solidworks_v4_prototipo/.

Ejes del ensamble: X = eje del motor/empuje, Y = vertical, Z = lateral. Medidas en mm.
Las piezas quedan colocadas por coordenadas, sin relaciones de posición.
Uso (SolidWorks instalado):  python sw_prototipo.py
"""
import pathlib
import pythoncom
import win32com.client as wc
from win32com.client import VARIANT

SALIDA = pathlib.Path(__file__).resolve().parent.parent / "solidworks_v4_prototipo"
SALIDA.mkdir(exist_ok=True)
MM = 0.001
EJE_Y = 190.0      # altura del eje del motor
R = 20.0           # brazo de torque
LZ = 12.7          # sección de la celda

# nombre: (tipo, medidas), en mm
# caja = (dx, dy, dz); cilindro = (diámetro, largo en X); buje = (lado, largo en X, diámetro interior)
PIEZAS = {
    "01_base": ("caja", (300, 10, 200)),
    "02_bloque_flexion": ("caja", (20, 20, 80)),
    "03_flexion": ("placa", (1, 100, 80)),
    "04_carro": ("caja", (180, 12, 100)),
    "05_poste_empuje": ("caja", (20, 70, 20)),
    "06_celda_10kg": ("caja", (LZ, LZ, 80)),
    "07_colgante_empuje": ("caja", (20, 37.3, 20)),
    "08_pedestal_buje": ("caja", (40, 18, 60)),
    "09_alojamiento_rodamientos": ("buje", (60, 40, 32)),
    "10_eje_torque": ("cilindro", (12, 100)),
    "11_brazo_torque": ("caja", (12, 12, 56)),
    "12_poste_torque": ("caja", (20, 29.3, 20)),
    "13_celda_5kg": ("caja", (80, LZ, LZ)),
    "14_placa_motor": ("cilindro", (50, 6)),
    "15_motor_2814": ("cilindro", (35, 40)),
    "16_helice_8in_envolvente": ("cilindro", (203.2, 2)),
}

# (pieza, centro x, y, z)
UBICACION = [
    ("01_base", 0, 5, 0),
    ("02_bloque_flexion", -60, 20, 0), ("02_bloque_flexion", 60, 20, 0),
    ("03_flexion", -60, 80, 0), ("03_flexion", 60, 80, 0),
    ("04_carro", -20, 136, 0),
    ("05_poste_empuje", 0, 45, -30),
    ("06_celda_10kg", 0, 86.35, 0),
    ("07_colgante_empuje", 0, 111.35, 30),
    ("08_pedestal_buje", 0, 151, 0),
    ("09_alojamiento_rodamientos", 0, EJE_Y, 0),
    ("10_eje_torque", 10, EJE_Y, 0),
    ("11_brazo_torque", -30, EJE_Y, 0),
    ("12_poste_torque", -95, 156.65, R), ("12_poste_torque", -95, 156.65, -R),
    ("13_celda_5kg", -65, 177.65, R), ("13_celda_5kg", -65, 177.65, -R),
    ("14_placa_motor", 63, EJE_Y, 0),
    ("15_motor_2814", 86, EJE_Y, 0),
    ("16_helice_8in_envolvente", 108, EJE_Y, 0),
]


def plano(doc, indice):
    """indice 0 = Alzado (XY), 2 = Vista lateral (YZ); no depende del idioma."""
    f = doc.FirstFeature
    n = 0
    while f:
        if f.GetTypeName2 == "RefPlane":
            if n == indice:
                return f
            n += 1
        f = f.GetNextFeature
    raise RuntimeError("plano no encontrado")


def extruir(doc, largo):
    r = doc.FeatureManager.FeatureExtrusion2(
        True, False, False, 6, 0, largo * MM, 0, False, False, False, False, 0.0, 0.0,
        False, False, False, False, True, True, True, 0, 0.0, False)
    if r is None:
        raise RuntimeError("falló la extrusión")


def crear_pieza(sw, plantilla, nombre, tipo, m):
    doc = sw.NewDocument(plantilla, 0, 0, 0)
    sk = doc.SketchManager
    plano(doc, 0 if tipo == "caja" else 2).Select2(False, 0)
    sk.InsertSketch(True)
    sk.AddToDB = True   # sin ajuste automático a geometría cercana
    if tipo == "caja":
        sk.CreateCenterRectangle(0, 0, 0, m[0] / 2 * MM, m[1] / 2 * MM, 0)
        largo = m[2]
    elif tipo == "placa":
        sk.CreateCenterRectangle(0, 0, 0, m[2] / 2 * MM, m[1] / 2 * MM, 0)
        largo = m[0]
    elif tipo == "cilindro":
        sk.CreateCircleByRadius(0, 0, 0, m[0] / 2 * MM)
        largo = m[1]
    else:
        sk.CreateCenterRectangle(0, 0, 0, m[0] / 2 * MM, m[0] / 2 * MM, 0)
        sk.CreateCircleByRadius(0, 0, 0, m[2] / 2 * MM)
        largo = m[1]
    sk.AddToDB = False
    extruir(doc, largo)
    ruta = str(SALIDA / f"{nombre}.SLDPRT")
    doc.SaveAs(ruta)
    sw.CloseDoc(doc.GetTitle)
    return ruta


def main():
    sw = wc.Dispatch("SldWorks.Application")
    sw.Visible = True
    t_pieza = sw.GetUserPreferenceStringValue(8)
    t_ens = sw.GetUserPreferenceStringValue(9)
    rutas = {n: crear_pieza(sw, t_pieza, n, *d) for n, d in PIEZAS.items()}

    err = VARIANT(pythoncom.VT_BYREF | pythoncom.VT_I4, 0)
    warn = VARIANT(pythoncom.VT_BYREF | pythoncom.VT_I4, 0)
    ens = sw.NewDocument(t_ens, 0, 0, 0)
    titulo = ens.GetTitle
    for nombre, x, y, z in UBICACION:
        sw.OpenDoc6(rutas[nombre], 1, 1, "", err, warn)
        sw.ActivateDoc3(titulo, False, 0, err)
        ens.AddComponent5(rutas[nombre], 0, "", False, "", x * MM, y * MM, z * MM)
    ens.EditRebuild3
    ens.ShowNamedView2("", 7)
    ens.ViewZoomtofit2
    ens.SaveAs(str(SALIDA / "banco_v4_prototipo.SLDASM"))
    ens.SaveAs(str(SALIDA / "banco_v4_prototipo_iso.png"))
    ens.SaveAs(str(SALIDA / "banco_v4_prototipo.STEP"))
    print("componentes:", ens.GetComponentCount(False))


if __name__ == "__main__":
    main()

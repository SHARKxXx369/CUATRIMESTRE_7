"""
Convierte el BOM y las posiciones exportadas por KiCad al formato de JLCPCB
(plantillas Sample-BOM_JLCSMT y JLCSMT_Sample_CPL).

Uso:
    python exportar_jlc.py <carpeta fabricacion/ensamble>
"""
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import diseno as D

# Números de parte de LCSC/JLCPCB verificados. Los que faltan se eligen en el
# buscador de piezas de JLCPCB al subir el BOM (el campo es opcional).
LCSC = {
    "D1": "C402218", "D2": "C402218",          # 1N5819 (LGE)
    "D3": "C2848301",                          # P6KE30A (LGE)
    "U1": "C6886877",                          # TRACO TSR 1-2450 (revisar stock)
    "J4": "C2718488", "J5": "C2718488", "J6": "C2718488",   # hembra 1x4 2.54
    "J7": "C40877", "J8": "C40877", "J9": "C40877",         # hembra 1x6 2.54
    "J10": "C157991", "J11": "C157991", "J12": "C157991",   # JST B5B-XH-A
}

# Descripción genérica para que JLCPCB agrupe y encuentre los conectores
COMENTARIO = {"J1": "Terminal block 2P 5.08mm", "J2": "Female header 1x22 2.54mm",
              "J3": "Female header 1x22 2.54mm", "J13": "Male header 1x6 2.54mm"}
for _i in (1, 2, 3):
    COMENTARIO[f"J{3 + _i}"] = "Female header 1x4 2.54mm"
    COMENTARIO[f"J{6 + _i}"] = "Female header 1x6 2.54mm"
    COMENTARIO[f"J{9 + _i}"] = "JST B5B-XH-A"

carpeta = sys.argv[1]
os.makedirs(os.path.join(carpeta, "JLCPCB"), exist_ok=True)

# BOM: Comment, Designator, Footprint, JLCPCB Part #  (agrupado por pieza igual)
grupos = {}
for ref, (_, huella, valor, _, _) in D.COMPONENTES.items():
    if ref.startswith("H"):
        continue                                   # taladros de montaje
    clave = (COMENTARIO.get(ref, valor), huella.split(":")[1], LCSC.get(ref, ""))
    grupos.setdefault(clave, []).append(ref)

with open(os.path.join(carpeta, "JLCPCB", "BOM_JLCPCB.csv"), "w", newline="", encoding="utf-8") as f:
    w = csv.writer(f)
    w.writerow(["Comment", "Designator", "Footprint", "JLCPCB Part #"])
    for (valor, huella, parte), refs in sorted(grupos.items(), key=lambda g: g[1][0]):
        w.writerow([valor, ",".join(refs), huella, parte])

# CPL: Designator, Mid X, Mid Y, Layer, Rotation
with open(os.path.join(carpeta, "posiciones.csv"), encoding="utf-8") as f:
    filas = list(csv.DictReader(f))
with open(os.path.join(carpeta, "JLCPCB", "CPL_JLCPCB.csv"), "w", newline="", encoding="utf-8") as f:
    w = csv.writer(f)
    w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
    for r in filas:
        w.writerow([r["Ref"], f'{float(r["PosX"]):.4f}mm', f'{float(r["PosY"]):.4f}mm',
                    "Top" if r["Side"] == "top" else "Bottom", f'{float(r["Rot"]):g}'])

print("BOM y CPL de JLCPCB en", os.path.join(carpeta, "JLCPCB"))

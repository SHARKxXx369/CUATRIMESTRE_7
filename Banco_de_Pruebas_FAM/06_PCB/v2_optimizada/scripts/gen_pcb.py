"""
Genera la placa (sin rutear) a partir de diseno.py y exporta el .dsn para Freerouting.

Uso (con el Python de KiCad 9):
    "C:/Program Files/KiCad/10.0/bin/python.exe" gen_pcb.py <carpeta_salida>
"""
import math
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(__file__))
import diseno as D

LIB_FP = os.path.join(os.path.dirname(sys.executable), "..", "share", "kicad", "footprints")
OX, OY = 100.0, 50.0            # desplazamiento de la placa dentro de la hoja

salida = sys.argv[1]
nombre = "BancoFAM_v2"
ruta_pcb = os.path.join(salida, nombre + ".kicad_pcb")


def mm(x, y):
    return pcbnew.VECTOR2I(pcbnew.FromMM(OX + x), pcbnew.FromMM(OY + y))


board = pcbnew.NewBoard(ruta_pcb)

# ---------------- Reglas ----------------
ds = board.GetDesignSettings()
ds.m_MinClearance = pcbnew.FromMM(0.2)
ds.m_TrackMinWidth = pcbnew.FromMM(0.2)
ds.m_ViasMinSize = pcbnew.FromMM(0.6)
ds.m_MinThroughDrill = pcbnew.FromMM(0.3)
ds.m_CopperEdgeClearance = pcbnew.FromMM(0.5)
ds.m_HoleClearance = pcbnew.FromMM(0.25)

ns = ds.m_NetSettings
defecto = ns.GetDefaultNetclass()
defecto.SetClearance(pcbnew.FromMM(0.25))
defecto.SetTrackWidth(pcbnew.FromMM(0.4))
defecto.SetViaDiameter(pcbnew.FromMM(0.8))
defecto.SetViaDrill(pcbnew.FromMM(0.4))

potencia = pcbnew.NETCLASS("Potencia")
potencia.SetClearance(pcbnew.FromMM(0.3))
potencia.SetTrackWidth(pcbnew.FromMM(0.8))
potencia.SetViaDiameter(pcbnew.FromMM(1.0))
potencia.SetViaDrill(pcbnew.FromMM(0.5))
potencia.SetPriority(0)
ns.SetNetclass("Potencia", potencia)
for red in D.REDES_POTENCIA:
    ns.SetNetclassPatternAssignment(red, "Potencia")

# ---------------- Redes ----------------
redes = {}
for ref, nombres in D.NOMBRES_PIN.items():
    pads = D.COMPONENTES[ref][4]
    for num, nom in nombres.items():
        if num not in pads:
            pads[num] = f"unconnected-({ref}-{nom}-Pad{num})"
for _, _, _, _, pads in D.COMPONENTES.values():
    for red in pads.values():
        if red not in redes:
            item = pcbnew.NETINFO_ITEM(board, red)
            board.Add(item)
            redes[red] = item

# ---------------- Componentes ----------------
DIRECCIONES = {"+x": (1, 0), "-x": (-1, 0), "+y": (0, 1), "-y": (0, -1)}


def pad_por_numero(fp, numero):
    for p in fp.Pads():
        if p.GetNumber() == str(numero):
            return p
    return None


for ref, (simbolo, huella, valor, (x, y, direccion), pads) in D.COMPONENTES.items():
    lib, nombre_fp = huella.split(":")
    fp = pcbnew.FootprintLoad(os.path.join(LIB_FP, lib + ".pretty"), nombre_fp)
    if fp is None:
        raise SystemExit(f"No se encontro la huella {huella}")
    fp.SetFPID(pcbnew.LIB_ID(lib, nombre_fp))
    fp.SetReference(ref)
    fp.SetPath(pcbnew.KIID_PATH("/" + D.uuid_simbolo(ref)))
    fp.SetSheetname("Root")
    fp.SetSheetfile(nombre + ".kicad_sch")
    fp.SetValue(valor)
    board.Add(fp)

    p1 = pad_por_numero(fp, 1)
    p2 = pad_por_numero(fp, 2)
    if direccion and p1 and p2:
        # Rotación en la que el pad 2 queda más cerca de la dirección pedida
        # (algunas huellas, como los polyfuse, tienen los pads en diagonal)
        objetivo = DIRECCIONES[direccion]

        def alineacion(angulo):
            fp.SetOrientationDegrees(angulo)
            d = p2.GetPosition() - p1.GetPosition()
            return (d.x * objetivo[0] + d.y * objetivo[1]) / math.hypot(d.x, d.y)

        fp.SetOrientationDegrees(max((0, 90, 180, 270), key=alineacion))
        fp.Move(mm(x, y) - p1.GetPosition())
    else:
        fp.SetPosition(mm(x, y))

    for numero, red in pads.items():
        for p in fp.Pads():
            if p.GetNumber() == str(numero):
                p.SetNet(redes[red])

    # Referencias legibles y fuera de los pads
    fp.Reference().SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(1.0), pcbnew.FromMM(1.0)))
    fp.Reference().SetTextThickness(pcbnew.FromMM(0.15))
    fp.Value().SetLayer(pcbnew.F_Fab)
    if valor == "100nF":
        # La referencia va a la izquierda del capacitor, en el hueco entre módulos
        fp.Reference().SetPosition(mm(x - 2.6, y))

# ---------------- Contorno con esquinas redondeadas ----------------
def linea(capa, a, b, ancho=0.1):
    s = pcbnew.PCB_SHAPE(board, pcbnew.SHAPE_T_SEGMENT)
    s.SetLayer(capa)
    s.SetStart(mm(*a))
    s.SetEnd(mm(*b))
    s.SetWidth(pcbnew.FromMM(ancho))
    board.Add(s)


def arco(capa, centro, inicio, angulo, ancho=0.1):
    s = pcbnew.PCB_SHAPE(board, pcbnew.SHAPE_T_ARC)
    s.SetLayer(capa)
    s.SetCenter(mm(*centro))
    s.SetStart(mm(*inicio))
    s.SetArcAngleAndEnd(pcbnew.EDA_ANGLE(angulo, pcbnew.DEGREES_T), True)
    s.SetWidth(pcbnew.FromMM(ancho))
    board.Add(s)


W, H, R = D.ANCHO, D.ALTO, D.RADIO_ESQUINA
E = pcbnew.Edge_Cuts
linea(E, (R, 0), (W - R, 0))
linea(E, (W, R), (W, H - R))
linea(E, (W - R, H), (R, H))
linea(E, (0, H - R), (0, R))
arco(E, (W - R, R), (W - R, 0), 90)
arco(E, (W - R, H - R), (W, H - R), 90)
arco(E, (R, H - R), (R, H), 90)
arco(E, (R, R), (0, R), 90)


def rect(capa, x0, y0, x1, y1, ancho=0.15):
    linea(capa, (x0, y0), (x1, y0), ancho)
    linea(capa, (x1, y0), (x1, y1), ancho)
    linea(capa, (x1, y1), (x0, y1), ancho)
    linea(capa, (x0, y1), (x0, y0), ancho)


def texto(t, x, y, alto=1.2, capa=pcbnew.F_SilkS, angulo=0, negrita=False, espejo=False):
    tx = pcbnew.PCB_TEXT(board)
    tx.SetMirrored(espejo)
    tx.SetText(t)
    tx.SetLayer(capa)
    tx.SetPosition(mm(x, y))
    tx.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(alto), pcbnew.FromMM(alto)))
    tx.SetTextThickness(pcbnew.FromMM(alto * (0.2 if negrita else 0.15)))
    tx.SetTextAngleDegrees(angulo)
    board.Add(tx)


# ---------------- Serigrafía ----------------
S = pcbnew.F_SilkS
# Silueta del DevKit: antena arriba, USB abajo
rect(S, D.DEVKIT_J1_X - 2.2, 1.5, D.DEVKIT_J3_X + 2.2, D.ALTO - 1.0)
xm = (D.DEVKIT_J1_X + D.DEVKIT_J3_X) / 2
texto("ESP32-S3-DevKitC-1", xm, 34.0, 1.6, angulo=90, negrita=True)
texto("ANTENA", xm, 4.6, 1.0)
texto("USB", xm, D.ALTO - 3.0, 1.0)
texto("J1", D.DEVKIT_J1_X + 2.8, D.DEVKIT_PIN1_Y, 0.9)
texto("J3", D.DEVKIT_J3_X - 2.8, D.DEVKIT_PIN1_Y, 0.9)

for i, cy in enumerate(D.HX_CY, start=1):
    rect(S, D.HX_ANA_X - 2.4, cy - D.HX_MEDIO_ANCHO, D.HX_DIG_X + 2.4, cy + D.HX_MEDIO_ANCHO)
    texto(f"HX711 C{i}", (D.HX_ANA_X + D.HX_DIG_X) / 2, cy, 1.4, negrita=True)
    texto("GND DT SCK VCC", D.HX_DIG_X - 2.6, cy, 0.8, angulo=270)
    texto("E+ E- A- A+ B- B+", D.HX_ANA_X + 2.6, cy, 0.8, angulo=270)
    texto(f"C{i}", D.JST_X - 6.0, cy, 1.5, negrita=True)

texto("JST: 1E+ 2E- 3A+ 4A- 5Malla", 56.5, 1.6, 0.8)
texto("+", 9.6, 11.0, 1.2)
texto("-", 9.6, 16.08, 1.2)
texto("7-24V", 6.0, 21.5, 1.0)
texto("PWR", 19.0, 55.0, 1.0)
texto("EXP", 38.4, 63.5, 1.0, negrita=True)
texto("BANCO DE EMPUJE FAM v2.0", 19.0, 61.8, 1.0, negrita=True)
texto("UNAQ 2026", 19.0, 63.8, 0.9)

# Cara inferior: leyenda del arnés (texto en espejo)
for j, t in enumerate(("BANCO DE EMPUJE FAM v2.0",
                       "Arnes celda -> GX16 5 pines:",
                       "1 E+ rojo   2 E- negro   3 A+ verde",
                       "4 A- blanco   5 malla (solo en este extremo)",
                       "Entrada 7-24 V DC, 0.5 A max.",
                       "EXP: 1 3V3 2 G17 3 G18 4 G8 5 G9 6 GND")):
    texto(t, xm + 6.0 - j * 3.0, 35.0, 1.1, pcbnew.B_SilkS, angulo=90, espejo=True)

# ---------------- Zona sin cobre bajo la antena ----------------
x0, y0, x1, y1 = D.ZONA_ANTENA
keepout = pcbnew.ZONE(board)
keepout.SetIsRuleArea(True)
keepout.SetDoNotAllowTracks(True)
keepout.SetDoNotAllowVias(True)
(getattr(keepout, "SetDoNotAllowZoneFills", None) or keepout.SetDoNotAllowCopperPour)(True)
keepout.SetDoNotAllowPads(False)
keepout.SetDoNotAllowFootprints(False)
ls = pcbnew.LSET()
ls.AddLayer(pcbnew.F_Cu)
ls.AddLayer(pcbnew.B_Cu)
keepout.SetLayerSet(ls)
contorno = keepout.Outline()
contorno.NewOutline()
for px, py in ((x0, y0), (x1, y0), (x1, y1), (x0, y1)):
    contorno.Append(mm(px, py))
keepout.SetZoneName("Antena ESP32-S3")
board.Add(keepout)

pcbnew.SaveBoard(ruta_pcb, board)

# Reglas extra: un solo rayo térmico basta en pads de señal rodeados de pistas
with open(os.path.join(salida, nombre + ".kicad_dru"), "w", encoding="utf-8") as f:
    f.write('(version 1)\n'
            '(rule "Rayos termicos"\n'
            '  (constraint min_resolved_spokes 1))\n')

ok = pcbnew.ExportSpecctraDSN(board, os.path.join(salida, nombre + ".dsn"))
print("Guardado:", ruta_pcb, "DSN:", ok)

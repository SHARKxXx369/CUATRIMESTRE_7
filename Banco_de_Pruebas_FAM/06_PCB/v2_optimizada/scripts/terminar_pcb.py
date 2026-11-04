"""
Importa el ruteo de Freerouting (.ses), agrega los planos de GND en ambas
caras, los rellena y guarda la placa.

Uso (con el Python de KiCad):
    python.exe terminar_pcb.py <carpeta_salida>
"""
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(__file__))
import diseno as D

OX, OY = 100.0, 50.0
salida = sys.argv[1]
ruta_pcb = os.path.join(salida, "BancoFAM_v2.kicad_pcb")
board = pcbnew.LoadBoard(ruta_pcb)

if not pcbnew.ImportSpecctraSES(board, os.path.join(salida, "BancoFAM_v2.ses")):
    raise SystemExit("No se pudo importar el .ses")


def mm(x, y):
    return pcbnew.VECTOR2I(pcbnew.FromMM(OX + x), pcbnew.FromMM(OY + y))


# Quita tramos sueltos que a veces deja el autoruteador (un extremo sin conexión)
def extremos_conectados(pista):
    capa, red = pista.GetLayer(), pista.GetNetCode()
    for punto in (pista.GetStart(), pista.GetEnd()):
        ok = False
        for otra in board.GetTracks():
            if otra is pista or otra.GetNetCode() != red:
                continue
            if otra.GetClass() == "PCB_VIA":
                ok = otra.GetPosition() == punto
            elif otra.GetLayer() == capa:
                ok = punto in (otra.GetStart(), otra.GetEnd())
            if ok:
                break
        if not ok:
            for pad in board.GetPads():
                if pad.GetNetCode() == red and pad.HitTest(punto):
                    ok = True
                    break
        if not ok:
            return False
    return True


vistos = set()
for t in list(board.GetTracks()):
    if t.GetClass() != "PCB_TRACK":
        continue
    a, b = (t.GetStart().x, t.GetStart().y), (t.GetEnd().x, t.GetEnd().y)
    clave = (t.GetNetCode(), t.GetLayer(), min(a, b), max(a, b))
    if clave in vistos:
        board.Remove(t)     # tramo repetido (ida y vuelta sobre sí mismo)
    vistos.add(clave)

while True:
    sueltas = [t for t in board.GetTracks()
               if t.GetClass() == "PCB_TRACK" and not extremos_conectados(t)]
    if not sueltas:
        break
    for t in sueltas:
        board.Remove(t)
    print("Tramos sueltos eliminados:", len(sueltas))

gnd = board.FindNet("GND")
m = 0.3
for capa in (pcbnew.F_Cu, pcbnew.B_Cu):
    z = pcbnew.ZONE(board)
    z.SetLayer(capa)
    z.SetNet(gnd)
    z.SetZoneName(f"GND {board.GetLayerName(capa)}")
    z.SetLocalClearance(pcbnew.FromMM(0.3))
    z.SetMinThickness(pcbnew.FromMM(0.25))
    z.SetThermalReliefGap(pcbnew.FromMM(0.4))
    z.SetThermalReliefSpokeWidth(pcbnew.FromMM(0.5))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    o = z.Outline()
    o.NewOutline()
    for px, py in ((m, m), (D.ANCHO - m, m), (D.ANCHO - m, D.ALTO - m), (m, D.ALTO - m)):
        o.Append(mm(px, py))
    board.Add(z)

# Vías de costura de GND en las esquinas libres y junto a la fuente
via_d, via_h = pcbnew.FromMM(0.8), pcbnew.FromMM(0.4)
for x, y in ((9.0, 60.0), (66.0, 63.5), (40.0, 63.5),
             (2.5, 30.0), (2.5, 40.0), (66.5, 1.8)):
    v = pcbnew.PCB_VIA(board)
    v.SetPosition(mm(x, y))
    v.SetWidth(via_d)
    v.SetDrill(via_h)
    v.SetNet(gnd)
    board.Add(v)

pcbnew.ZONE_FILLER(board).Fill(board.Zones())
pcbnew.SaveBoard(ruta_pcb, board)
print("Ruteo importado y planos rellenos:", ruta_pcb)

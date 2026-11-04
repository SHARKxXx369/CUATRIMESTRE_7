"""
Banco de pruebas para motores brushless · v3 (imprimible)
Coordenadas (mm): X = eje del motor (empuje), Y = vertical (arriba +), Z = lateral.
Origen: cara superior de la base, línea central (Z = 0).
Mismas posiciones principales que el instructivo v2, con las correcciones de ingeniería de la v3.
"""
import cadquery as cq
from cadquery import Vector as V

# ----------------------------------------------------------------- parámetros
P = dict(
    # celda de carga viga paralela de 10 kg (VERIFICAR con calibrador)
    cL=80.0, cA=12.7, cH=12.7, c_fix=22.0, c_free=36.0, c_h1=5.0, c_h2=17.0, c_hole=5.5,
    # ejes
    h_eje=80.0,          # altura del eje del motor sobre la base
    r_torque=35.0,       # distancia del eje a cada celda de torque
    gap_stop=0.5,        # luz de los topes de sobrecarga
    holgura=0.2,         # holgura de impresión en agujeros (ya incluida en los diámetros)
    # tornillería
    d_m5=5.5, d_m5_cb=9.8, cb_m5=5.5,       # M5: paso, rebaje de cabeza
    d_m3=3.4, d_m4=4.4,
    d_ins_m4=5.6,                             # inserto térmico M4 (agujero)
    af_m5=8.5, nut_m5_h=4.6,                  # tuerca M5 (pasos entre caras / alto)
)
HE = P['h_eje']

# ----------------------------------------------------------------- utilidades
def bx(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))

def cyl(axis, c, r, a0, a1):
    """Cilindro a lo largo de un eje. c = coordenadas de los otros dos ejes (en orden alfabético)."""
    if axis == 'x': p, d = V(a0, c[0], c[1]), V(1, 0, 0)
    elif axis == 'y': p, d = V(c[0], a0, c[1]), V(0, 1, 0)
    else: p, d = V(c[0], c[1], a0), V(0, 0, 1)
    return cq.Workplane("XY").add(cq.Solid.makeCylinder(r, a1 - a0, p, d))

def hexpocket(axis, c, af, a0, a1):
    """Prisma hexagonal (para tuercas). a0->a1 a lo largo de 'axis'."""
    R = af / 3 ** 0.5   # radio circunscrito
    pts = [(R * __import__('math').cos(k * 3.14159265 / 3), R * __import__('math').sin(k * 3.14159265 / 3)) for k in range(6)]
    wp = {'x': "YZ", 'y': "XZ", 'z': "XY"}[axis]
    w = cq.Workplane(wp).polyline(pts).close().extrude(a1 - a0)
    # posicionar
    if axis == 'x': w = w.translate((a0, c[0], c[1]))
    elif axis == 'y':
        # el plano XZ extruye hacia -Y: reflejamos
        w = w.mirror("XZ").translate((c[0], a0, c[1]))
    else: w = w.translate((c[0], c[1], a0))
    return w

def cut(base, *tools):
    for t in tools:
        base = base.cut(t)
    return base

def slot_z(axis_c_x, y, z0, z1, d, a0, a1):
    """Ranura alargada en Z (para tornillos del soporte de RPM): eje vertical Y."""
    s = cyl('y', (axis_c_x, z0), d / 2, a0, a1).union(cyl('y', (axis_c_x, z1), d / 2, a0, a1))
    s = s.union(bx(axis_c_x - d / 2, axis_c_x + d / 2, a0, a1, z0, z1))
    return s

def cbore_y_top(x, z, y_top, d=P['d_m5'], dcb=P['d_m5_cb'], cb=P['cb_m5'], y_bot=None, y0=None):
    """Agujero vertical con rebaje de cabeza desde arriba."""
    return cyl('y', (x, z), d / 2, y0, y_top).union(cyl('y', (x, z), dcb / 2, y_top - cb, y_top))

# ----------------------------------------------------------------- celdas (referencia)
def celda(lo, la, ld, lw, nombre):
    """Celda de carga simplificada. lo = esquina mínima (x,y,z). la = eje del largo, ld = eje de carga, lw = ancho."""
    L, A, H = P['cL'], P['cA'], P['cH']
    ext = [0, 0, 0]
    ext[{'x': 0, 'y': 1, 'z': 2}[la]] = L
    ext[{'x': 0, 'y': 1, 'z': 2}[ld]] = H
    ext[{'x': 0, 'y': 1, 'z': 2}[lw]] = A
    lo = list(lo)
    body = bx(lo[0], lo[0] + ext[0], lo[1], lo[1] + ext[1], lo[2], lo[2] + ext[2])
    ax = {'x': 0, 'y': 1, 'z': 2}
    centro_w = lo[ax[lw]] + A / 2
    # agujeros de montaje en ambos extremos
    for p in (P['c_h1'], P['c_h2'], L - P['c_h2'], L - P['c_h1']):
        pos = lo[ax[la]] + p
        c = {}
        c[la] = pos; c[lw] = centro_w
        others = [k for k in 'xyz' if k != ld]
        uv = tuple(c[k] for k in others)
        body = body.cut(cyl(ld, uv, 2.5, lo[ax[ld]] - 1, lo[ax[ld]] + H + 1))
    # ventana central (2 círculos) a lo largo del ancho
    cen = lo[ax[la]] + L / 2
    for off in (-10.0, 10.0):
        c = {}
        c[la] = cen + off; c[ld] = lo[ax[ld]] + H / 2
        others = [k for k in 'xyz' if k != lw]
        uv = tuple(c[k] for k in others)
        body = body.cut(cyl(lw, uv, 4.0, lo[ax[lw]] - 1, lo[ax[lw]] + A + 1))
    # zona libre: volumen que NO debe tocar nada (+4 mm a cada lado en carga, +4 mm en ancho)
    zl_lo = list(lo); zl_ext = list(ext)
    zl_lo[ax[la]] = lo[ax[la]] + P['c_fix']; zl_ext[ax[la]] = P['c_free']
    zl_lo[ax[ld]] = lo[ax[ld]] - 4; zl_ext[ax[ld]] = H + 8
    zl_lo[ax[lw]] = lo[ax[lw]] - 4; zl_ext[ax[lw]] = A + 8
    zona = bx(zl_lo[0], zl_lo[0] + zl_ext[0], zl_lo[1], zl_lo[1] + zl_ext[1], zl_lo[2], zl_lo[2] + zl_ext[2])
    return dict(name=nombre, solid=body, zona=zona)

CELL_E = celda((-55.0, 12.0, -P['cA'] / 2), la='y', ld='x', lw='z', nombre='celda_empuje')       # vertical, mide en X
R = P['r_torque']
CELL_T1 = celda((-27.0, 57.3, R - P['cA'] / 2), la='x', ld='y', lw='z', nombre='celda_torque_A')     # horizontal, mide en Y
CELL_T2 = celda((-27.0, 57.3, -R - P['cA'] / 2), la='x', ld='y', lw='z', nombre='celda_torque_B')

# ----------------------------------------------------------------- piezas impresas
def torre():
    s = bx(-95, -55, 0, 45, -30, 30).edges("|Y").fillet(3)
    s = s.faces(">Y").edges().chamfer(1.0)
    # alivio de 2 mm en la cara de la celda por encima de la zona fija (la celda se flexiona ahí)
    s = s.cut(bx(-60, -54.9, 33, 45.1, -31, 31))
    # agujeros de la celda (a lo largo de X) con rebaje de cabeza en la cara trasera
    for y in (17.0, 29.0):
        s = s.cut(cyl('x', (y, 0), P['d_m5'] / 2, -96, -54))
        s = s.cut(cyl('x', (y, 0), P['d_m5_cb'] / 2, -95.1, -95 + P['cb_m5']))
    # agujeros a la base (rejilla de 20 mm) con rebaje desde arriba
    for x in (-90.0, -70.0):
        for z in (-20.0, 20.0):
            s = s.cut(cbore_y_top(x, z, 45, y0=-1))
    # orejas con inserto M4 para los topes traseros (Z = ±20, fuera de la zona libre de la celda)
    for z in (-20.0, 20.0):
        oreja = bx(-66, -48, 45, 92, z - 6, z + 6)
        oreja = oreja.edges("|Y").fillet(2)
        s = s.union(oreja)
        # inserto M4 desde la cara trasera, tornillo apunta hacia +X, a la altura del bloque
        s = s.cut(cyl('x', (82.5, z), P['d_ins_m4'] / 2, -66.1, -58))
        s = s.cut(cyl('x', (82.5, z), P['d_m4'] / 2, -58, -47.9))
    return s

def bloque():
    s = bx(-42.3, -5.0, 70, 95, -50, 50).edges("|Y").fillet(3)
    s = s.faces(">Y").edges().chamfer(1.0)
    # 2 tornillos largos hacia la celda vertical (desde la cara frontal +X)
    for y in (75.0, 87.0):
        s = s.cut(cyl('x', (y, 0), P['d_m5'] / 2, -43, -4))
        s = s.cut(cyl('x', (y, 0), P['d_m5_cb'] / 2, -5 - P['cb_m5'], -4))
    # 4 tornillos de las celdas de torque (desde arriba), simétricos en Z = ±r_torque
    for z in (-R, R):
        for x in (-22.0, -10.0):
            s = s.cut(cbore_y_top(x, z, 95, y0=69))
    # anclajes de cable (bridas) a los lados
    for z in (-44.0, 44.0):
        for x in (-30.0, -16.0):
            s = s.cut(bx(x - 1.5, x + 1.5, 69, 96, z - 1.1, z + 1.1))
    return s

def placa():
    t = 8.0
    s = bx(59, 59 + t, 45, 115, -45, 45).edges("|X").fillet(5)
    s = s.faces("<X").edges().chamfer(0.6)
    # orificio central para eje y cables
    s = s.cut(cyl('x', (HE, 0), 7.0, 58, 59 + t + 1))
    # patrones de motor: M3 16 y 19 mm, M4 25 y 30 mm (se solapan formando ranuras: sirven para ambos)
    for sz, d in ((16.0, P['d_m3']), (19.0, P['d_m3']), (25.0, 4.4), (30.0, 4.4)):
        for sy in (-1, 1):
            for sw in (-1, 1):
                s = s.cut(cyl('x', (HE + sy * sz / 2, sw * sz / 2), d / 2, 58, 59 + t + 1))
    # brazos que pasan por DEBAJO de las celdas de torque (Y 46 a 57.3), pegados a la cara trasera
    for z in (-R, R):
        brazo = bx(31, 59.5, 46, 57.3, z - 9, z + 9).edges("|Y").fillet(2)
        s = s.union(brazo)
        for x in (36.0, 48.0):
            s = s.cut(cyl('y', (x, z), P['d_m5'] / 2, 45, 58))
            s = s.cut(cyl('y', (x, z), P['d_m5_cb'] / 2, 45.9, 52 - 0.0 + 0))  # rebaje desde abajo (profundidad 5.5 sobre Y 46)
    # refuerzos triangulares entre brazo y placa
    for z in (-R, R):
        for dz in (-8.0, 8.0):
            tri = (cq.Workplane("XY").polyline([(59.5, 57.3), (59.5, 74), (46, 57.3)]).close().extrude(2.4)
                   .translate((0, 0, z + dz - 1.2)))
            s = s.union(tri)
    return s

def tope_frontal():
    """Poste tope frente al bloque (limita el empuje hacia +X). Tornillo M4 con inserto y contratuerca."""
    s = bx(2, 18, 0, 6, -26, 26).edges("|Y").fillet(3)
    col = bx(2, 12, 6, 100, -10, 10).edges("|Y").fillet(2)
    s = s.union(col)
    # refuerzo trasero del poste (nervios)
    for z in (-10, 10):
        pass
    for z in (-20.0, 20.0):
        s = s.cut(cbore_y_top(10, z, 6, y0=-1, cb=3.0))
    s = s.cut(cyl('x', (82.5, 0), P['d_ins_m4'] / 2, 4, 12.1))
    s = s.cut(cyl('x', (82.5, 0), P['d_m4'] / 2, 1.9, 4.1))
    return s

def tope_par(lado):
    """Poste tope bajo cada brazo de la placa (limita el giro por torque). lado = +1 / -1 en Z."""
    zc = lado * 40.0
    s = bx(26, 54, 0, 5, zc - 12, zc + 12).edges("|Y").fillet(3)
    col = bx(34, 46, 5, 45.0 - P['gap_stop'] + 0.0, zc - 11, zc + 1) if False else bx(34, 46, 5, 45.5, zc - 6, zc + 6)
    s = s.union(col)
    for x in (30.0, 50.0):
        s = s.cut(cbore_y_top(x, zc, 5, y0=-1, cb=3.0))
    return s

def soporte_rpm():
    s = bx(62, 100, 0, 5, 28, 52).edges("|Y").fillet(3)
    # ranuras en Z para ajustar la distancia al imán sin tocar el poste
    for x in (70.0, 90.0):
        s = s.cut(slot_z(x, 0, 34.0, 46.0, P['d_m5'], -1, 6))
    pole = bx(82, 90, 5, 84, 36, 44)
    s = s.union(pole)
    brazo = bx(82, 90, 76, 84, 21.5, 36.5)
    s = s.union(brazo)
    # alojamiento del sensor Hall (A3144 / US1881) en la punta, mirando hacia la campana
    s = s.cut(bx(83.2, 88.8, 78.2, 81.8, 20.4, 21.6))
    s = s.cut(bx(83.2, 88.8, 78.2, 81.8, 21.5, 23.5))
    return s

def charola():
    s = bx(-105, 10, 0, 4, 56, 108).edges("|Y").fillet(3)
    for x in (-90.0, -10.0):
        for z in (60.0, 100.0):
            s = s.cut(cbore_y_top(x, z, 4, y0=-1, cb=2.4))
    # huellas rehundidas (1 mm) para ubicar las tarjetas y ranuras para bridas
    placas = {'esp32': (-103, -52, 58, 86), 'xl4015': (-48, -22, 57, 108),
              'hx1': (-103, -79, 90, 106), 'hx2': (-76, -52, 90, 106), 'hx3': (-18, 6, 90, 106),
              'ina1': (-18, 7, 58, 68), 'ina2': (-18, 7, 71, 81)}
    for k, (x0, x1, z0, z1) in placas.items():
        s = s.cut(bx(x0, x1, 3.0, 4.1, z0, z1))
        for xx in (x0 + 4, x1 - 4):
            s = s.cut(bx(xx - 1.6, xx + 1.6, -0.1, 4.1, (z0 + z1) / 2 - 1.0, (z0 + z1) / 2 + 1.0) if False else
                      bx(xx - 1.6, xx + 1.6, -0.1, 4.1, z0 - 3.2 if z0 - 3.2 > 56.5 else z0 + 1.0, z0 - 1.6 if z0 - 1.6 > 56.5 else z0 + 2.6))
    return s

def pie_mampara():
    """Pie con ranura para un panel de policarbonato de 3 mm."""
    s = bx(0, 40, 0, 6, -12, 12).edges("|Y").fillet(3)
    s = s.union(bx(14, 26, 6, 34, -12, 12))
    s = s.cut(bx(17.4, 22.6, 12, 35, -13, 13))      # ranura 5.2 mm: panel de 3 mm + cinta/junta
    for x in (6.0, 34.0):
        s = s.cut(cbore_y_top(x, 0, 6, y0=-1, cb=3.0))
    return s

def polea_cal():
    """Soporte de polea (rodamiento 608) para calibrar el empuje con una masa conocida."""
    s = bx(66, 100, 0, 6, -14, 14).edges("|Y").fillet(3)
    for z in (-1, 1):
        cheek = bx(85, 105, 6, 82, z * 4.9 if z > 0 else -10.4, 10.4 if z > 0 else -4.9)
        if z > 0: cheek = bx(85, 105, 6, 82, 4.9, 10.4)
        else: cheek = bx(85, 105, 6, 82, -10.4, -4.9)
        s = s.union(cheek.edges("|Z").fillet(4))
    s = s.cut(cyl('z', (95, 69), 4.1, -12, 12))                    # eje M8
    for x in (70.0, 90.0):
        s = s.cut(cbore_y_top(x, 0, 6, y0=-1, cb=3.0) if x == 70.0 else cyl('y', (x, 0), P['d_m5'] / 2, -1, 7).union(cyl('y', (x, 0), P['d_m5_cb'] / 2, 3, 6)))
    return s

def barra_cal():
    """Barra de calibración de torque: se atornilla al patrón M3 de 16 mm; el agujero de la cuerda está a 100.00 mm del eje."""
    s = bx(67, 75, HE - 8, HE + 8, -12, 100 + 10).edges("|X").fillet(3)
    for sy in (-1, 1):
        for sw in (-1, 1):
            s = s.cut(cyl('x', (HE + sy * 8, sw * 8), P['d_m3'] / 2, 66, 76))
    s = s.cut(cyl('x', (HE, 100.0), 1.6, 66, 76))
    s = s.cut(cyl('x', (HE, 0), 7.0, 66, 76))
    return s

# ----------------------------------------------------------------- referencias (no se imprimen)
def motor():
    cuerpo = cq.Workplane("XY").add(cq.Solid.makeCylinder(14, 15, V(67, HE, 0), V(1, 0, 0)))
    campana = cq.Workplane("XY").add(cq.Solid.makeCylinder(14.6, 15, V(82, HE, 0), V(1, 0, 0)))
    eje = cq.Workplane("XY").add(cq.Solid.makeCylinder(3, 8, V(97, HE, 0), V(1, 0, 0)))
    return cuerpo.union(campana).union(eje)

def iman():
    return cq.Workplane("XY").add(cq.Solid.makeCylinder(2.0, 2.0, V(86, HE, 14.0), V(0, 0, 1)))

def helice_volumen():
    """Volumen que barren las aspas (hélice de 5 pulgadas) más 3 mm de margen."""
    return cq.Workplane("XY").add(cq.Solid.makeCylinder(66.5, 16, V(98, HE, 0), V(1, 0, 0))).translate((0, 0, 0)) \
        if False else cq.Workplane("XY").add(cq.Solid.makeCylinder(66.5, 16, V(98, HE, 0), V(1, 0, 0)))

def base():
    s = bx(-130, 100, -12, 0, -110, 110)
    for i in range(11):
        for j in range(11):
            x, z = -110 + 20 * i, -100 + 20 * j
            s = s.cut(cyl('y', (x, z), 2.75, -13, 1))
    for sx in (-126.0, 96.0):
        for sz in (-96.0, 96.0):
            pass
    return s

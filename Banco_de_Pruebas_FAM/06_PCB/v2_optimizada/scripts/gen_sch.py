"""
Genera el esquemático (KiCad 10) a partir de diseno.py.

Cada pin se conecta con una etiqueta de red en su extremo, así el esquemático
tiene exactamente las mismas redes que la placa. Los pines sin uso llevan
marca de "no conectado".

Uso (con el Python de KiCad):
    python.exe gen_sch.py <carpeta_salida>
"""
import os
import re
import sys
import uuid

sys.path.insert(0, os.path.dirname(__file__))
import diseno as D

LIB_SYM = os.path.join(os.path.dirname(sys.executable), "..", "share", "kicad", "symbols")
PROYECTO = "BancoFAM_v2"
LIB_PROPIA = "BancoFAM"

salida = sys.argv[1]
RAIZ = D.UUID_HOJA_RAIZ


def uid():
    return str(uuid.uuid4())


# ---------------------------------------------------------------------------
# Mini parser de expresiones S de KiCad
# ---------------------------------------------------------------------------
TOKEN = re.compile(r'\(|\)|"(?:[^"\\]|\\.)*"|[^\s()]+')


def parsear(texto):
    pila = [[]]
    for t in TOKEN.findall(texto):
        if t == "(":
            pila.append([])
        elif t == ")":
            hecho = pila.pop()
            pila[-1].append(hecho)
        else:
            pila[-1].append(t)
    return pila[0][0]


def volcar(e, nivel=0):
    if not isinstance(e, list):
        return e
    sangria = "\t" * nivel
    simples = all(not isinstance(x, list) for x in e)
    if simples:
        return "(" + " ".join(e) + ")"
    partes = []
    for x in e:
        partes.append(volcar(x, nivel + 1) if isinstance(x, list) else x)
    cabeza = []
    resto = []
    for x, p in zip(e, partes):
        (resto if isinstance(x, list) or resto else cabeza).append(p)
    return ("(" + " ".join(cabeza) + "\n" +
            "\n".join(sangria + "\t" + r for r in resto) + "\n" + sangria + ")")


def q(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n') + '"'


def sin_comillas(s):
    return s[1:-1] if s.startswith('"') else s


def hijos(e, nombre):
    return [x for x in e if isinstance(x, list) and x and x[0] == nombre]


_cache_libs = {}


def cargar_lib(lib):
    if lib not in _cache_libs:
        ruta = os.path.join(LIB_SYM, lib + ".kicad_sym")
        with open(ruta, encoding="utf-8") as f:
            _cache_libs[lib] = parsear(f.read())
    return _cache_libs[lib]


def simbolo_de_lib(lib_id):
    """Devuelve la definición del símbolo, aplanando 'extends' si lo hay."""
    lib, nombre = lib_id.split(":")
    raiz = cargar_lib(lib)
    defs = {sin_comillas(s[1]): s for s in hijos(raiz, "symbol")}
    s = defs[nombre]
    ext = hijos(s, "extends")
    if ext:
        padre = sin_comillas(ext[0][1])
        base = simbolo_de_lib(f"{lib}:{padre}")
        nuevo = [x for x in base if not (isinstance(x, list) and x[0] == "property")]
        props = {sin_comillas(p[1]): p for p in hijos(base, "property")}
        props.update({sin_comillas(p[1]): p for p in hijos(s, "property")})
        nuevo = [x for x in nuevo if not (isinstance(x, list) and x[0] == "symbol")]
        nuevo += list(props.values())
        for sub in hijos(base, "symbol"):
            sub = list(sub)
            sub[1] = q(sin_comillas(sub[1]).replace(padre, nombre, 1))
            nuevo.append(sub)
        nuevo[1] = q(nombre)
        s = nuevo
    s = list(s)
    s[1] = q(lib_id)
    return s


def pines(simbolo):
    """[(numero, nombre, x, y, angulo)] del cuerpo 1, en coordenadas del símbolo."""
    res = []
    for sub in hijos(simbolo, "symbol"):
        m = re.search(r"_(\d+)_(\d+)\"$", sub[1])
        if not m or m.group(2) not in ("0", "1"):
            continue
        for p in hijos(sub, "pin"):
            at = hijos(p, "at")[0]
            num = sin_comillas(hijos(p, "number")[0][1])
            nom = sin_comillas(hijos(p, "name")[0][1])
            res.append((num, nom, float(at[1]), float(at[2]), int(float(at[3]))))
    return res


# ---------------------------------------------------------------------------
# Símbolos propios: DevKit y módulos HX711 (conectores con nombre por pin)
# ---------------------------------------------------------------------------
def simbolo_conector(nombre, titulo, nombres_pin, ref="J"):
    n = len(nombres_pin)
    alto = n * 2.54
    y0 = (n - 1) * 2.54 / 2
    ancho = 2.54 + max(len(t) for t in nombres_pin.values()) * 1.27
    cuerpo = f'''(symbol "{nombre}_0_1"
        (rectangle (start -2.54 {y0 + 2.54:.2f}) (end {ancho:.2f} {-y0 - 2.54:.2f})
            (stroke (width 0.254) (type default)) (fill (type background))))'''
    pin_txt = []
    for k in range(1, n + 1):
        y = y0 - (k - 1) * 2.54
        pin_txt.append(f'''(pin passive line (at -5.08 {y:.2f} 0) (length 2.54)
            (name "{nombres_pin[k]}" (effects (font (size 1.27 1.27))))
            (number "{k}" (effects (font (size 1.27 1.27)))))''')
    texto = f'''(symbol "{LIB_PROPIA}:{nombre}"
        (pin_names (offset 0.762)) (exclude_from_sim no) (in_bom yes) (on_board yes)
        (property "Reference" "{ref}" (at 0 {y0 + 3.81:.2f} 0) (effects (font (size 1.27 1.27)) (justify left)))
        (property "Value" "{titulo}" (at 0 {-y0 - 3.81:.2f} 0) (effects (font (size 1.27 1.27)) (justify left)))
        (property "Footprint" "" (at 0 0 0) (hide yes) (effects (font (size 1.27 1.27))))
        (property "Datasheet" "" (at 0 0 0) (hide yes) (effects (font (size 1.27 1.27))))
        (property "Description" "{titulo}" (at 0 0 0) (hide yes) (effects (font (size 1.27 1.27))))
        {cuerpo}
        (symbol "{nombre}_1_1" {" ".join(pin_txt)})
        (embedded_fonts no))'''
    return parsear(texto)


PROPIOS = {
    f"{LIB_PROPIA}:DevKitC1_J1": simbolo_conector("DevKitC1_J1", "ESP32-S3-DevKitC-1 J1", D.DEVKIT_J1_NOMBRES),
    f"{LIB_PROPIA}:DevKitC1_J3": simbolo_conector("DevKitC1_J3", "ESP32-S3-DevKitC-1 J3", D.DEVKIT_J3_NOMBRES),
    f"{LIB_PROPIA}:HX711_Digital": simbolo_conector(
        "HX711_Digital", "Modulo HX711 (lado MCU)", {1: "GND", 2: "DT", 3: "SCK", 4: "VCC"}),
    f"{LIB_PROPIA}:HX711_Celda": simbolo_conector(
        "HX711_Celda", "Modulo HX711 (lado celda)", {1: "E+", 2: "E-", 3: "A-", 4: "A+", 5: "B-", 6: "B+"}),
    f"{LIB_PROPIA}:Celda_JST5": simbolo_conector(
        "Celda_JST5", "Celda de carga (JST-XH 5)", {1: "E+", 2: "E-", 3: "A+", 4: "A-", 5: "MALLA"}),
}
SIMBOLO_POR_REF = {"J2": f"{LIB_PROPIA}:DevKitC1_J1", "J3": f"{LIB_PROPIA}:DevKitC1_J3"}
for i in (1, 2, 3):
    SIMBOLO_POR_REF[f"J{3 + i}"] = f"{LIB_PROPIA}:HX711_Digital"
    SIMBOLO_POR_REF[f"J{6 + i}"] = f"{LIB_PROPIA}:HX711_Celda"
    SIMBOLO_POR_REF[f"J{9 + i}"] = f"{LIB_PROPIA}:Celda_JST5"

# ---------------------------------------------------------------------------
# Posición de cada símbolo en la hoja A3 (mm, múltiplos de 2.54)
# ---------------------------------------------------------------------------
G = 2.54
POS = {
    # Fuente
    "J1": (12, 22), "F1": (24, 22), "D3": (36, 22), "D1": (48, 22), "C1": (60, 22),
    "U1": (16, 36), "C2": (36, 36), "D2": (48, 36), "R1": (60, 36), "D4": (70, 36),
    # DevKit
    "J2": (100, 30), "J3": (140, 30),
    # Expansión
    "J13": (100, 70),
    # Taladros
    "H1": (132, 70), "H2": (138, 70), "H3": (144, 70), "H4": (150, 70),
}
for i in (1, 2, 3):
    x = 12 + (i - 1) * 50
    POS[f"J{3 + i}"] = (x, 56)
    POS[f"C{2 + i}"] = (x + 10, 56)
    POS[f"J{6 + i}"] = (x, 76)
    POS[f"J{9 + i}"] = (x + 22, 76)
# PWR_FLAG para las redes que alimentan pines "power_in"
BANDERAS = {"#FLG01": ("VIN", (76, 22)), "#FLG02": ("GND", (82, 22)),
            "#FLG03": ("+3V3", (88, 22)), "#FLG04": ("+5V", (94, 22))}

items = []
lib_symbols = {}
redes_vistas = set()


def etiqueta(red, x, y, angulo_pin):
    # Etiqueta global: la red se llama igual que en la placa (sin prefijo "/")
    angulo = {0: 180, 180: 0, 90: 270, 270: 90}[angulo_pin]
    just = "right" if angulo in (180, 270) else "left"
    items.append(parsear(
        f'(global_label {q(red)} (shape passive) (at {x:.2f} {y:.2f} {angulo}) (fields_autoplaced yes) '
        f'(effects (font (size 1.27 1.27)) (justify {just})) (uuid {q(uid())}) '
        f'(property "Intersheetrefs" "${{INTERSHEET_REFS}}" (at {x:.2f} {y:.2f} 0) (hide yes) '
        f'(effects (font (size 1.27 1.27)))))'))


def no_conectado(x, y):
    items.append(parsear(f'(no_connect (at {x:.2f} {y:.2f}) (uuid {q(uid())}))'))


def colocar(ref, lib_id, valor, huella, x, y, conexiones):
    sim = PROPIOS.get(lib_id) or simbolo_de_lib(lib_id)
    lib_symbols[lib_id] = sim
    props = {sin_comillas(p[1]): p for p in hijos(sim, "property")}

    def campo(nombre, texto, dy, oculto):
        base = props.get(nombre)
        at = hijos(base, "at")[0] if base else ["at", "0", "0", "0"]
        px, py = float(at[1]), float(at[2])
        hide = " (hide yes)" if oculto else ""
        return (f'(property {q(nombre)} {q(texto)} (at {x + px:.2f} {y - py + dy:.2f} 0){hide} '
                f'(effects (font (size 1.27 1.27))))')

    lista_pines = pines(sim)
    pin_uuid = " ".join(f'(pin {q(n)} (uuid {q(uid())}))' for n, *_ in lista_pines)
    es_flag = ref.startswith("#")
    texto = (
        f'(symbol (lib_id {q(lib_id)}) (at {x:.2f} {y:.2f} 0) (unit 1) '
        f'(exclude_from_sim no) (in_bom {"no" if es_flag or ref.startswith("H") else "yes"}) '
        f'(on_board {"no" if es_flag else "yes"}) (dnp no) (uuid {q(D.uuid_simbolo(ref))}) '
        + campo("Reference", ref, 0, es_flag)
        + campo("Value", valor, 0, False)
        + campo("Footprint", huella, 0, True)
        + campo("Datasheet", "", 0, True)
        + f' {pin_uuid} '
        f'(instances (project {q(PROYECTO)} (path {q("/" + RAIZ)} (reference {q(ref)}) (unit 1)))))'
    )
    items.append(parsear(texto))
    for num, _, px, py, ang in lista_pines:
        ex, ey = x + px, y - py
        red = conexiones.get(int(num)) if num.isdigit() else None
        if red:
            etiqueta(red, ex, ey, ang)
            redes_vistas.add(red)
        elif not ref.startswith("H"):
            no_conectado(ex, ey)


for ref, (simbolo, huella, valor, _, pads) in D.COMPONENTES.items():
    gx, gy = POS[ref]
    colocar(ref, SIMBOLO_POR_REF.get(ref, simbolo), valor, huella, gx * G, gy * G, pads)

for ref, (red, (gx, gy)) in BANDERAS.items():
    colocar(ref, "power:PWR_FLAG", "PWR_FLAG", "", gx * G, gy * G, {1: red})


def nota(texto, gx, gy, tam=1.27):
    items.append(parsear(
        f'(text {q(texto)} (exclude_from_sim no) (at {gx * G:.2f} {gy * G:.2f} 0) '
        f'(effects (font (size {tam} {tam})) (justify left bottom)) (uuid {q(uid())}))'))


nota("ALIMENTACION: 7-24 V -> polyfuse 0.5 A -> TVS 30 V -> Schottky (polaridad inversa)\n"
     "-> TRACO TSR 1-2450 -> Schottky (evita retroalimentar desde el USB) -> 5V del DevKit", 6, 14, 1.5)
nota("ESP32-S3-DevKitC-1 enchufable (J2 = tira J1, J3 = tira J3)\n"
     "Celdas = pines por defecto del firmware ESP-IDF:\n"
     "C1 SCK4/DOUT5, C2 SCK6/DOUT7, C3 SCK15/DOUT16. GPIO19/20 (USB) libres.", 90, 12, 1.5)
nota("CELDAS: cada modulo HX711 se alimenta a 3.3 V del DevKit. La malla del cable va a GND solo en la placa.\n"
     "Arnes JST-XH 5 -> conector de aviacion GX16 5 pines en la caja.", 6, 48, 1.5)
nota("EXP: GPIO17/18 (UART1 o I2C) y GPIO8/9 libres para sensor de RPM o temperatura.", 90, 66, 1.5)

# ---------------------------------------------------------------------------
# Archivo .kicad_sch
# ---------------------------------------------------------------------------
cuerpo = [
    "kicad_sch",
    ["version", "20250610"], ["generator", '"eeschema"'], ["generator_version", '"10.0"'],
    ["uuid", q(RAIZ)], ["paper", '"A3"'],
    parsear('(title_block (title "Banco de Empuje FAM - Placa de adquisicion v2.0") (date "2026-10-11") '
            '(rev "2.0") (company "UNAQ - Fuerza Aerea Mexicana") '
            '(comment 1 "ESP32-S3-DevKitC-1 + 3x HX711 + fuente protegida 7-24 V") '
            '(comment 2 "Generado por scripts/gen_sch.py a partir de scripts/diseno.py"))'),
    ["lib_symbols"] + list(lib_symbols.values()),
] + items + [
    parsear('(sheet_instances (path "/" (page "1")))'),
    ["embedded_fonts", "no"],
]
ruta = os.path.join(salida, PROYECTO + ".kicad_sch")
with open(ruta, "w", encoding="utf-8") as f:
    f.write(volcar(cuerpo) + "\n")

# Biblioteca propia con los símbolos de DevKit y HX711 (para editar en KiCad o Altium)
lib = ["kicad_symbol_lib", ["version", "20251024"], ["generator", '"gen_sch.py"']]
for s in PROPIOS.values():
    s = list(s)
    s[1] = q(sin_comillas(s[1]).split(":")[1])
    lib.append(s)
with open(os.path.join(salida, LIB_PROPIA + ".kicad_sym"), "w", encoding="utf-8") as f:
    f.write(volcar(lib) + "\n")
with open(os.path.join(salida, "sym-lib-table"), "w", encoding="utf-8") as f:
    f.write('(sym_lib_table\n  (version 7)\n'
            f'  (lib (name "{LIB_PROPIA}")(type "KiCad")(uri "${{KIPRJMOD}}/{LIB_PROPIA}.kicad_sym")'
            '(options "")(descr "Simbolos del banco de empuje"))\n)\n')
print("Esquematico:", ruta, "redes:", len(redes_vistas))

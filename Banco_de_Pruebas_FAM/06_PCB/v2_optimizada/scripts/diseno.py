"""
Definición única del diseño de la PCB v2 del banco de empuje.

La usan gen_pcb.py (placa) y gen_sch.py (esquemático), así ambos tienen
exactamente la misma lista de componentes y de conexiones.

Coordenadas en mm, origen en la esquina superior izquierda de la placa
(eje Y hacia abajo, como en KiCad).

Distribución (vista superior):
    - ESP32-S3-DevKitC-1 vertical a la derecha: antena en la orilla de arriba,
      conectores USB en la orilla de abajo.
    - Tres módulos HX711 apilados junto a la fila J1 del DevKit (pistas cortas).
    - Conectores JST de las celdas en una columna a la izquierda de los módulos.
    - Fuente de alimentación protegida en la franja izquierda.

Pines de las celdas = valores por defecto del firmware ESP-IDF
(05_Software/firmware_esp32s3_idf/main/Kconfig.projbuild):
    C1: SCK GPIO4,  DOUT GPIO5
    C2: SCK GPIO6,  DOUT GPIO7
    C3: SCK GPIO15, DOUT GPIO16
"""

import uuid as _uuid

ANCHO, ALTO = 104.0, 66.0
RADIO_ESQUINA = 3.0

FP_SOCKET = "Connector_PinSocket_2.54mm:PinSocket_1x{n:02d}_P2.54mm_Vertical"
FP_HEADER = "Connector_PinHeader_2.54mm:PinHeader_1x{n:02d}_P2.54mm_Vertical"

# ESP32-S3-DevKitC-1: dos tiras de 22 pines separadas 25.4 mm (verificar con
# vernier en la tarjeta real; algunos clones usan otra separación).
DEVKIT_PIN1_Y = 9.0
DEVKIT_J1_X = 69.6           # GPIO4..GPIO18, 3V3 y 5V
DEVKIT_J3_X = DEVKIT_J1_X + 25.4
DEVKIT_PIN22_Y = DEVKIT_PIN1_Y + 21 * 2.54

# Módulos HX711 girados: tira digital (GND DT SCK VCC) hacia el DevKit,
# tira de celda (E+ E- A- A+ B- B+) hacia los conectores JST.
HX_CY = (11.0, 32.0, 53.0)
HX_DIG_X = 64.0
HX_ANA_X = HX_DIG_X - 20.32
HX_MEDIO_ANCHO = 8.0         # el módulo mide ~16 x 25 mm
JST_X = 36.0

DEVKIT_J1 = {
    1: "+3V3", 2: "+3V3", 4: "SCK_C1", 5: "DOUT_C1", 6: "SCK_C2", 7: "DOUT_C2",
    8: "SCK_C3", 9: "DOUT_C3", 10: "GPIO17", 11: "GPIO18", 12: "GPIO8",
    15: "GPIO9", 21: "+5V", 22: "GND",
}
DEVKIT_J1_NOMBRES = {
    1: "3V3", 2: "3V3", 3: "RST", 4: "GPIO4", 5: "GPIO5", 6: "GPIO6", 7: "GPIO7",
    8: "GPIO15", 9: "GPIO16", 10: "GPIO17", 11: "GPIO18", 12: "GPIO8", 13: "GPIO3",
    14: "GPIO46", 15: "GPIO9", 16: "GPIO10", 17: "GPIO11", 18: "GPIO12",
    19: "GPIO13", 20: "GPIO14", 21: "5V", 22: "GND",
}
DEVKIT_J3 = {1: "GND", 21: "GND", 22: "GND"}
DEVKIT_J3_NOMBRES = {
    1: "GND", 2: "TX", 3: "RX", 4: "GPIO1", 5: "GPIO2", 6: "GPIO42", 7: "GPIO41",
    8: "GPIO40", 9: "GPIO39", 10: "GPIO38", 11: "GPIO37", 12: "GPIO36",
    13: "GPIO35", 14: "GPIO0", 15: "GPIO45", 16: "GPIO48", 17: "GPIO47",
    18: "GPIO21", 19: "GPIO20", 20: "GPIO19", 21: "GND", 22: "GND",
}

# ---------------------------------------------------------------------------
# Componentes
#   ref: (símbolo, footprint, valor, colocación, {pad: red})
#   colocación = (x_pad1, y_pad1, dirección del pad 1 al 2: "+x" "-x" "+y" "-y")
# ---------------------------------------------------------------------------
COMPONENTES = {
    # --- Alimentación: 7-24 V -> polyfuse -> TVS -> diodo -> TSR 1-2450 -> 5 V
    "J1": ("Connector_Generic:Conn_01x02",
           "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-2-5.08_1x02_P5.08mm_Horizontal",
           "Entrada 7-24V", (6.0, 11.0, "+y"), {1: "VIN_RAW", 2: "GND"}),
    "F1": ("Device:Polyfuse", "Fuse:Fuse_Bourns_MF-RHT050",
           "MF-RHT050 (0.5A)", (9.5, 5.0, "+x"), {1: "VIN_RAW", 2: "VIN_F"}),
    "D1": ("Device:D_Schottky", "Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal",
           "1N5819", (30.0, 6.0, "-x"), {1: "VIN", 2: "VIN_F"}),
    "D3": ("Device:D_TVS", "Diode_THT:D_DO-15_P12.70mm_Horizontal",
           "P6KE30A", (15.5, 14.0, "+x"), {1: "VIN_F", 2: "GND"}),
    "C1": ("Device:C_Polarized", "Capacitor_THT:CP_Radial_D6.3mm_P2.50mm",
           "47uF 50V", (13.0, 22.0, "+x"), {1: "VIN", 2: "GND"}),
    "U1": ("Converter_DCDC:TSR_1-2450", "Converter_DCDC:Converter_DCDC_TRACO_TSR-1_THT",
           "TSR 1-2450", (22.0, 28.0, "+x"), {1: "VIN", 2: "GND", 3: "+5V_REG"}),
    "C2": ("Device:C_Polarized", "Capacitor_THT:CP_Radial_D6.3mm_P2.50mm",
           "47uF 16V", (13.0, 33.0, "+x"), {1: "+5V_REG", 2: "GND"}),
    "D2": ("Device:D_Schottky", "Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal",
           "1N5819", (28.0, 40.0, "-x"), {1: "+5V", 2: "+5V_REG"}),
    "R1": ("Device:R", "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal",
           "1k", (8.0, 45.0, "+y"), {1: "+5V", 2: "LED_A"}),
    "D4": ("Device:LED", "LED_THT:LED_D3.0mm",
           "Verde", (13.0, 55.0, "+x"), {1: "GND", 2: "LED_A"}),

    # --- ESP32-S3-DevKitC-1 (enchufable en dos tiras hembra 1x22)
    "J2": ("Connector_Generic:Conn_01x22", FP_SOCKET.format(n=22),
           "DevKitC-1 J1", (DEVKIT_J1_X, DEVKIT_PIN1_Y, "+y"), DEVKIT_J1),
    "J3": ("Connector_Generic:Conn_01x22", FP_SOCKET.format(n=22),
           "DevKitC-1 J3", (DEVKIT_J3_X, DEVKIT_PIN1_Y, "+y"), DEVKIT_J3),

    # --- Expansión (sensor de RPM, temperatura, I2C/UART futuros)
    "J13": ("Connector_Generic:Conn_01x06", FP_HEADER.format(n=6),
            "EXP", (44.0, 63.5, "+x"),
            {1: "+3V3", 2: "GPIO17", 3: "GPIO18", 4: "GPIO8", 5: "GPIO9", 6: "GND"}),
}

# Desacoplo 100 nF de cada HX711, en los huecos entre módulos
POS_DESACOPLO = ((HX_DIG_X - 7.0, 21.5), (HX_ANA_X + 2.3, 42.5), (HX_DIG_X - 7.0, 42.5))

for i, cy in enumerate(HX_CY, start=1):
    n = str(i)
    COMPONENTES[f"J{3 + i}"] = (
        "Connector_Generic:Conn_01x04", FP_SOCKET.format(n=4), f"HX711 C{n} dig",
        (HX_DIG_X, cy - 3.81, "+y"),
        {1: "GND", 2: f"DOUT_C{n}", 3: f"SCK_C{n}", 4: "+3V3"})
    COMPONENTES[f"J{6 + i}"] = (
        "Connector_Generic:Conn_01x06", FP_SOCKET.format(n=6), f"HX711 C{n} celda",
        (HX_ANA_X, cy - 6.35, "+y"),
        {1: f"E+_C{n}", 2: f"E-_C{n}", 3: f"A-_C{n}", 4: f"A+_C{n}"})
    # Conector de la celda: arnés hacia el conector de aviación GX16 de 5 pines
    COMPONENTES[f"J{9 + i}"] = (
        "Connector_Generic:Conn_01x05", "Connector_JST:JST_XH_B5B-XH-A_1x05_P2.50mm_Vertical",
        f"Celda C{n}", (JST_X, cy - 5.0, "+y"),
        {1: f"E+_C{n}", 2: f"E-_C{n}", 3: f"A+_C{n}", 4: f"A-_C{n}", 5: "GND"})
    x, y = POS_DESACOPLO[i - 1]
    COMPONENTES[f"C{2 + i}"] = (
        "Device:C", "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm", "100nF",
        (x, y, "+x"), {1: "+3V3", 2: "GND"})

for ref, (x, y) in {"H1": (3.5, 3.5), "H2": (ANCHO - 3.5, 3.5),
                    "H3": (3.5, ALTO - 3.5), "H4": (ANCHO - 3.5, ALTO - 3.5)}.items():
    COMPONENTES[ref] = ("Mechanical:MountingHole", "MountingHole:MountingHole_3.2mm_M3",
                        "M3", (x, y, None), {})

# Redes de potencia: pista ancha
REDES_POTENCIA = ("GND", "VIN_RAW", "VIN_F", "VIN", "+5V_REG", "+5V", "+3V3")

# Zona sin cobre bajo la antena del ESP32-S3 (sobresale ~7 mm del pin 1)
ZONA_ANTENA = (DEVKIT_J1_X - 2.5, 0.0, DEVKIT_J3_X + 2.5, DEVKIT_PIN1_Y - 1.0)


# UUID fijos: el símbolo del esquemático y la huella de la placa quedan
# enlazados por su referencia, igual que al actualizar la PCB desde el esquemático.
_NS = _uuid.UUID("5b1f3c1e-9a52-4f0e-8a77-0b4e2f6d1a10")


def uuid_simbolo(ref):
    return str(_uuid.uuid5(_NS, "simbolo/" + ref))


UUID_HOJA_RAIZ = str(_uuid.uuid5(_NS, "hoja-raiz"))


# Nombre de cada pin en los símbolos propios. Los pines sin uso reciben en la
# placa la misma red "unconnected-(REF-PIN-PadN)" que crea KiCad en el esquemático.
NOMBRES_PIN = {"J2": DEVKIT_J1_NOMBRES, "J3": DEVKIT_J3_NOMBRES}
for _i in (1, 2, 3):
    NOMBRES_PIN[f"J{6 + _i}"] = {1: "E+", 2: "E-", 3: "A-", 4: "A+", 5: "B-", 6: "B+"}

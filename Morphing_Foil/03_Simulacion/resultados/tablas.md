### Sección S3021 con zona morfante desde x/c = 0.60 (alerón), Re = 100 000, Ncrit = 9

| δ equivalente | C_L a α = 2° (morfante / bisagra) | C_L,máx (morfante / bisagra) | C_D a C_L = 0.9 (morfante / bisagra) | C_D a C_L = 1.2 (morfante / bisagra) |
|---|---|---|---|---|
| -10° | -0.105 / -0.111 | 0.917 / 0.877 | 0.0312 / — | — / — |
| -5° | 0.218 / 0.277 | 1.014 / 1.070 | 0.0207 / 0.0202 | — / — |
| +0° | 0.560 / 0.560 | 1.161 / 1.161 | 0.0177 / 0.0177 | — / — |
| +5° | 0.954 / 0.840 | 1.412 / 1.335 | 0.0203 / 0.0239 | 0.0182 / 0.0194 |
| +10° | 1.239 / 0.994 | 1.577 / 1.437 | — / 0.0442 | 0.0317 / 0.0337 |
| +15° | 1.448 / 1.137 | 1.733 / 1.523 | 0.0617 / 0.0653 | 0.0575 / 0.0562 |

### Sección S3021 con zona morfante desde x/c = 0.65 (flap), Re = 100 000, Ncrit = 9

| δ equivalente | C_L a α = 2° (morfante / bisagra) | C_L,máx (morfante / bisagra) | C_D a C_L = 0.9 (morfante / bisagra) | C_D a C_L = 1.2 (morfante / bisagra) |
|---|---|---|---|---|
| -10° | -0.035 / 0.069 | 0.969 / 0.922 | 0.0269 / 0.0233 | — / — |
| -5° | 0.255 / 0.304 | 1.027 / 1.072 | 0.0201 / 0.0199 | — / — |
| +0° | 0.560 / 0.560 | 1.161 / 1.161 | 0.0177 / 0.0177 | — / — |
| +5° | 0.923 / 0.833 | 1.405 / 1.338 | 0.0181 / 0.0213 | 0.0187 / 0.0198 |
| +10° | 1.181 / 0.988 | 1.571 / 1.399 | 0.0335 / 0.0374 | 0.0257 / 0.0265 |
| +15° | 1.409 / 1.095 | 1.708 / 1.526 | 0.0526 / 0.0551 | 0.0473 / 0.0453 |

### Coeficiente de momento de bisagra de la zona morfante, Re = 130 000

Positivo = la presión tiende a subir el borde de fuga. Referido a q·c², respecto al inicio de la zona morfante.

| δ | Alerón (x_s = 0.60), α = 2° / 6° | Flap (x_s = 0.65), α = 2° / 6° |
|---|---|---|
| -10° | -0.0318 / -0.0147 | -0.0142 / -0.0110 |
| -5° | -0.0021 / +0.0006 | -0.0021 / +0.0001 |
| +0° | +0.0141 / +0.0158 | +0.0091 / +0.0106 |
| +5° | +0.0344 / +0.0327 | +0.0237 / +0.0234 |
| +10° | +0.0482 / +0.0445 | +0.0337 / +0.0326 |
| +15° | +0.0615 / +0.0606 | +0.0449 / +0.0446 |

### Dimensionamiento del actuador por segmento

Espina de PETG de 0.6 mm (EI = 0.0378 N·m²/m); q de diseño = 383 Pa (V = 25 m/s, ρ = 1.225; flaps de más de +3° solo hasta 16 m/s); tubo de torsión de carbono de 6 × 4 mm; tendón: Dyneema 0.6 mm presestirado.

| Segmento | Envergadura | Cuerda | x_s | δ máx. | M elástico | M aerodinámico | Par del servo | Margen KST X08 Plus (6 V) | Radios de carretes | Giro del servo | Torsión del tubo | Tensión máx. del tendón | Estiramiento / recorrido |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Flap | 320 mm | 205 → 205 mm | 0.65 | -3° / +15° | 0.087 N·m | 0.095 N·m | 0.120 N·m (1.22 kg·cm) | 3.1× | 3.5, 3.5, 3.5 mm | ±41° | 0.72° | 11 N | 6 % |
| Alerón | 240 mm | 199 → 124 mm | 0.60 | -10° / +10° | 0.050 N·m | 0.117 N·m | 0.147 N·m (1.50 kg·cm) | 2.6× | 4.6, 4.1, 3.5 mm | ±22° | 0.66° | 13 N | 9 % |

### Alabeo con ±10° equivalentes (teoría de franjas, sin pérdidas de punta, V = 13 m/s)

| Superficie | ΔC_l de sección | p·b/2V | Tasa de alabeo |
|---|---|---|---|
| Alerón morfante (y = 380–620 mm, 40 % de cuerda) | 0.672 | 0.086 | 83 °/s |
| Alerón con bisagra del mismo tamaño | 0.552 | 0.071 | 68 °/s |

### Flaps morfantes (versión B): 48 % del área del ala

Masa de 1.2 kg, Querétaro (ρ = 0.99). C_L,máx del ala ≈ 0.9 × C_L,máx de sección (estimación).

| Configuración | C_L,máx del ala | Velocidad de pérdida |
|---|---|---|
| Flaps a 0° | 1.04 | 9.1 m/s |
| Flaps a +10° | 1.22 | 8.4 m/s (7 % menos) |
| Flaps a +15° | 1.28 | 8.2 m/s (10 % menos) |

### Crucero: C_L = 0.51 (13 m/s, Querétaro, 1.2 kg). C_D de sección con borde morfante (x_s = 0.65)

| δ | C_D |
|---|---|
| -5° | 0.0183 |
| +0° | 0.0153 |
| +5° | 0.0222 |

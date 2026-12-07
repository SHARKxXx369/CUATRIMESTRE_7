# 2. Diseño del ala morfante para el Bixler 3 (versiones A y B)

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 28 de noviembre de 2026
<!-- /equipo -->

> **Estado:** diseño preliminar, iteración 2. Todas las cifras salen de scripts reproducibles: [parametros_diseno.py](parametros_diseno.py), [morph_xfoil.py](../03_Simulacion/morph_xfoil.py), [analisis_diseno.py](../03_Simulacion/analisis_diseno.py) y [ala_morfante_cad.py](../04_CAD/ala_morfante_cad.py).
>
> La planta del ala es la **hipótesis** del documento 6, porque las alas de la UNAQ todavía no se miden. Al medirlas se cambian los parámetros y se vuelve a correr todo.

## 2.1 Resumen

| | Versión A | Versión B |
|---|---|---|
| Superficies morfantes por semiala | Alerón (y = 380–620 mm, 40 % de la cuerda) | Alerón igual que en A, más flap (y = 20–340 mm, 35 % de la cuerda) |
| Recorrido | Alerón ±10° equivalentes | Alerón ±10°; flap 0° a +15° |
| Servos | 2 × KST X08 Plus | 4 × KST X08 Plus |
| Salidas PWM nuevas | 1 (MAIN6) | 3 (MAIN5, MAIN6 y MAIN7) |
| Tasa de alabeo estimada a 13 m/s | 83 °/s (p·b/2V = 0.086) | Igual |
| Velocidad de pérdida en Querétaro (1.2 kg) | 9.1 m/s | 8.2 m/s con flaps a +15° (−10 %) |
| Masa estimada del ala (las dos semialas) | 365 g impresa en LW-PLA; 270 g con núcleo de espuma | 465 g en LW-PLA; 380 g con espuma |

![Planta de las dos versiones](img/planta_versiones.png)

## 2.2 Geometría

- **Planta (hipótesis por medir):**
  - semiala de 730 mm, con 1550 mm de envergadura total y fuselaje de 90 mm;
  - cuerda constante de 205 mm hasta y = 360 mm, después trapezoidal hasta 90 mm en la punta;
  - cuarto de cuerda recto (flecha de 0°);
  - área de 0.276 m², contra 0.274 m² del reporte de Stanford.
- **Perfil:** S3021 (9.47 % de espesor, 2.96 % de curvatura), con borde de fuga de 0.4 mm para poder imprimirlo.
- **Larguero:**
  - tubo de carbono de 8 × 6 mm en el cuarto de cuerda, de la raíz a y = 300 mm, compatible con la unión del Bixler (confirmar el diámetro real);
  - varilla de carbono de 4 mm de y = 280 a 700 mm.
- **Zona morfante:**
  - alerón desde el 60 % de la cuerda (80 mm en la raíz del segmento y 50 mm en el extremo);
  - flap desde el 65 % (72 mm).

## 2.3 El módulo morfante (tipo FishBAC)

![Corte del alerón morfante](img/corte_aleron.png)

| Componente | Diseño | Material |
|---|---|---|
| Espina | Lámina de 0.6 mm sobre la línea media, del inicio de la zona morfante al 98.5 % de la cuerda | PETG impreso de pie (envergadura en vertical) |
| Larguerillos | 0.6 mm cada 7 mm (10 en el alerón y 9 en el flap). El primero es una pared de anclaje de 2 mm que se pega al ala rígida. Llevan ventanas de aligeramiento (50 %) | PETG, en la misma pieza que la espina |
| Piel | 0.3 mm, pegada a las puntas de los larguerillos y pretensada en dirección de la cuerda | Látex o silicón laminado (alternativa: TPU 85A) |
| Tendones | Dos por estación (extradós e intradós), de cada carrete al anclaje en x/c = 0.96, por orificios de 1.2 mm en los larguerillos | Trenza de Dyneema de 0.6 mm, presestirada |
| Carretes | 3 por segmento sobre el tubo de torsión. Radios de 4.6, 4.1 y 3.5 mm en el alerón (dan el mismo δ en todo el segmento) y de 3.5 mm en el flap | PETG o nylon, pegados al tubo |
| Tubo de torsión | Carbono enrollado de 6 × 4 mm en x/c = 0.40, a lo largo del segmento, acoplado al eje del servo | Fibra de carbono |
| Servo | KST X08 Plus acostado (8 mm de espesor), con el eje hacia la envergadura, en el extremo interior del segmento | — |

**Funcionamiento.** El servo gira el tubo; cada carrete enrolla un tendón y suelta el otro. El tendón que se tensa dobla la espina con un momento casi constante, así que el borde de fuga toma una curva continua. Los dos tendones van presestirados para que ninguno quede flojo.

**Deformación de la piel.** Es de alrededor de 2 % (brazo × curvatura), muy por debajo del límite del látex y del silicón.

**Masa de cada módulo** (volúmenes del CAD):

| Pieza | Alerón | Flap |
|---|---|---|
| Espina con larguerillos aligerados | 18.8 g | 27.6 g |
| Piel de 0.3 mm | 10.9 g | 16.4 g |
| Carretes | 0.8 g | 0.4 g |
| Tubo de torsión | 5.8 g | 7.8 g |
| Servo | 9.0 g | 9.0 g |

## 2.4 Aerodinámica (XFOIL, Re = 100 000, Ncrit = 9)

Para cada deflexión equivalente δ se comparó el borde morfante con un flap de bisagra del mismo tamaño que desplaza el borde de fuga lo mismo.

![Forma del perfil](img/perfil_morph_vs_flap.png)
![Polares](img/polares_morph_vs_flap.png)

**Alerón** (zona morfante desde x/c = 0.60):

| δ | C_L a α = 2° (morfante / bisagra) | C_L,máx (morfante / bisagra) | C_D a C_L = 1.2 (morfante / bisagra) |
|---|---|---|---|
| −10° | −0.105 / −0.111 | 0.917 / 0.877 | — |
| −5° | 0.218 / 0.277 | 1.014 / 1.070 | — |
| 0° | 0.560 / 0.560 | 1.161 / 1.161 | — |
| +5° | 0.954 / 0.840 | 1.412 / 1.335 | 0.0182 / 0.0194 |
| +10° | 1.239 / 0.994 | 1.577 / 1.437 | 0.0317 / 0.0337 |
| +15° | 1.448 / 1.137 | 1.733 / 1.523 | 0.0575 / 0.0562 |

**Lectura de los resultados:**

1. **Hacia abajo** (δ positivo), el borde morfante produce **entre 14 y 27 % más sustentación** que la bisagra con el mismo desplazamiento del borde de fuga. A igual C_L, su arrastre es igual o menor hasta +10°.
2. **Hacia arriba** (δ negativo), los dos son casi iguales. El alerón morfante es asimétrico: el lado que baja aporta más que el que sube. Esto puede aumentar la guiñada adversa; en PX4 se puede compensar con diferencial de alerones (`CA_SV_CSx_TRQ_R`) si los vuelos lo muestran.
3. **En crucero** (C_L ≈ 0.51 a 13 m/s en Querétaro), la curvatura óptima es la neutra: C_D = 0.0153 a 0°, contra 0.0183 a −5° y 0.0222 a +5°. **El beneficio del morphing está en maniobra y vuelo lento, no en crucero.** Esto deberá decirse así en cualquier reporte o artículo.
4. Estos resultados son **2D y preliminares**. XFOIL a Re = 100 000 es sensible a la transición, y la forma real de la espina se desviará de la forma cuadrática supuesta. Habrá que verificar en túnel o en vuelo.
5. El C_D tiene una incertidumbre sin cuantificar. Dhileep et al. (2022) encuentran que XFOIL da menos arrastre que un CFD turbulento y esperan el valor real entre ambos a C_L medio y alto; su caso es otro perfil a Re = 1×10⁶, así que no da un factor de corrección para el nuestro.

## 2.5 Cargas y actuador

El momento de bisagra se obtuvo integrando las presiones de XFOIL sobre la zona morfante (Re = 130 000, α = 2° y 6°). El par del servo sale de un balance de energía:

τ_servo = (M_elástico + M_aerodinámico) · φ / θ_servo

donde φ es el giro de la tangente en el borde de fuga y θ_servo el giro del servo.

| Segmento | M elástico | M aerodinámico | Par del servo | Margen a 6 V (3.85 kg·cm) | Giro del servo | Torsión del tubo | Tensión máx. del tendón | Estiramiento / recorrido |
|---|---|---|---|---|---|---|---|---|
| Flap | 0.087 N·m | 0.095 N·m (a 16 m/s) | 1.22 kg·cm | **3.1×** | ±41° | 0.72° | 11 N | 6 % |
| Alerón | 0.050 N·m | 0.117 N·m (a 25 m/s) | 1.50 kg·cm | **2.6×** | ±22° | 0.66° | 13 N | 9 % |

Los dos segmentos cumplen R6 (margen ≥ 2×) y R7 (estiramiento ≤ 10 %). La tensión del tendón (≤ 13 N) es menos de 4 % de la resistencia del Dyneema de 0.6 mm.

## 2.6 Actuador elegido: KST X08 Plus

| Candidato | Espesor | Par a 6 V | Masa | Comentario |
|---|---|---|---|---|
| **KST X08 Plus** | **8 mm** | **3.85 kg·cm** | **9 g** | **Elegido.** Servo delgado para ala, caja de aluminio, engranes de acero, motor sin núcleo, resolución ≤ 2 µs, 0.15 s/60° a 6 V, ±60° entre 1000 y 2000 µs, voltaje de 3.8 a 8.4 V |
| Hitec HS-5070MH | 11.4 mm | 3.0 kg·cm | 12.7 g | Más grueso; solo cabría en el flap |
| Emax ES08MA II | 11.5 mm | 2.0 kg·cm | 12 g | Barato, pero el margen en el alerón sería de 1.3× y no cabe en el ala exterior |

Datos del KST X08 Plus tomados de su hoja técnica (KST, 2021). **No publica corrientes:** hay que medir la corriente de bloqueo en el banco antes de cerrar la elección del UBEC.

Con ±22° de giro (alerón), el recorrido son unos ±183 µs de PWM. Con resolución de 2 µs, eso equivale a ~0.1° de deflexión, suficiente para el control de alabeo. El alerón recorre todo su rango en ~0.11 s (R8).

**Sobre el motor de propulsión:** no cambia. El ala nueva no modifica la planta motriz del Bixler de la UNAQ (batería 4S). Se recomienda revisar el empuje si la masa total sube más de 15 %.

## 2.7 Masa y efecto en el vuelo

| Concepto (por semiala) | Versión A | Versión B |
|---|---|---|
| Ala rígida impresa en LW-PLA (cáscara de 0.45 mm + 25 % de costillas) | 111.7 g | 98.9 g |
| Larguero (tubo de 8 mm) y varilla exterior (4 mm) | 18.4 g | 18.4 g |
| Módulos morfantes, servos, tubos y tendones | 46.3 g | 108.5 g |
| Cables (26 AWG), conector, pegamento y tornillería | 6.0 g | 6.5 g |
| **Semiala impresa en LW-PLA** | **~183 g** | **~232 g** |
| **Semiala con núcleo de espuma XPS y película** | **~135 g** | **~190 g** |

**Pendiente:** pesar el ala original del Bixler 3 para tener el aumento real. Por cada 100 g extra, la velocidad de pérdida sube alrededor de 4 % (con 1.2 kg). **Para los primeros vuelos se recomienda el núcleo de espuma.** El modelo del CAD sirve para cortar las plantillas del hilo caliente. La versión impresa conviene cuando se quiera repetir el ala con precisión.

## 2.8 Fabricación

1. **Ala rígida.** Dos opciones:
   - **(a) Espuma:** núcleo de XPS o EPP cortado con hilo caliente, usando plantillas de raíz, quiebre y punta sacadas de `ala_rigida.step`, y laminado con película.
   - **(b) Impresa:** LW-PLA por tramos de unos 180 mm sobre el larguero.
   
   En los dos casos van el bolsillo del servo, el paso del tubo de torsión, el canal de cables de 5 mm y el bolsillo del conector de raíz.
2. **Espina con larguerillos:** PETG impreso de pie, con 0.4 mm de boquilla, 2 perímetros y sin relleno. `espina_aleron.stl` y `espina_flap.stl`.
3. **Piel:** cortar la lámina de látex o silicón con 2 a 3 % de pretensión en dirección de la cuerda y pegarla a los larguerillos con cianoacrilato flexible o adhesivo de silicón.
4. **Tendones:** pasarlos por los orificios, anudarlos o fijarlos con casquillo en el anclaje (x/c = 0.96), enrollar 1.5 vueltas en cada carrete y presestirarlos con unos 5 N antes de fijarlos.
5. **Montaje:** pegar la pared de anclaje del módulo a la cara del ala rígida en x_s, con epóxico y un refuerzo de fibra de vidrio ligera.
6. **Calibración en el banco** (antes de volar): medir el δ real del borde de fuga contra el PWM en 5 puntos, con transportador o con una cámara y WebPlotDigitizer, y ajustar `PWM_MAIN_MINx` y `PWM_MAIN_MAXx` (ver el documento 3).

## 2.9 Riesgos principales

| Riesgo | Efecto | Mitigación |
|---|---|---|
| Aleteo (*flutter*) del borde morfante a alta velocidad | Pérdida del ala | Los tendones antagonistas presestirados mantienen la forma. Probar en tierra con vibración y limitar la primera campaña a 18 m/s |
| Tendón flojo o que se estira con el tiempo | δ menor que el comandado, histéresis | Dyneema presestirado; revisar la tensión antes de cada vuelo; calibrar de nuevo cada 10 vuelos |
| Despegue de la piel | Superficie irregular, arrastre | Prueba de 1000 ciclos en el banco antes de volar |
| Planta real distinta de la supuesta | Geometría equivocada | Medir las alas (procedimiento 9) antes de imprimir |
| Asimetría de sustentación entre alerones | Guiñada adversa | Diferencial de alerones en PX4 |
| Arrugas en el lado de la piel que se comprime | Superficie irregular, arrastre | La pretensión (2 a 3 %) es apenas mayor que la deformación en operación (~2 %): probar un cupón a deflexión máxima |
| Sobrepeso | Pérdida a mayor velocidad | Núcleo de espuma; aligerar larguerillos; pesar cada pieza |

## 2.10 Plan de pruebas

1. **Banco estático:**
   - δ contra PWM en las dos semialas;
   - histéresis (ida y vuelta);
   - par con cargas equivalentes a q = 383 Pa (bolsas de arena repartidas);
   - corriente del servo;
   - 1000 ciclos completos;
   - arrugas de la piel a deflexión máxima;
   - forma real de la espina contra la cuadrática supuesta.
2. **Pruebas en tierra con PX4:** sentido de las superficies en STAB (como en `App_FlightMode/ensayos/hardware_2026-11-13/ANALISIS.md`), flaps por RC y en modo automático, y respuesta a la caída de RC.
3. **Vuelos:**
   - primero con la versión A, en día de poco viento;
   - maniobras de alabeo con escalones para medir p·b/2V con FlightMode Studio;
   - comparación contra el ala original en la misma sesión;
   - después, la versión B con flaps a 0°, +7° y +15°, midiendo la velocidad de pérdida.

## 2.11 Pendientes

- Evaluar los cambios que sugieren los artículos del grupo (tensor de tendones, pretensión y material de la piel, material de la espina): tabla en el [documento 10](../01_Antecedentes/10_revision_papers_grupo.md). No se han aplicado a `parametros_diseno.py`.
- Acordar con Giovanni cómo alimenta este diseño al [metamodelo](04_metamodelo.md).
- Medir y pesar las alas del Bixler 3 de la UNAQ y actualizar `parametros_diseno.py`.
- Confirmar el diámetro y la longitud del tubo de unión del ala.
- Medir la corriente de bloqueo del KST X08 Plus.
- Validar la deformación real de la espina en el banco y ajustar el modelo (la forma cuadrática es una suposición).
- Hacer el análisis 3D del ala (XFLR5 o VLM) con la planta medida.

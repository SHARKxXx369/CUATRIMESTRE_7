# 6. Bixler 3: ala, perfil y dimensiones

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 28 de noviembre de 2026
<!-- /equipo -->

El **H-King Bixler 3** (también vendido como *Bix3*) es un planeador motorizado de espuma EPO, con motor propulsor (*pusher*) detrás del ala y cola convencional (estabilizador horizontal y deriva separados). La UNAQ ya lo vuela con Pixhawk 6X, PX4 y una Raspberry Pi 5 (desde el 12 de noviembre de 2026; antes Pi 4) en el proyecto StepTest, así que es la plataforma natural para el primer prototipo.

> **Advertencia sobre las fuentes.** El fabricante no publica cuerdas, área ni perfil del ala. Los datos geométricos de este documento provienen de un reporte estudiantil de Stanford que **midió** el avión (AA241X, 2017). Las alas de la UNAQ deben medirse con el [procedimiento de medición](09_procedimiento_medicion_ala.md) antes de diseñar el módulo morfante. No hay que confundir el Bixler 3 con el Bixler 1 o 2: la wiki de Paparazzi, por ejemplo, da 1400 mm y 26 dm² para un modelo anterior.

## 6.1 Datos del fabricante (HobbyKing)

| Dato | Valor |
|---|---|
| Envergadura | 1550 mm |
| Longitud | 948 mm |
| Peso en vuelo (versión PNF) | 890 g |
| Planta motriz de fábrica | Motor 2620 de 1400 kV, ESC de 20 A, hélice 8x4, batería 3S de 2200 mAh y 20C, cuatro servos de 9 g (la configuración del avión de la UNAQ es distinta: vuela con 4S) |
| Material | EPO |
| Ala | Dos piezas que se insertan en el fuselaje, unidas con un tubo de aluminio que sirve de larguero. HobbyKing la describe como de conicidad "angular" (*angular tapered*) |
| Superficies de control | Alerones, elevador y timón. **Flaps opcionales** ya cortados y con bisagra en el ala; sus servos no vienen incluidos |

## 6.2 Geometría medida del ala (reporte AA241X, Stanford, 2017)

| Símbolo | Parámetro | Valor | Origen |
|---|---|---|---|
| *b* | Envergadura | 1.55 m | Medido |
| *c*ᵣ | Cuerda en la raíz | 0.205 m | Medido |
| *c*ₜ | Cuerda en la punta | 0.09 m | Medido |
| *S*_w | Área del ala | 0.2738 m² | Medido |
| *A*_w | Alargamiento | 8.77 | Calculado (*b²/S*) |
| — | Torsión del ala | 0° | Medido o supuesto |
| Λ_c/4 | Flecha en el cuarto de cuerda | 0° | Medido o supuesto |
| *S*_h | Área de la cola horizontal | 0.045 m² | Medido |
| *l*_h | Distancia horizontal entre los centros aerodinámicos del ala y de la cola | 0.54 m | Medido |
| *h*_h | Distancia vertical entre los centros aerodinámicos del ala y de la cola | 0.07 m | Medido |
| *x*_ac,w | Distancia de la nariz al centro aerodinámico del ala | 0.32 m | Medido |
| *w*_f | Ancho máximo del fuselaje | 0.09 m | Medido |
| *Z*_t | Distancia vertical entre la línea de empuje y el CG | 0.12 m | Medido |
| *m* | Masa cargada (con Pixhawk mini y sensores) | 1.048 kg | Medido |

### Valores derivados (calculados con `datos/geometria_ala.py`)

| Parámetro | Valor | Nota |
|---|---|---|
| Conicidad *c*ₜ/*c*ᵣ | 0.44 | — |
| Cuerda media *S/b* | 0.177 m | — |
| Área de un trapecio simple con esas cuerdas | 0.229 m² | **No coincide** con los 0.274 m² medidos |
| Forma probable de la planta | Tramo interior de cuerda constante (~51 % de la envergadura) y tramo exterior trapezoidal | Explicaría la diferencia de área y la descripción "angular" del fabricante. **Hay que confirmarlo midiendo** |
| Carga alar *W/S* | 37.5 N/m² (38 g/dm²) | Con 1.048 kg |
| Volumen de cola horizontal *S*_h·*l*_h / (*S*·*c̄*) | ≈ 0.50 | Usando *c̄* ≈ *S/b* |

```
Planta probable de una semiala (por confirmar):

 raíz                    quiebre                punta
  |<----- ~0.39 m ------>|<------ ~0.39 m ------>|
  +----------------------+
  |                      |`-.__
  |  c = 0.205 m         |      `-.__             c = 0.09 m
  |  (cuerda constante)  |  tramo trapezoidal `-.+
  +----------------------+--------[ alerón ]-----+
```

## 6.3 Perfil del ala

El reporte AA241X indica que el perfil del ala principal **es muy parecido al Selig S3021** y que la cola horizontal usa un **NACA 0012**. El fabricante no publica el perfil, así que se trata de una aproximación por comparación de forma.

**El S3021** (Michael Selig, Universidad de Illinois) es un perfil para planeadores a bajo número de Reynolds. Sus propiedades, calculadas con las coordenadas de la base de datos UIUC (`datos/s3021.dat`, 61 puntos, encabezado `S3021-095-84`):

| Propiedad | Valor |
|---|---|
| Espesor máximo | **9.47 %** de la cuerda, en x/c = 30.0 % |
| Curvatura máxima | **2.96 %** de la cuerda, en x/c = 39.2 % |
| Espesor real en la raíz (c = 0.205 m) | ≈ 19 mm |
| Espesor real en la punta (c = 0.09 m) | ≈ 8.5 mm |

El espesor de la punta (unos 8.5 mm) es una restricción importante: **el mecanismo morfante debe caber en el borde de fuga de un perfil de menos de 1 cm de espesor**. Conviene ubicar el módulo en el tramo exterior pero no en la punta, o usar actuadores fuera del perfil con varilla o tendón.

### Coeficientes reportados

| Coeficiente | Valor | Origen |
|---|---|---|
| Pendiente de sustentación del ala, *C*_Lα,w | 5.16 rad⁻¹ | XFOIL (Re = 120 000, M = 0.03) |
| Pendiente de sustentación de la cola, *C*_Lα,h | 4.14 rad⁻¹ | XFOIL |
| *C*_L a α = 0 | ≈ 0.4 | Vuelo; coincide con XFOIL |
| Pendiente de *C*_L contra α en vuelo | ≈ 4.8 rad⁻¹ | Vuelo |
| *C*_L,máx | Al menos 0.8, posiblemente hasta 1.3 | Vuelo; pocos datos |
| *C*_D0 | 0.0913 | Vuelo, planeo sin motor; **sospechosamente alto** (ver la revisión abajo) |
| (L/D)máx | El reporte da 16.4 calculado y de 12 a 18 en la gráfica; **corregido: ≈ 8** con su propio *C*_D0 | Vuelo, con viento de 10 a 15 mph |
| Ángulo de planeo observado | ≈ 15°, equivalente a L/D ≈ 3.7 | Un solo planeo de 8 s, con viento y trayectoria curva |
| Velocidad de pérdida | 7.2 m/s en el reporte; **7.8 m/s** con la masa medida | Con *C*_L,máx = 1.0, ρ = 1.225 kg/m³ |
| Punto neutro | 0.3545 m desde la nariz (CG en 0.32 m) | Calculado |

### Revisión de los cálculos del reporte

Al recalcular con los datos del propio reporte (script en `datos/geometria_ala.py` y cálculo a mano) aparecen dos errores y una contradicción:

1. **Velocidad de pérdida.** Los 7.2 m/s salen con **0.89 kg**, el peso del fabricante, y no con los 1.048 kg medidos. Con la masa medida y a nivel del mar sale 7.8 m/s; en Querétaro, entre 8.7 y 8.9 m/s.
2. **(L/D)máx.** El reporte usa `(L/D)máx = 0.5·√(π·e·A/C_D0)`, pero el 16.4 publicado corresponde a la misma fórmula **sin el factor 0.5** (con e = 0.9 sale 16.5). Con el factor correcto y C_D0 = 0.0913, (L/D)máx ≈ 7.8 a 8.2 para e entre 0.8 y 0.9.
3. **Contradicción.** Un C_D0 de 0.09 es de dos a tres veces lo esperado para un planeador de espuma limpio (típicamente entre 0.03 y 0.05) y no concuerda con la L/D de 12 a 18 de su gráfica. La causa probable es que calcularon la sustentación y el arrastre con la velocidad respecto al suelo y un viento constante estimado de reportes meteorológicos, como el mismo reporte admite.

**Conclusión:** la geometría medida (cuerdas, área, envergadura) es útil como punto de partida. Los coeficientes de vuelo no son confiables y no deben usarse como línea base del morphing. La línea base debe salir de nuestros propios vuelos con FlightMode Studio, en días de poco viento y con el Pitot ya corregido.

## 6.4 Número de Reynolds en la UNAQ

El aeropuerto de Querétaro, junto a la UNAQ, está a 1,919 m (6,296 ft), y Colón a 1,904 m. A esa altitud, la densidad baja entre 19 y 23 % respecto al nivel del mar, según la temperatura. Esto reduce el número de Reynolds y sube la velocidad de pérdida:

| Condición | ρ (kg/m³) | Vₛ (*C*_L,máx = 1.0) | Re de la cuerda media a 13 m/s | Re de la punta a 13 m/s |
|---|---|---|---|---|
| Nivel del mar, ISA 15 °C | 1.225 | 7.8 m/s | 157 000 | 80 000 |
| Querétaro, 1,900 m, 10 °C | 0.990 | 8.7 m/s | 129 000 | 66 000 |
| Querétaro, 1,900 m, 25 °C | 0.940 | 8.9 m/s | 118 000 | 60 000 |

**Para las simulaciones:** XFOIL/XFLR5 entre **Re = 50 000 y 200 000**, con Ncrit entre 7 y 9. Los vuelos de StepTest registraron un crucero de 12 a 13 m/s de velocidad indicada. En este régimen la burbuja de separación laminar es determinante, y un cambio de curvatura puede mejorar o empeorar la L/D más que a un Reynolds alto. Por eso el beneficio del morphing debe verificarse a estas condiciones, no a nivel del mar.

Los [artículos del grupo](10_revision_papers_grupo.md) con cifras aerodinámicas citadas aquí trabajan a Reynolds mayores (Rivero, ≈ 540 000; Dhileep, 1×10⁶), así que sus valores no se pueden trasladar directamente al Bixler 3.

## 6.5 Lo que esto implica para el diseño

- **Dónde va el módulo:** el alerón está en el tramo exterior, con cuerdas de 9 a 20 cm y espesores de 8.5 a 19 mm. Un módulo morfante que reemplace el alerón tiene muy poco espacio interno.
- **Cuerda morfante:** típicamente entre 25 y 30 % de la cuerda local, es decir, de 2.5 a 6 cm en el tramo exterior.
- **Material del ala:** la espuma EPO admite cortar el alerón original y pegar o atornillar un módulo impreso con una costilla de anclaje en cada extremo.
- **Comparación:** se puede volar un ala morfante contra un ala original en el mismo avión, cambiando solo una semiala o el par completo. El ala es de dos piezas, así que esto es fácil.

## 6.6 Pendiente: medir las alas de la UNAQ

El procedimiento completo está en [09_procedimiento_medicion_ala.md](09_procedimiento_medicion_ala.md). Lo que hay que resolver para el Bixler 3:

1. **La forma de la planta:** confirmar si el tramo interior es de cuerda constante, para explicar el área de 0.274 m².
2. **El perfil real** en la raíz, el quiebre y la punta, comparado contra el S3021.
3. **Las dimensiones del alerón y del flap:** envergadura, cuerda y línea de bisagra.
4. **El peso de cada semiala**, que es la base del límite de aumento de peso del módulo morfante.
5. **La configuración del avión de la UNAQ:** motor, hélice, batería 4S, masa total y CG.

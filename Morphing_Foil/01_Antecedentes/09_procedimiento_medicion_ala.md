# 9. Procedimiento para medir un ala: dimensiones y perfil alar

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

**Objetivo:** obtener la planta del ala (envergadura, cuerdas, área, conicidad, flecha), su perfil en varias estaciones, las superficies de control, el diedro, la incidencia y la masa. Con esos datos se alimentan XFOIL/XFLR5, el CAD y el diseño del módulo morfante.

**Alcance:** alas desmontables de espuma EPO de entre 1 y 3 m de envergadura (Bixler 3, Volantex Ranger 2400). Es un procedimiento **no destructivo**: no se corta el ala.

**Tiempo estimado:** de 2 a 3 horas por ala con dos personas, más 1 hora de procesamiento.

---

## 1. Material

| Material | Uso | Indispensable |
|---|---|---|
| Superficie plana y rígida (mesa de granito, vidrio o MDF grueso), de al menos la longitud de una semiala | Referencia plana | Sí |
| Cinta métrica de 3 m y regla metálica de 1 m | Envergadura y cuerdas | Sí |
| Vernier digital de 150 mm o más (resolución de 0.01 mm) | Espesores y cuerdas cortas | Sí |
| Escuadras de 90°, dos bloques rectangulares o escuadras de tope | Proyectar el borde de ataque y el de fuga sobre la mesa | Sí |
| Báscula de 0.1 g (o de 1 g para el avión completo) | Masas | Sí |
| Cámara o celular con cámara trasera y trípode | Fotografía del perfil | Sí |
| Hoja con retícula de 5 o 10 mm impresa a escala 1:1 (verificar con regla) o papel milimétrico | Escala en la foto | Sí |
| Medidor de perfiles (*contour gauge*) de 25 cm | Método alterno de perfil | Recomendado |
| Inclinómetro digital (resolución de 0.1°) o la app del celular calibrada | Diedro e incidencia | Recomendado |
| Cinta de pintor y marcador de punta fina | Marcar estaciones | Sí |
| Escáner 3D o fotogrametría | Método avanzado | Opcional |

**Software:** [WebPlotDigitizer](https://automeris.io/WebPlotDigitizer/) (gratuito, en el navegador), Python con NumPy y los scripts de `datos/`:
- `perfil_desde_puntos.py`: convierte los puntos digitalizados en un perfil normalizado y lo compara con uno de referencia.
- `geometria_ala.py`: calcula la planta, el número de Reynolds y la velocidad de pérdida.

---

## 2. Preparación

1. Desmontar las dos semialas. Retirar cinta, calcomanías o reparaciones que alteren la superficie en las estaciones que se van a medir, o anotar dónde están.
2. Revisar que el ala no esté torcida ni golpeada, sobre todo después de un accidente (el Bixler de la UNAQ tuvo impactos el 23 de octubre y el 13 de noviembre). Anotar abolladuras y deformaciones, porque alteran el perfil.
3. Definir el **sistema de coordenadas** de cada semiala:
   - **y:** a lo largo de la envergadura, con y = 0 en la raíz (la cara que toca el fuselaje), positiva hacia la punta.
   - **x:** a lo largo de la cuerda, con x = 0 en el borde de ataque de la raíz, positiva hacia el borde de fuga.
   - **z:** vertical, positiva hacia arriba (extradós).
4. Con cinta de pintor sobre el intradós, marcar las **estaciones** cada 50 mm desde la raíz hasta la punta. Agregar estaciones en cada cambio visible de forma: quiebre de conicidad, inicio y fin del alerón y del flap, y la punta.
5. Copiar `datos/medicion_ala_plantilla.csv` como `datos/medicion_<aeronave>_<semiala>.csv` y anotar ahí cada medida.

---

## 3. Planta del ala

### 3.1 Envergadura

1. Con el avión armado y nivelado, medir **de punta a punta** con la cinta tensa y horizontal: es la envergadura *b*.
2. Medir cada semiala desde la raíz hasta la punta, y el ancho del fuselaje en la unión del ala.
3. Comprobar que *b* ≈ (semiala izquierda) + (semiala derecha) + (ancho del fuselaje). Una diferencia mayor de 5 mm indica un error de medición o un ala mal insertada.

### 3.2 Cuerdas: método de proyección sobre la mesa

Este es el método más confiable para un ala con diedro o con borde de ataque curvo.

1. Apoyar la semiala sobre la mesa con el **intradós hacia abajo** y calzarla para que la cuerda quede horizontal (en un perfil de intradós casi plano basta con apoyarla).
2. Fijar con cinta, sobre la mesa y bajo el ala, una tira de papel milimétrico o una regla paralela a la envergadura.
3. En cada estación, apoyar una escuadra contra el **borde de ataque** y marcar sobre la mesa su proyección vertical. Repetir con el **borde de fuga**.
4. Medir en la mesa la distancia de cada marca a una línea de referencia común (por ejemplo, la recta que pasa por el borde de ataque de la raíz). Anotar `x_ba_mm` y `x_bf_mm`.
5. La cuerda es `cuerda_mm = x_bf_mm − x_ba_mm`. Comprobar con el vernier en tres estaciones.

**Con estos datos se obtiene también:**
- la **flecha** del borde de ataque y la del cuarto de cuerda (pendiente de `x_ba` y de `x_ba + 0.25·c` contra *y*);
- la **forma de la planta**: si la cuerda es constante en un tramo y después disminuye, hay un quiebre. Este es justamente el dato que falta en el Bixler 3 (ver el [documento 6](06_bixler3_ala_y_perfil.md)).

### 3.3 Método alterno: fotografía de la planta

1. Colocar la semiala sobre una superficie de color contrastante, con dos reglas a lo largo de los bordes, una en la raíz y otra en la punta.
2. Fotografiar desde arriba, a 2 m o más de altura, con la cámara **perpendicular** a la mesa (usar un nivel en el celular), centrada sobre el ala y sin zoom digital.
3. Digitalizar el contorno en WebPlotDigitizer, calibrando con las reglas.
4. Por la distorsión de la lente, este método tiene un error de 1 a 2 %. Hay que validar dos o tres cuerdas contra la medida directa.

### 3.4 Cálculos de la planta

Con las cuerdas *c(y)* de las estaciones (integración trapezoidal):

| Magnitud | Fórmula |
|---|---|
| Área de una semiala | `S/2 = ∫ c(y) dy` desde la raíz hasta la punta |
| Área total | `S = 2 · (S/2)`. Indicar si incluye la parte cubierta por el fuselaje (convención usual: se extiende el ala hasta el eje del avión) |
| Alargamiento | `A = b² / S` |
| Conicidad | `λ = c_punta / c_raíz` (por tramo si hay quiebre) |
| Cuerda media aerodinámica | `c̄ = (2/S) · ∫ c(y)² dy` |
| Posición de la CMA | `ȳ = (2/S) · ∫ c(y) · y dy` |
| Centro aerodinámico (aprox.) | En `x_ba(ȳ) + 0.25·c̄` |

---

## 4. Perfil alar

Se mide en al menos tres estaciones: **raíz**, **quiebre o mitad de la semiala** y **cerca de la punta** (antes del redondeo). Si el ala tiene alerón, conviene una estación más en medio del alerón.

### 4.1 Método A: fotografía del canto (para la raíz)

La cara de la raíz de un ala desmontable muestra el perfil completo.

1. Pegar la hoja de retícula sobre una superficie vertical. Apoyar el canto de la raíz **en contacto** con la hoja, o a menos de 2 mm.
2. Colocar la cámara en un trípode, **perpendicular** al canto, a 50 cm o más de distancia, con el perfil centrado y ocupando de 60 a 80 % del ancho de la imagen. Usar el zoom óptico del celular (2x o 3x) si lo tiene, para reducir la distorsión.
3. Iluminar de lado para que el contorno se vea con contraste. Tomar tres fotos.
4. En WebPlotDigitizer:
   1. cargar la foto y elegir *2D (X-Y) Plot*;
   2. calibrar con dos puntos de la retícula en *x* y dos en *y*, separados al menos 100 mm, en milímetros;
   3. marcar de **40 a 80 puntos** en el contorno, **más densos en el borde de ataque** (uno cada 1 o 2 mm en el primer 10 % de la cuerda) y uno en la punta del borde de fuga;
   4. exportar como CSV (`x_mm,y_mm`) a `datos/perfil_<aeronave>_raiz.csv`.

### 4.2 Método B: medidor de perfiles (para estaciones intermedias)

En las estaciones intermedias no hay canto expuesto.

1. Presionar el medidor **perpendicular al borde de ataque** sobre el extradós, en la línea de la estación, cubriendo del borde de ataque al de fuga (si la cuerda es mayor que el medidor, hacerlo en dos tramos con traslape y una marca común).
2. Sin mover las agujas, apoyar el medidor sobre la hoja de retícula y fotografiarlo, o calcar el contorno con lápiz fino.
3. Repetir sobre el intradós, con la misma referencia de borde de ataque y de fuga.
4. Para ubicar en altura un contorno respecto al otro, medir con el vernier el **espesor máximo** y el espesor en el 10, 50 y 80 % de la cuerda. Al digitalizar, alinear ambos contornos con esos espesores.
5. Digitalizar los dos contornos en un solo CSV.

> Este método tiene un error típico de ±0.3 a 0.5 mm por el ancho de las agujas, que en una cuerda de 9 cm es de 0.3 a 0.6 % de la cuerda: suficiente para identificar el perfil, pero no para un análisis fino del borde de ataque.

### 4.3 Método C: escaneo 3D o fotogrametría (opcional)

Si hay escáner 3D o se puede hacer fotogrametría (Meshroom o RealityScan, con más de 60 fotos y marcas de referencia), se obtiene la superficie completa. Después, en CAD o con un script, se corta la malla en cada estación. Es el método más completo, pero el que más se tarda.

### 4.4 Procesamiento del perfil

```bash
cd Morphing_Foil/01_Antecedentes/datos
python perfil_desde_puntos.py perfil_bixler3_raiz.csv --nombre BIX3_RAIZ --ref s3021.dat
```

El script:
1. encuentra la cuerda (los dos puntos más alejados) y distingue el borde de ataque, que es el extremo grueso;
2. gira y escala el perfil a cuerda unitaria, aunque la foto esté inclinada o invertida;
3. separa extradós e intradós y los interpola en 81 puntos con distribución coseno;
4. guarda `BIX3_RAIZ.dat` en formato Selig, listo para XFOIL/XFLR5;
5. reporta la cuerda, el espesor máximo y la curvatura máxima con su posición, y la diferencia RMS contra el perfil de referencia.

**Criterio de identificación** (diferencia RMS entre el perfil medido y el de referencia):

| Diferencia RMS | Interpretación |
|---|---|
| < 0.4 % de la cuerda | Muy parecido: se puede usar el perfil de referencia en las simulaciones |
| 0.4 a 0.8 % | Parecido: usar el perfil medido y comparar las polares de ambos |
| > 0.8 % | Distinto: usar el perfil medido |

Validación del script (15 de noviembre de 2026):
- **S3021 sintético** (cuerda de 205 mm, girado 7°, con ruido de 0.15 mm, puntos desordenados, normal e invertido): el script lo identificó como "muy parecido", con 0.1 % de diferencia RMS.
- **NACA 4412**: lo identificó como "distinto" (1.1 % RMS) y recuperó exactamente 12 % de espesor y 4 % de curvatura a 40 %.

### 4.5 Si el perfil no coincide con ninguno conocido

1. Compararlo con perfiles de baja velocidad comunes en modelos de espuma: Clark Y, S3021, SD7037, E205, NACA 2412, NACA 4412 y MH 32. Se descargan de la base de datos UIUC (`m-selig.ae.illinois.edu/ads/coord/<nombre>.dat`) y se pasan como `--ref`.
2. Si ninguno se parece, **usar directamente el perfil medido**. Es la opción más fiel, porque los perfiles de las alas de espuma inyectada suelen ser propios del fabricante.
3. En XFOIL, repanelizar el perfil medido antes de analizarlo (`PANE` en el menú principal). Si el contorno conserva ondulaciones, filtrarlo en `MDES` → `FILT`. El ruido de digitalización en el borde de ataque altera mucho los resultados a bajo número de Reynolds.

---

## 5. Superficies de control

Para cada alerón y flap, anotar:

1. La estación de inicio y de fin (`y` en mm) y la envergadura de la superficie.
2. La cuerda de la superficie en cada extremo, del borde de fuga a la línea de bisagra, y su porcentaje de la cuerda local.
3. El tipo de bisagra: la espuma misma, cinta o bisagras.
4. La deflexión máxima hacia arriba y hacia abajo. Medir con el inclinómetro sobre la superficie, con el servo en sus extremos, o calcularla con la regla: `δ = asin(desplazamiento del borde de fuga / cuerda de la superficie)`.
5. La posición del servo y del horn (la palanca del servo), porque condicionan dónde puede ir el actuador del módulo morfante.

---

## 6. Diedro, incidencia y torsión

**Diedro**
1. Con el avión armado, colocar el fuselaje nivelado sobre la mesa, con el eje longitudinal horizontal; tomar como referencia el estabilizador horizontal o una línea de fábrica.
2. Medir la altura del borde de ataque sobre la mesa en la raíz y en la punta de cada semiala.
3. Calcular `Γ = atan((h_punta − h_raíz) / longitud_de_la_semiala)`. Comprobar con el inclinómetro sobre el intradós.

**Incidencia y torsión**
1. En cada estación de perfil, apoyar el inclinómetro sobre la **cuerda**: una regla que toque el borde de ataque y el de fuga.
2. Con el fuselaje nivelado, la lectura en la raíz es la **incidencia** del ala.
3. La diferencia entre la lectura en la punta y la de la raíz es la **torsión geométrica** (negativa si la punta tiene menos ángulo, *washout*).

---

## 7. Masas y centro de gravedad

1. Pesar cada semiala sin servos, con servos y con cables.
2. Pesar el avión completo listo para volar, con la Pixhawk, la Pi, el Pitot, la batería y la hélice.
3. Medir el CG desde el borde de ataque de la raíz, con la batería en su posición de vuelo: apoyar el avión en dos dedos o en un balanceador bajo el ala.
4. Estos datos fijan el **presupuesto de peso** del módulo morfante (objetivo: menos de 10 % de la masa de la semiala).

---

## 8. Incertidumbre y control de calidad

| Medida | Instrumento | Incertidumbre esperada |
|---|---|---|
| Envergadura | Cinta métrica | ±2 mm |
| Cuerda | Proyección con escuadra y regla | ±0.5 a 1 mm |
| Espesor | Vernier | ±0.05 mm (más la compresión de la espuma: no apretar) |
| Perfil | Foto del canto | ±0.2 a 0.3 mm |
| Perfil | Medidor de perfiles | ±0.3 a 0.5 mm |
| Ángulos | Inclinómetro digital | ±0.1 a 0.2° |
| Masa | Báscula de 0.1 g | ±0.1 g |

**Reglas:**
1. Cada medida la toman **dos personas por separado**. Si difieren más de la incertidumbre esperada, se repite.
2. Medir **las dos semialas**. Una asimetría mayor de 1 mm en la cuerda o de 0.5° en la incidencia se anota, porque afecta la comparación entre un ala original y una morfante.
3. La espuma EPO se comprime: el vernier y el medidor de perfiles se apoyan sin presionar.
4. La temperatura afecta poco a la espuma, pero las alas guardadas dobladas o al sol pueden tener torsión permanente: medir con el ala a temperatura ambiente y anotar su estado.

---

## 9. Entregables

| Archivo | Contenido |
|---|---|
| `datos/medicion_<aeronave>_<semiala>.csv` | Estaciones, cuerdas, espesores, superficies de control |
| `datos/perfil_<aeronave>_<estación>.csv` | Puntos digitalizados (crudos) |
| `datos/<NOMBRE>.dat` | Perfiles normalizados en formato Selig |
| `datos/fotos/` | Fotografías originales con la retícula visible |
| Actualización del [documento 6](06_bixler3_ala_y_perfil.md) o el [7](07_ranger2400.md) | Tabla con los valores medidos, sustituyendo los del reporte de Stanford o los de las tiendas |

Una vez medido, se actualizan las constantes del ala en `datos/geometria_ala.py` para recalcular el número de Reynolds y la velocidad de pérdida con los datos propios.

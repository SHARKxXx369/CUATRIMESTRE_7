# 5. Mecanismos, actuadores y materiales

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 28 de noviembre de 2026
<!-- /equipo -->

Un perfil morfante tiene cuatro subsistemas: **estructura interna**, **piel**, **actuador** y **control**. Las opciones de cada uno se presentan pensando en un ala de espuma EPO de entre 1.5 y 2.4 m de envergadura.

## 5.1 Estructura interna

| Concepto | Cómo funciona | Para este proyecto |
|---|---|---|
| **FishBAC** (espina de pez) | Espina central delgada y flexible con costillas perpendiculares; un tendón tira de la punta | Muy viable: se imprime en 3D, se mueve con un servo y está bien documentado |
| **Costilla flexible optimizada** (*compliant rib*) | Retícula interna diseñada por optimización topológica que convierte un giro del actuador en la forma deseada | Viable; requiere FEM y varias iteraciones de impresión |
| **TRIC** (curvatura por traslación) | El intradós cortado se desliza y curva el borde de fuga | Viable; necesita un actuador lineal y piel que se deslice |
| **Costillas articuladas** (cadena de eslabones) | Varios segmentos rígidos unidos con bisagras pequeñas, cubiertos con piel flexible | Lo más sencillo de fabricar, pero no es del todo continuo |
| **Celular o metamaterial** | Celdas repetidas que se deforman en conjunto | Fuera del alcance inicial |
| **Costilla zigzag** (Kodigaddi, 2026) | Tramos en zigzag de TPU que se doblan al girar un larguero secundario | Alternativa a estudiar; sus dimensiones publicadas no caben en el S3021 del Bixler |

## 5.2 Piel

La piel debe estirarse en la dirección de la cuerda sin arrugarse y resistir la presión aerodinámica sin abombarse.

| Material | Ventaja | Desventaja |
|---|---|---|
| Silicón o elastómero (p. ej., lámina de silicón de 0.5 a 1 mm) | Se estira mucho; superficie lisa | Se abomba con la presión si no está pretensado; pesa |
| TPU impreso o en lámina | Se integra con la estructura impresa | Rigidez moderada; acabado superficial |
| Lámina delgada deslizante (PET, policarbonato o fibra de vidrio delgada) | Rígida contra la presión | Requiere una ranura o un deslizamiento en un extremo |
| Piel corrugada | Flexible en la cuerda y rígida en la envergadura | Aumenta el arrastre si no se cubre |
| Cinta o laminado de modelismo sobre una estructura flexible | Barato y ligero | Poca durabilidad con muchos ciclos |
| Piel y larguerillos impresos en TPU de dos durezas (Rivero et al., 2022) | Una sola pieza, sin pegado; falló hasta ~400 % de deformación en cupones | Requiere impresora multimaterial |

**Lo que dicen los artículos del grupo sobre la piel:**
- El arrugamiento, el pandeo y la deformación fuera del plano siguen abiertos (Ahmad et al., 2024). Kodigaddi vio arrugas en el intradós con silicón de 1 mm.
- La pretensión importa: Rivero usa 15 %; Guo et al. (2025), en alas de membrana, recomiendan una pretensión efectiva de 0.01 a 0.1.

## 5.3 Actuadores

| Actuador | Fuerza y velocidad | Peso y costo | Integración con PX4 |
|---|---|---|---|
| **Servo digital de modelismo** (p. ej., de 9 a 20 g y de 2 a 5 kg·cm) | Buena fuerza; respuesta de 0.1 s | Ligero y barato | Directa: salida PWM de la Pixhawk |
| Servo lineal | Bueno para TRIC | Poco común | PWM |
| SMA (alambre de nitinol) | Mucha fuerza, pero lenta (segundos) | Muy ligera; consume de 1 a 3 A | Requiere un controlador de corriente propio |
| Piezoeléctrico MFC | Rápido y con poca deformación | Caro; requiere de 500 a 1500 V | Requiere amplificador |

**Recomendación inicial:** un servo por segmento morfante, conectado a una salida auxiliar de la Pixhawk 6X. En PX4 se configura como una superficie más en el asignador de control (*control allocation*), igual que un alerón o un flap.

**Transmisión por tendones:** Rivero et al. añaden un brazo tensor con varilla roscada y ajustan la posición neutra tensando de forma distinta cada tendón.

## 5.4 Control

1. **Lazo abierto:** el piloto o PX4 manda una posición al servo y la forma depende de la carga. Es lo más sencillo para empezar.
2. **Programado por fase de vuelo:** curvatura fija para despegue, crucero y aterrizaje, como un flap de varias posiciones.
3. **Control de alabeo:** curvatura diferencial entre semialas en lugar de alerones (*morphing ailerons*).
4. **Lazo cerrado:** con un sensor de forma (galgas extensométricas o un potenciómetro en la punta) o de presión, la curvatura se ajusta para maximizar la L/D. Es el objetivo a largo plazo.

## 5.5 Requisitos preliminares para el Bixler 3 (a definir en `02_Concepto/`)

- **Ubicación:** borde de fuga de la semiala exterior, en lugar del alerón original.
- **Rango de deflexión equivalente:** de −10° a +15° en el borde de fuga.
- **Aumento de peso:** menos de 10 % del peso de la semiala original (pendiente de pesarla).
- **Montaje:** el módulo se instala sin modificar el larguero ni la unión del ala al fuselaje.
- **Velocidad:** de 0 a 100 % del recorrido en menos de 0.5 s, para controlar el alabeo.
- **Durabilidad:** más de 1000 ciclos completos sin despegue de la piel.
- **Validación:** ensayo estático con cargas equivalentes a la presión en crucero (de 12 a 13 m/s) antes de volar.

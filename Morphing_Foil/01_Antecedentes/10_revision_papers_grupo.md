# 10. Revisión de los papers del grupo Morphing Wing

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 28 de noviembre de 2026
<!-- /equipo -->

Revisión de los 10 artículos que Giovanni Vidal Flores compartió el 23 de noviembre de 2026 (ver [papers_grupo_morphing_wing/](papers_grupo_morphing_wing/LEEME.md)) y lo que cambian en el proyecto.

**Profundidad de la lectura** (28 de noviembre de 2026):
- **Rivero (2022):** texto completo.
- **Kodigaddi (2026):** configuración, materiales, método, validación experimental y conclusiones.
- **Los otros ocho:** resumen, conclusiones y los pasajes sobre los puntos citados aquí.

Se leyó el texto extraído de los PDF; las figuras no se revisaron. Antes de citar una cifra en un reporte, confirmarla en el original.

## 10.1 Objetivo que plantea Giovanni

Generar **modelos CAD de perfiles transformables** para hacer un **prototipo base de un metamodelo de Machine Learning**. Pidió revisar los artículos, en especial Rivero (2022) y Kodigaddi (2026). El plan de trabajo propuesto está en [04_metamodelo.md](../02_Concepto/04_metamodelo.md).

## 10.2 Rivero et al. (2022): FishBAC modular

Es el mismo concepto que nuestro diseño.

| Aspecto | Rivero et al. | Nuestro diseño (iteración 2) |
|---|---|---|
| Perfil y cuerda | NACA 23012, 270 mm; envergadura de 995 mm | S3021, de 90 a 205 mm |
| Zona morfante | Último 25 % de la cuerda | 40 % (alerón) y 35 % (flap) |
| Espina | Compuesto de carbono de 0.65 mm, [90/90/0/90/90], elegido por FEM | PETG impreso de 0.6 mm |
| Piel y larguerillos | Una sola impresión con dos TPU (NinjaFlex y Armadillo); larguerillos cosidos a la espina, sin adhesivo | Larguerillos impresos con la espina; piel de látex o silicón pegada |
| Pretensión de la piel | 15 %, más ~10 % en operación | 2 a 3 % |
| Tendones | Vectran de 2 mm, uno por lado, sobre un eje de acero de 6.35 mm | Dyneema de 0.6 mm sobre carretes en un tubo de carbono |
| Tensión | Ajustable con un brazo tensor y una varilla roscada | Se fija al montar |
| Anclaje trasero | Pieza de aluminio en dos mitades que sujeta la espina | Nudo o casquillo en x/c = 0.96 |
| Actuador | Servo de 45.5 kg·cm, en tres estaciones | KST X08 Plus de 3.85 kg·cm |
| Condición de prueba | 30 m/s, Re ≈ 540 000 | Re de 60 000 a 160 000 |

**Resultados:**
- ΔC_L ≈ 0.55 en la zona lineal (≈ 0.40 cerca de la pérdida) y ΔC_M ≈ 0.10.
- Desplazamiento del borde de fuga de z/c ≈ ±0.045 con entradas de ±30° en el actuador.
- Con aire a 30 m/s no bajaron los desplazamientos ni subió la potencia de forma apreciable: dominó la rigidez de la estructura, y el límite fue la carrera del servo.
- Los cupones de piel llegaron a ~400 % de deformación antes de fallar.
- Los propios autores señalan que **sus mediciones de arrastre no son fiables**, por efectos tridimensionales del montaje.

**Qué sí se puede usar:**
- Referencia experimental de que un FishBAC cambia bastante C_L y C_M.
- **Tensor de tendones** y ajuste de la posición neutra con tensión diferencial.
- Diseño modular: piel, tendones y piezas se cambian sin romper nada.
- Elección de la espina por FEM en vez de por tanteo.
- Larguerillos cada 7 mm en sus cupones, igual que nuestro paso.

**Qué no se traslada directamente:**
- Su servo tiene unas 12 veces el par del nuestro. Que a ellos no les faltara par no dice nada del nuestro, que sí fue el límite en la iteración 1.
- En nuestro alerón, a 25 m/s, el momento aerodinámico (0.117 N·m) es mayor que el elástico (0.050 N·m); no se puede suponer que la estructura domina.
- El Reynolds es de 3 a 9 veces mayor que el nuestro.
- Armadillo midió E = 275 MPa y NinjaFlex 15.3 MPa. Si se imprime piel bimaterial, elegir los TPU por su módulo.

## 10.3 Kodigaddi (2026): costillas zigzag flexibles

El archivo se llama "Kodiga", pero el autor es **S. P. Kodigaddi**.

**Configuración:**
- Cuerda de 200 mm; seis costillas de 5 mm separadas 85 mm.
- Costillas de TPU con cuatro tramos en zigzag; pieles rígidas de PLA de 1 mm y piel morfante de silicón de 1 mm.
- Larguero principal de carbono de 22 mm de diámetro exterior a 55 mm del borde de ataque; secundario de 14 mm a 87 mm; varilla de 4 mm a 169 mm.
- El giro del larguero secundario mueve la varilla del borde de fuga mediante tiras rígidas. No usa tendones.
- Masa del conjunto: 439 g.

**Resultados:**
- Deflexión en el borde de fuga con 5°, 10° y 15°: 8.71, 17.36 y 25.88 mm por FEM; 8.40, 16.85 y 25.10 mm medidos (error menor de 3.6 %).
- El esfuerzo crece hasta 2.5 veces y la energía de deformación hasta 8 veces en el mismo intervalo.
- Las placas de refuerzo suben la rigidez 12.6 % a 5° y solo 3 % a 15°.
- Los esfuerzos se concentran en la unión costilla–piel y en la varilla del borde de fuga.
- La piel se arrugó un poco en el intradós.

**Limitaciones:**
- La prueba fue con **actuación manual**; no se midieron fuerzas ni par.
- No se ensayaron los materiales. El módulo del TPU en su tabla (2.4 GPa) parece muy alto para un TPU: no reutilizarlo sin medir.
- La interacción fluido–estructura es de un solo sentido.

**Para el Bixler 3:** la cuerda coincide con la de la raíz (205 mm), pero **las dimensiones no caben**. El S3021 tiene unos 19 mm de espesor en la raíz y el larguero principal de Kodigaddi mide 22 mm. Habría que rediseñar el mecanismo, no solo escalarlo, y estimar su masa. Sirve como método (FEM no lineal validado con deflexión medida) y como segundo concepto para comparar.

## 10.4 Los otros ocho

| Artículo | Qué hace | Utilidad para el proyecto |
|---|---|---|
| **Bai et al. (2026)** | Revisión de alas de curvatura variable: pieles, estructuras y actuadores | Piel, estructura y actuador deben diseñarse juntos; no hay una solución universal. Que el actuador llegue a su posición no garantiza la forma. Menciona IA, ML y modelos sustitutos (Kriging) como líneas a seguir |
| **Beaverstock et al. (2015)** | Compara envergadura variable y FishBAC en un UAV de 25 kg | La curvatura variable mejora de 2 a 3 veces menos que reducir 25 % la envergadura, pero con mucha menor penalización de peso |
| **Murugan, Woods y Friswell (2015)** | FishBAC con piel de fibra curvilínea; modelo jerárquico 2D con viga homogeneizada | Modelo estructural barato, útil para generar datos del metamodelo |
| **Dhileep et al. (2022)** | NACA 0012 con curvatura por corrugado; XFOIL, OpenFOAM y Fluent a **Re = 1×10⁶** | XFOIL da menos arrastre que el CFD turbulento; esperan el valor real entre ambos a C_L medio y alto. A C_L bajo gana el perfil sin deformar. El Reynolds no es el nuestro |
| **Fasel et al. (2019)** | UAV de 2 m con costillas morfantes de fibra de carbono continua impresa; **volado** | Ocho actuadores, 48 mm de recorrido pico a pico, hasta 240°/s de alabeo, sin superficies con bisagra |
| **Ahmad et al. (2024)** | Revisión de pieles poliméricas | Arrugamiento, pandeo y deformación fuera del plano siguen sin resolverse |
| **Dayyani et al. (2015)** | Revisión de estructuras corrugadas | Muy flexibles en una dirección y rígidas en la otra; opción de piel o estructura |
| **Guo et al. (2025)** | Interacción fluido–estructura en alas de membrana y esqueleto | Recomienda pretensión efectiva de 0.01 a 0.1; con poca pretensión, +3 a 4 % de sustentación; en ráfaga, pico de sustentación ~9 % menor que un ala rígida. No son bordes de fuga morfantes |

## 10.5 Cambios a evaluar en el diseño

Ninguno se ha aplicado a `parametros_diseno.py`.

| # | Propuesta | Origen | Cómo decidirlo |
|---|---|---|---|
| 1 | Tensor ajustable para los tendones | Rivero | Ver si cabe en el bolsillo del servo; medir histéresis con y sin él |
| 2 | Revisar la pretensión de la piel. Con 2 a 3 % y ~2 % de deformación en operación, el lado que se comprime puede quedar casi sin tensión | Rivero, Kodigaddi, Guo | Cupón en el banco con la deflexión máxima; buscar arrugas |
| 3 | Piel y larguerillos impresos en TPU de dos durezas | Rivero | Requiere impresora multimaterial; comparar masa con la piel actual |
| 4 | Espina de compuesto en lugar de PETG | Rivero | Recalcular el momento elástico; revisar fluencia del PETG con tensión sostenida |
| 5 | Modelo FEM o de viga de la espina para sustituir la forma cuadrática supuesta | Rivero, Murugan | Comparar con la forma medida en el banco |
| 6 | Dar un margen de incertidumbre al C_D de XFOIL | Dhileep | Contrastar con CFD a nuestro Reynolds o con datos de túnel |
| 7 | Estudiar costillas flexibles como alternativa para el flap | Kodigaddi | Primero comprobar que un mecanismo así cabe en 19 mm |

## 10.6 Lectura pendiente

- Rivero, A. E., et al. (2021). Experimental aerodynamic comparison of active camber morphing and trailing-edge flaps. *AIAA Journal*, 59. Es la comparación FishBAC contra flap que más se acerca a nuestro análisis con XFOIL (citado por Rivero 2022).

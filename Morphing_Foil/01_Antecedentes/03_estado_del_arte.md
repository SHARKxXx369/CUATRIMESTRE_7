# 3. Estado del arte

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 28 de noviembre de 2026
<!-- /equipo -->

Este documento resume las líneas de investigación activas en perfiles morfantes, con énfasis en las que se pueden aplicar a un UAV pequeño. Los trabajos citados deben revisarse en su versión original antes de usarse en un reporte o artículo (ver [Referencias](08_referencias.md)).

## 3.1 Revisiones generales recomendadas

Para entrar al tema conviene leer primero, en este orden:

1. **Barbarino et al. (2011)**, *A Review of Morphing Aircraft*. Es la revisión más citada: clasificación, conceptos y actuadores.
2. **Vasista, Tong y Wong (2012)**, *Realization of Morphing Wings: A Multidisciplinary Challenge*. Explica por qué pocos conceptos llegan a volar.
3. **Thill et al. (2008)**, *Morphing Skins*. El problema de la piel.
4. **Li et al. (2018)**, revisión de modelado y análisis de alas morfantes.
5. **Weisshaar (2013)**, perspectiva histórica y retos futuros.
6. **Bai et al. (2026)**, revisión reciente de alas de curvatura variable: pieles, estructuras y actuadores.

Los 10 artículos que compartió el grupo Morphing Wing se resumen en el [documento 10](10_revision_papers_grupo.md).

## 3.2 Líneas de investigación en perfiles morfantes

### a) Borde de fuga flexible (*compliant trailing edge*)

El borde de fuga se sustituye por una estructura que se deforma elásticamente, diseñada por optimización topológica para que un solo actuador genere la forma deseada.

- **FlexFoil / ACTE (FlexSys y NASA):** es el caso más maduro, con 22 vuelos en un Gulfstream III entre noviembre de 2014 y abril de 2015, con deflexiones de −2° a +30°. En cada vuelo el flap quedó fijo en un ángulo; no se movió en vuelo.
- **ETH Zúrich (Molinari, Arrieta y Ermanni):** costillas flexibles optimizadas con actuadores piezoeléctricos, para UAV.
- **Ventaja:** sin huecos ni bisagras, y la estructura principal del ala no cambia.
- **Desventaja:** la estructura tiene que diseñarse con cuidado para soportar la carga aerodinámica.

### b) Esqueleto de espina de pez: FishBAC

Woods y Friswell (2012) propusieron una espina central flexible en la dirección de la cuerda, con larguerillos en la dirección de la envergadura, una piel elastomérica pretensada y un tendón de Kevlar que un servo enrolla en una polea.

- En el túnel de viento de baja velocidad de Swansea (Woods, Bilgen y Friswell, 2014), frente a un flap con bisagra, generó niveles similares de coeficiente de sustentación con un arrastre significativamente menor.
- Se imprime en 3D y se acciona con un servo, por lo que es **muy adecuado para un UAV de radiocontrol**.
- Las versiones posteriores incluyen modelos aeroelásticos y prototipos en UAV de prueba.
- **Tercera generación (Rivero et al., 2022):** espina de carbono, piel y larguerillos impresos en dos TPU, módulos desmontables y tensor de tendones. En túnel (Re ≈ 540 000), ΔC_L ≈ 0.55 y ΔC_M ≈ 0.10; los autores indican que su medición de arrastre no es fiable.
- **Modelado:** Murugan, Woods y Friswell (2015) usan un modelo jerárquico 2D con la espina como viga homogeneizada, que reduce el costo de cálculo.

### c) Curvatura inducida por traslación: TRIC

Se corta el intradós del borde de fuga para que sus dos lados se deslicen. Al desplazarlos con un actuador, el borde de fuga se curva.

- Lo desarrolló TU Delft (Werter, De Breuker y Abdalla, alrededor de 2016).
- Se usó en el demostrador **SmartX**, con varios segmentos independientes a lo largo de la envergadura para controlar la distribución de sustentación.

### c2) Costillas flexibles y estructuras corrugadas

- **Costillas zigzag (Kodigaddi, 2026):** TPU, largueros de carbono y piel de silicón, para UAV de bajo Reynolds. FEM no lineal validado con la deflexión medida (error menor de 3.6 %), con actuación manual.
- **Costillas impresas en carbono continuo (Fasel et al.):** voladas en un UAV de 2 m.
- **Corrugados (Dayyani et al., 2015; Dhileep et al., 2022):** muy flexibles en una dirección y rígidos en la otra.

### d) Actuación con materiales inteligentes

| Actuador | Trabajos representativos | Comentario |
|---|---|---|
| Aleación con memoria de forma (SMA, nitinol) | DARPA Smart Wing (fase 1); CRIAQ 7.1; NASA SAW | Mucha fuerza por peso, pero es lenta (se calienta y se enfría) y consume mucha energía |
| Piezoeléctricos MFC (*Macro Fiber Composite*) | Bilgen y Friswell; ETH Zúrich; *Spanwise Morphing Trailing Edge* (SMTE) de Pankonien e Inman (Universidad de Míchigan): segmentos activos con MFC que alternan con segmentos pasivos de panal elastomérico | Rápidos y precisos, pero de poca deformación; necesitan alto voltaje |
| SMA combinada con MFC | Pankonien y colaboradores: alerón "sinérgico" en el que la SMA da la deflexión grande y lenta, y el MFC la corrección rápida | Combina recorrido y velocidad, a costa de complejidad |
| Piezoeléctricos precomprimidos (PBP) | Vos y Barrett (TU Delft) | Amplifican la deformación de los piezoeléctricos |
| Servomotor convencional | FishBAC; la mayoría de los prototipos en UAV | Barato, conocido y compatible con PX4. **Es la opción realista para este proyecto** |

### e) Extradós flexible con control en lazo cerrado

En los proyectos CRIAQ 7.1 y MDO 505 (ÉTS de Montreal, laboratorio LARCASE de la Dra. Ruxandra Botez), actuadores internos empujan el extradós flexible. Unos sensores de presión detectan dónde ocurre la transición de flujo laminar a turbulento, y el control mueve el extradós para retrasarla y reducir el arrastre.

El mismo grupo, con O. Sugar-Gabor, estudió alas morfantes para el **UAS-S4 Ehécatl**, un UAV de **Hydra Technologies de México**. Optimizaron por métodos numéricos el perfil y el ala con líneas de actuación a lo largo de la envergadura, y reportaron reducciones de arrastre del perfil de hasta 14 % con desplazamientos de la piel de solo 2.5 mm (Aeronautical Journal, 2016, y trabajos relacionados). Es un antecedente directo y numérico sobre un UAV mexicano; no se encontró que haya volado.

### f) Estructuras celulares y metamateriales

El ala digital de NASA y MIT está hecha de celdas repetidas de compuesto. Se tuerce de forma continua con dos actuadores. Es interesante como dirección futura, pero requiere fabricación más compleja.

## 3.3 Morphing en UAV pequeños (envergadura de 1 a 3 m)

Tendencias comunes en la literatura reciente:

- **Fabricación:** impresión 3D de costillas flexibles en TPU, PETG o nylon, y piel de elastómero (silicón, látex) o de lámina delgada deslizante.
- **Actuación:** servos digitales de modelismo, a veces con tendones o varillas.
- **Validación:** XFOIL o XFLR5 para el perfil, FEM para la estructura, túnel de viento de baja velocidad y, al final, vuelo instrumentado.
- **Frente a otros tipos de morphing:** en un UAV de 25 kg, Beaverstock et al. (2015) calculan que la curvatura variable mejora de 2 a 3 veces menos que reducir 25 % la envergadura, pero con mucha menor penalización de peso.
- **Beneficios reportados:** mejor L/D fuera del punto de diseño, control de alabeo sin alerones y menor resistencia por resbalamiento lateral en virajes. Las cifras dependen mucho del caso, por lo que se deben comparar con la configuración original del mismo avión.
- **Problemas recurrentes:**
  - la piel se arruga o se despega;
  - la estructura flexible pierde rigidez a la torsión;
  - hay histéresis por fricción;
  - el peso aumenta frente al alerón original;
  - es difícil medir la forma real en vuelo.

## 3.4 Oportunidad para este proyecto

| Aspecto | Lo que existe | Lo que puede aportar el proyecto |
|---|---|---|
| Plataforma | Prototipos de laboratorio, a menudo sobre alas hechas a la medida | Un **módulo morfante que se instala en un ala comercial de espuma EPO** (Bixler 3 y Ranger 2400), fácil de replicar |
| Condición de vuelo | Pruebas a nivel del mar | Vuelos a ~1,900 m de altitud (Querétaro), con densidad entre 19 y 23 % menor según la temperatura. El número de Reynolds baja y los efectos laminares pesan más |
| Instrumentación | Túnel de viento | Integración con PX4, Pixhawk 6X y FlightMode Studio para medir el efecto en vuelo real |
| Costo | Actuadores piezoeléctricos o SMA, fabricación especializada | Impresión 3D y servos de modelismo, al alcance de un laboratorio universitario |
| Diseño | Simulación caso por caso; el ML se plantea como línea a seguir (Bai et al., 2026) | Un **metamodelo** entrenado con el flujo paramétrico propio y comprobado con un prototipo ([propuesta](../02_Concepto/04_metamodelo.md)). No se ha hecho una búsqueda para saber qué tan novedoso es |

La hipótesis de trabajo sería: *un borde de fuga morfante tipo FishBAC, impreso en 3D y montado en la semiala exterior del Bixler 3, mejora la L/D en planeo y en viraje frente al alerón original sin aumentar el peso del ala en más del 10 %*. Esta hipótesis se definirá en `02_Concepto/`.

# 1. Qué es un morphing foil

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 28 de noviembre de 2026
<!-- /equipo -->

## Definición

Un **ala morfante** (*morphing wing*) cambia su geometría en vuelo para adaptarse a cada condición: despegue, crucero, planeo, maniobra o aterrizaje. Un **perfil morfante** (*morphing foil* o *morphing airfoil*) es el caso particular en que cambia la **forma de la sección transversal**: la curvatura (*camber*), el espesor o la forma del borde de ataque o de fuga.

La diferencia con una superficie de control convencional es la continuidad. Un alerón o un flap gira sobre una bisagra y deja un quiebre y un hueco en la superficie. Un perfil morfante se deforma de manera **suave y continua**, sin huecos. Por eso produce el mismo cambio de sustentación con menos arrastre y menos ruido.

```
Perfil con flap convencional            Perfil morfante (camber continuo)

   ______________                          ______________
  /              \___                     /              `-.__
 (________________|  \  <- bisagra y      (____________________`--.
                   \__\    hueco                                 `--
```

## Por qué interesa

Un ala fija está optimizada para un solo punto de diseño, por lo general el crucero. Fuera de ese punto pierde eficiencia. Las aves resuelven esto cambiando la forma del ala de manera continua. Un perfil morfante busca lo mismo:

- **Más sustentación a baja velocidad** sin el arrastre de un flap ranurado.
- **Mejor relación sustentación/arrastre (L/D)** en cada fase del vuelo, lo que se traduce en más autonomía.
- **Control de alabeo sin alerones**, con un cambio de curvatura diferencial en cada semiala.
- **Alivio de cargas** por ráfagas o maniobras, al redistribuir la sustentación a lo largo de la envergadura.
- **Menos ruido** (sin huecos ni bordes laterales de flap), algo relevante en aviación comercial.

## Clasificación

La clasificación más usada (Barbarino et al., 2011; Sofla et al., 2010) separa tres familias:

| Familia | Cambio | Ejemplos |
|---|---|---|
| **Planta** | Envergadura, flecha, cuerda | Alas de flecha variable (F-14), alas telescópicas (MAK-10) |
| **Fuera del plano** | Torsión (*twist*), diedro o ala de gaviota, flexión en envergadura | Alabeo de alas de los hermanos Wright, puntas plegables (XB-70, NASA SAW) |
| **Perfil** (*morphing foil*) | Curvatura, espesor, borde de ataque o de fuga | Mission Adaptive Wing del AFTI/F-111, FlexFoil, FishBAC |

Este proyecto pertenece a la tercera familia y, dentro de ella, al **cambio de curvatura del borde de fuga** (*trailing-edge camber morphing*). Es el tipo más estudiado para UAV pequeños, porque no requiere cambiar la estructura principal del ala.

## El reto central

Un perfil morfante debe cumplir dos requisitos opuestos:

1. Ser **flexible** en la dirección en que se quiere deformar, para que un actuador pequeño y ligero lo mueva.
2. Ser **rígido** ante las cargas aerodinámicas, para que la presión del aire no lo deforme de manera indeseada ni provoque aleteo (*flutter*).

A esto se suma la **piel**: debe estirarse o deslizarse sin arrugarse, conservar su forma bajo presión y resistir muchos ciclos. La mayor parte de la investigación actual trata de resolver este conflicto entre flexibilidad y rigidez (ver [Mecanismos, actuadores y materiales](05_mecanismos_actuadores_materiales.md)).

La revisión de Bai et al. (2026) insiste en que piel, estructura, actuador y control no se pueden optimizar por separado: la rigidez de la piel cambia la fuerza que necesita el actuador, y que el actuador llegue a su posición no garantiza que el perfil tenga la forma buscada.

## Términos básicos

| Término | Significado |
|---|---|
| Cuerda (*c*) | Distancia del borde de ataque al borde de fuga |
| Curvatura (*camber*) | Separación máxima entre la línea media del perfil y la cuerda, en % de *c* |
| Espesor relativo (*t/c*) | Espesor máximo dividido entre la cuerda |
| Número de Reynolds (*Re*) | `Re = ρ·V·c / μ`. En UAV pequeños está entre 50 000 y 250 000, régimen donde las burbujas de separación laminar dominan el comportamiento del perfil |
| L/D | Relación entre sustentación y arrastre; indica la eficiencia aerodinámica |
| Estructura flexible (*compliant mechanism*) | Mecanismo que se mueve por deformación elástica de sus piezas, sin bisagras |
| Metamodelo (modelo sustituto) | Modelo que aprende de muchas simulaciones o ensayos y predice el resultado mucho más rápido ([propuesta del proyecto](../02_Concepto/04_metamodelo.md)) |

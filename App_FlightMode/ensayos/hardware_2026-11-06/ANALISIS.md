# Vuelo del 6 de noviembre de 2026

Los ULog se descargaron de la Pixhawk 6X por USB el 12 nov. Se usó
`python -m server.px4logs get COM3 … --ids 234-242`, con QGroundControl cerrado.

- **Revisión automática:** «Revisar vuelo» de la app (`studio/server/triage.py`), en `triage/`.
- **Figuras:** en `procesado/`.
- **Horas:** locales (UTC − 6), tomadas del GPS de cada log.

**PX4 arrancó una sola vez, a las 13:37:50.** Los nueve logs son seguidos (cada armado abre uno
nuevo).

## Resumen del día

| log | hora local | modo | qué fue |
|---|---|---|---|
| 234 | 13:41:33–13:47:17 | MANUAL → STAB | 6 min armado en tierra. Al final, el avión se manipuló a mano (cabeceo de 62°, motor sin salida, sin desplazamiento); el detector de aterrizaje lo tomó como «despegue» y saltó `fd_pitch`. **No fue un lanzamiento.** |
| 235 | 13:47:59–13:51:36 | STAB → MANUAL | En tierra. |
| 236 | 13:51:36–13:52:42 | MANUAL → STAB | En tierra. PX4: `Preflight Fail: Strong magnetic interference`. |
| 237–239 | 13:52:50–13:55:47 | STAB | Armados cortos en tierra. |
| 240 | 13:57:19–13:57:49 | STAB → MANUAL | Igual que el 234: manipulación en tierra (cabeceo −54…+18°, motor sin salida, velocidad 0). **No fue un lanzamiento.** |
| 241 | 13:58:40–13:59:55 | STAB | En tierra. |
| **242** | **13:59:56–14:04:40** | **STAB** | **Vuelo de 3 min 57 s** (despegue 14:00:40, aterrizaje 14:04:37). |

- **StepTest:** no se usó. Ningún log tiene muestras en modo externo ni mensajes del cliente DDS.
- **Registros de la Pi:** no se pueden fechar. Su reloj no tenía hora real (el 16 oct marcaba
  «31 oct»). Los que no duplican los del 16 oct quedaron en `ensayos/registros_pi_sin_fecha/`.
- **RC:** sin pérdidas en ningún log (0 tramas perdidas de 37 107 en el 242).

## Vuelo 242

![vuelo completo](procesado/log242_vuelo.png)

### Datos generales

| dato | valor |
|---|---|
| Lanzamiento | Motor al 100 %. CAS de 15 m/s a los 3 s; velocidad sobre el suelo de 9.4 m/s a los 0.5 s. **Lanzamiento bueno.** |
| Altura máxima | ≈ 69 m sobre el punto de lanzamiento (a los 110 s) |
| Motor | 1.0 al lanzar → 0.8 → 0.63 → 0.55 → 0.5; ≈ 0.3 en la aproximación |
| CAS (50–255 s) | mediana 11.4 m/s, p5 8.4, mínima 6.8. 21 s por debajo de 9 m/s y 4 s por debajo de 8 m/s |
| Viento (EKF) | 2.5 m/s (p90 3.8) desde 96° (este) |
| Batería | 15.96 → 15.06 V, 23.6 A máx. |
| Actitud | alabeo medio +10.5° (giros a la derecha); cabeceo máx. 25° |

### Pérdida de ala en el giro final (264–270 s, 14:04:20–14:04:26)

![final](procesado/log242_final.png)

1. A baja altura (≈ 0 m sobre el lanzamiento) y con el motor en 0.32, el piloto gira a la derecha
   (stick +0.6…+0.9). El rumbo cambia unos 100°.
2. La IAS cae de 9 a 4.5 m/s mientras la velocidad sobre el suelo se mantiene en ~10 m/s: el
   giro se hizo hacia el viento de cola.
3. **A los 269 s cae el ala derecha:** alabeo de 68–76° y PX4 marca `Attitude failure (roll)`
   (`fd_roll`). El alerón estaba ya a −1.0 (tope izquierdo).
4. El piloto lo recupera en ≈ 1.5 s, baja con el motor casi en ralentí y toca tierra a los 279 s.
   El toque es brusco: la velocidad sobre el suelo pasa de 7.6 a 0 m/s en 0.5 s y la guiñada a
   −167°/s, un trompo en el suelo.

Es el mismo patrón de los choques del 23 oct: **giro lento con poco motor → pérdida del ala
derecha**. Esta vez hubo altura y tiempo para recuperarlo.

### Trim: el avión necesita alerón izquierdo constante

En los 38 s de vuelo nivelado (|alabeo| < 5°, |p|, |r| < 8°/s, CAS > 9 m/s), el controlador de
STAB sostuvo:

| superficie | mediana | lectura |
|---|---|---|
| alerón (servo 0) | **−0.27** (p25 −0.30, p75 −0.24) | ≈ 27 % de alerón izquierdo para volar recto, con el stick del piloto en 0.00 |
| elevador (servo 1) | −0.16 | |
| timón (servo 2) | +0.17 | |

`TRIM_ROLL` = `CA_SV_CS0_TRIM` = 0. **Hay un momento de alabeo a la derecha constante.** Es la
tendencia que ya se vio en los lanzamientos del 23 oct. Con un cuarto del recorrido gastado en
compensarla, queda menos alerón para recuperar una caída del ala derecha. Además, en MANUAL el
avión rolaría a la derecha en cuanto el piloto suelte el stick.

## Otros hallazgos

- **Pitot sin recalibrar:** `SENS_DPRES_OFF` sigue en 32.06 Pa y en reposo marca −3 a −4.4 m/s.
  A velocidad de vuelo el error es pequeño (≈ 0.5 m/s), pero hay que recalibrarlo antes de
  StepTest: el aborto por envolvente usa la CAS.
- **Motor:** `PWM_MAIN_MIN4/MAX4` = 1000/2000. El tope de 1800 µs del 23 oct ya está corregido.
- **Magnetómetro:** `Strong magnetic interference` en el log 236. Revisar la ubicación de la
  brújula respecto a la Pi, el regulador y los cables de batería, y recalibrar.
- **Detector de aterrizaje:** manipular el avión armado en tierra genera «despegues» falsos, y
  con ellos `fd_pitch`/`fd_roll`. Conviene desarmar antes de cargarlo.

## Recomendaciones antes del próximo vuelo

1. **Corregir el alabeo a la derecha mecánicamente,** no con el controlador. Revisar en este
   orden: alabeo/torsión del ala (sobre todo tras los impactos), centrado lateral del CG (Pi 5,
   regulador, batería), neutro de las varillas de los alerones y simetría de su recorrido.
   Objetivo: alerón medio ≈ 0 en vuelo nivelado (revisar en el siguiente log con
   «Revisar vuelo» o con `trim242.py`).
2. **Giros a baja altura con motor:** mantener ≥ 11–12 m/s de CAS, sobre todo al girar a favor
   del viento. No girar en la aproximación final con el motor en ralentí.
3. Recalibrar el pitot y el magnetómetro.
4. Desarmar antes de manipular el avión en tierra.

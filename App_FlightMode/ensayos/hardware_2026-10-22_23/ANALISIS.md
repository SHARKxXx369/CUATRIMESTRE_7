# Análisis — pérdidas de control del 23 oct 2026

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Logs descargados de la Pixhawk 6X por USB con `procesado/bajar_logs.py`:
`python bajar_logs.py COM3 ulog --ids 229,228`. Antes hay que cerrar QGroundControl, que bloquea el puerto.

**Hora local = UTC − 6.** Estado del log de ayer (22 oct, ids 169–222): en descarga, pendiente de revisar.

## Vuelos del 23 oct

| log | hora local | modo | resultado |
|---|---|---|---|
| 223 | 08:26 | MANUAL → STAB | en tierra 5 min. El agente DDS reconecta 3 veces (113 s, 155 s, 269 s). |
| 224 | 08:31 | MANUAL | 2 lanzamientos fallidos (≈2 s en el aire, pitch 62°). |
| 225 | 08:33 | MANUAL | lanzamiento fallido (3 s). |
| **226** | 08:34 | MANUAL → STAB (10.7 s) | **pérdida de control en STAB.** Roll 67° y luego −29°; `fd_roll` a los 18.2 s; impacto ≈19.5 s. |
| 227 | 08:41 | MANUAL | en tierra. |
| 228 | 08:46 | STAB | en tierra. DDS: `create entities failed` (agente sin recursos al reconectar). |
| **229** | 08:49 | MANUAL | **pérdida de control.** Vuelo de 8 s, roll −125° y pitch −58°, impacto a ≈48 s. Queda invertido. |

![226](procesado/log226_stab_perdida.png)
![229](procesado/log229_manual_perdida.png)

## Qué se descartó

- **Pérdida de RC.** `input_rc` registra 0 tramas perdidas de 44 831 (226) y de 62 169 (229), sin `rc_lost`, RSSI constante y huecos máximos de 0.2 s.
- **Mando invertido.**
  - En MANUAL, alerón + da *p* + y alerón − da *p* − (229, 43–47 s).
  - En STAB, el controlador corrige con el signo correcto. Por ejemplo, con roll de +26° manda alerón −1.
- **Nodo ROS / StepTest.** No hubo modo externo activo en ningún vuelo. El enlace DDS no participa en MANUAL ni en STAB.
- **Viento fuerte.** La velocidad sobre el suelo (7–10 m/s) coincide con la CAS en todos los rumbos, así que el viento era débil (≲2 m/s).

## Causa más probable: vuelo por debajo de la velocidad de pérdida

**Log 226 (STAB):**
- La CAS validada fue de 5–8 m/s durante todo el tramo en STAB, con `FW_AIRSPD_STALL` = 7 y `FW_AIRSPD_MIN` = 10.
- El throttle estuvo en 20–47 % de stick (60–73 % de motor) con la nariz arriba (stick de pitch −0.3…−0.6, θ de 5 a 15°).

| t (s) | roll | roll_sp | alerón | *p* | lectura |
|---|---|---|---|---|---|
| 15.0 | +26° | +8° | −1.00 | +35°/s | saturado |
| 16.0 | −27° | −19° | +0.73 | −91°/s | sobrecorrige |
| 17.75 | +22°→+67° | −44° | **−1.00** | **+110°/s** | **rola en contra del alerón a tope → ala en pérdida** |
| 18.5 | +45° | −45° | −1.00 | −150°/s | caída |

**Por qué el alerón golpea de tope a tope.** Con `FW_ARSP_SCALE_EN=1`, PX4 escala la salida por $(V_{trim}/\max(V, V_{stall}))^2$. Con $V \le 7$ m/s eso da $(15/7)^2 \approx 4.6$ veces la ganancia. Es correcto a baja velocidad, pero aquí lleva los alerones a saturación. La causa de fondo es la velocidad, no el ajuste de ganancias.

**Log 229 (MANUAL):**
- Se lanzó a motor completo, pero a los 0.3 s del lanzamiento la velocidad sobre el suelo era de solo 4 m/s.
- Sin mando, rola a la derecha hasta +52° en 0.7 s. Con alerón izquierdo a tope tarda >1 s en detenerse, lo que indica muy poca autoridad.
- Se recupera (42–45 s) y luego sube con la nariz +15…+27°. La velocidad cae de 13 a 5 m/s aun con motor ≥ 0.9.
- Entra en pérdida a la izquierda. El piloto mete alerón izquierdo a tope y elevador arriba a tope (47.8–48 s), lo que agrava la pérdida y la convierte en barrena. Impacta con *v_z* ≈ 12 m/s.

**Patrón común en 226 y 229.**
- Con motor alto, poca velocidad y mando neutro, el avión rola solo a la **derecha** al despegar: +13→+54° en 3.5 s en el 226 y +52° en 0.7 s en el 229.
- Encaja con par del motor más baja velocidad. También podría haber una asimetría (ala torcida, trim de alerón, peso descentrado de la Pi).

## Hallazgos secundarios

- **Pitot.** En reposo marca −2 a −4 m/s (`SENS_DPRES_OFF` = 32 Pa) y −6.5 m/s tras el choque del 229. En el 229 `airspeed_validated` fue NaN todo el vuelo. Hay que recalibrar el offset y revisar mangueras y estado del tubo tras los impactos.
- **DDS.** En el 228, `create entities failed` para `register_ext_component_reply`, `mode_completed` y otros: el agente de la Pi no pudo crear entidades al reconectar. No afectó a estos vuelos, pero StepTest no podría registrarse así.
- **22 oct, log 222.** `manual_control_signal_lost` en tierra → failsafe LAND (23:23 UTC). Hubo una pérdida de RC en banco ayer. Revisar.

## Recomendaciones antes de volver a volar

1. **Velocidad.** Lanzar con el motor a fondo, firme y con la nariz 5–10° arriba (no más). No reducir throttle ni tirar del elevador hasta superar ~12 m/s. Mantener CAS ≥ 11–12 m/s; el límite de pérdida es de 7 m/s, y probablemente mayor con el peso actual.
2. **Recuperar una pérdida.** Primero elevador neutro o abajo. Nivelar con timón y alerón suave, sin alerón a tope con el ala ya caída.
3. **Revisión en tierra:**
   - CG en el punto del manual del Bixler, con la Pi y la batería en su sitio;
   - centrado lateral (la Pi y los cables del mismo lado desplazan el CG);
   - alas y alerones sin torcedura;
   - trim de alerón en neutro;
   - superficies sin juego tras los golpes.
4. **Pitot.** Recalibrar el offset en QGC con el tubo tapado. Verificar que en reposo marque ~0 m/s.
5. **STAB.** Entrar a STAB solo con velocidad (≥ 12 m/s), no a baja altura ni a baja velocidad. Opcional: subir `FW_AIRSPD_STALL` a 9–10 m/s para que el escalado no infle tanto la ganancia y el TECS use márgenes realistas.

# Vuelo del 13 de noviembre de 2026: pérdida del Bixler 3

Los ULog 243–256 se descargaron por USB con `python -m server.px4logs get COM3`. La revisión
automática está en `triage/`.

## Qué hay en los logs

| log | hora UTC | qué fue |
|---|---|---|
| 243–244 | mañana | en tierra (calibraciones) |
| 245 | 15:10 | lanzamiento corto en STAB **sin motor** (motor sin salida), 2.2 s en el aire; `PWM_MAIN_REV = 7` |
| 246–254 | 15:23–15:38 | en tierra. **Entre 245 y 246 cambian `PWM_MAIN_REV` de 7 a 0** (se quita la inversión de las salidas 1–3) y `SENS_DPRES_OFF` de 32.06 a 29.91 |
| 255 | 21:00 | armado en STAB, «despegue» falso del detector (velocidad sobre el suelo 0): manipulación en mano |
| **256** | **21:02** | **lanzamiento final, 3 s en el aire, impacto** |

## Log 256, segundo a segundo (t = 0 es el lanzamiento)

| t (s) | motor | stick cabeceo | elevador (servo 1) | cabeceo | alabeo |
|---|---|---|---|---|---|
| 0.00 | 1.00 | 0 | −0.81 | +10° | −4° |
| 0.25 | 1.00 | 0 | **−1.00** | **+55°** | +3° |
| 1.00 | 1.00 | +0.72 | −1.00 | **+83°** | −18° |
| 1.25 | 1.00 | +1.00 | +0.90 | +80° | **+178°** (invertido) |
| 1.5–3.0 | 1.00 | | ±1 | 56° → 1° | 74–104° |
| 3.25 | 1.00 | | −1.00 | −30° | +112° → impacto |

- STAB mandó **elevador a tope en el sentido de "bajar la nariz"** desde el primer cuarto de
  segundo y la nariz siguió subiendo a 55°/s–135°/s: el mando producía el efecto contrario.
  **Es la firma de un elevador invertido** (realimentación positiva del lazo de cabeceo). El
  video previo al lanzamiento lo confirma según el equipo.
- El avión subió casi vertical, entró en pérdida (`fd_pitch` 27.8 s), PX4 activó *failsafe* →
  Hold (LOITER), que usa el mismo lazo invertido, rodó a 178° y cayó.
- El motor estuvo al 100 % todo el tiempo y el RC sin pérdidas: **no fue falla de motor ni de enlace**.

## Causa

La inversión se introdujo con el cambio de `PWM_MAIN_REV` 7 → 0 (o con un cambio mecánico del
servo/varilla en la recalibración) y no se detectó porque la prueba de sentidos en STAB no
se hizo o no se interpretó. En MANUAL un elevador invertido también lo habría hecho subir:
el error está en la salida, no en el controlador.

## Otros hallazgos

- **Pitot:** en el lanzamiento la CAS marca −12 a −17 m/s mientras la velocidad sobre el
  suelo sube a 15 m/s. Valores negativos grandes indican **mangueras del pitot cruzadas**
  (total/estática) o el tubo mirando hacia atrás. Corregir en el avión nuevo; con eso, el
  aborto por envolvente de StepTest saltaría siempre.
- `PWM_MAIN_REV = 0` también afecta alerón y timón: verificar sus sentidos en el avión nuevo.

## Lista de comprobación obligatoria antes de cada lanzamiento

1. **MANUAL:** stick atrás → borde del elevador **arriba**; stick a la derecha → alerón
   derecho **arriba**; pedal derecho → timón a la derecha.
2. **STAB:** bajar la nariz con la mano → el elevador sube (corrige hacia arriba); alabear a la
   derecha → alerón derecho **baja** (corrige a la izquierda).
3. Pitot: en reposo ≈ 0; al soplar, valor **positivo**.
4. Cualquier cambio en `PWM_MAIN_REV`, `CA_SV_*` o la mecánica obliga a repetir 1–3.

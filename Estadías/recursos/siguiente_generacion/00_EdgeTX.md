# EdgeTX (radiocontrol)

**No se dejó ninguna configuración de radio guardada.** Configurar el radiocontrol por SBUS quedó como pendiente del proyecto StepTest.

## Lo que debe cumplir la configuración

- El radiocontrol se conecta a la Pixhawk por SBUS.
- El modo StepTest tiene los parámetros `rc_aux_channel = 1` y `rc_trigger_level = 0.5` (canal auxiliar y nivel de disparo desde el radio).
- Antes de volar, verifica en modo STAB que cada superficie se mueva en el sentido correcto.

## Documentación oficial

- Manual de EdgeTX: <https://manual.edgetx.org/>
- Proyecto EdgeTX: <https://edgetx.org/>

Cuando configures el radio, guarda en esta carpeta el respaldo del modelo y una nota con la asignación de interruptores.

# Banco de Pruebas FAM

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Banco de pruebas de motor (SP-275 con ECU UniCal) con medición de empuje por celdas de carga y ESP32-S3.

| Carpeta | Contenido |
|---|---|
| `01_Documentacion` | Reporte de pruebas, procedimiento de arranque/paro, concentrado de gráficas |
| `02_Manuales` | Manuales del motor SP-275, ECU, UniCal y T-Motor U15 XL |
| `03_CAD/SolidWorks_BancoDePruebas` | Ensamble y piezas SolidWorks (ensamble principal: `banco de pruebas completo.SLDASM`) |
| `03_CAD/STEP` | Exportaciones STEP (banco completo, empotre) |
| `04_Datos/Celdas_de_carga/Prueba_Motor_Normal` | Corridas de empuje, configuración normal |
| `04_Datos/Celdas_de_carga/Prueba_Motor_Helice_34x12_Pull` | Corridas de empuje con hélice 34x12 en pull |
| `04_Datos/Celdas_de_carga/Sin_clasificar_2026-09` | Capturas sin prueba asignada, nombradas por fecha y hora (AAAA-MM-DD_HHMM) |
| `04_Datos/Celdas_de_carga/_para_revisar` | Archivo duplicado y archivo vacío, candidatos a borrar |
| `04_Datos/ECU` | Export de UniCal (2026-06-11) y logs de la ECU de las pruebas de empuje de septiembre |
| `05_Software/firmware_esp32s3_idf` | Firmware actual (ESP-IDF); ver `GUIA_DE_USO.md` y `CODIGO.md` |
| `05_Software/firmware_esp32s3_arduino` | Firmware Arduino anterior |
| `05_Software/pc_adquisicion_udp_legacy` | Adquisición por UDP en PC (Python, legado) |
| `05_Software/UniCal` | Instalador del software UniCal |
| `06_PCB/v1_original_EasyEDA` | Gerbers de la PCB original (solo de referencia; sus pines no coinciden con el firmware) |
| `06_PCB/v2_optimizada` | PCB rediseñada en KiCad 10, importable en Altium: esquemático, placa ruteada, Gerbers, BOM y renders. Ver su `LEEME.md` |
| `07_Pendulo_Bifilar_SRA` | Prueba de péndulo bifilar del SRA (13-nov-2026): videos de frente y de abajo (`P1`–`P4`), pesos y croquis en `datos/`, análisis en `analisis/pendulo_bifilar.py` y reporte LaTeX en `reporte/`. Resultado: I<sub>zz</sub> = 271.0 ± 4.4 kg·m² (T = 2.001 ± 0.005 s, m = 166.95 kg) |

## Abrir el firmware en VS Code

Abrir `Banco_de_Pruebas_FAM.code-workspace` (o directamente la carpeta `05_Software/firmware_esp32s3_idf`). La extensión ESP-IDF (v6.1, objetivo esp32s3) queda lista para Build, Flash y Monitor desde la barra inferior. Las carpetas `build*` son generadas: si se mueve el proyecto de lugar, borrarlas y recompilar.

## Estado (27 de noviembre de 2026)

- Pruebas de motor del 11 al 18 de septiembre terminadas; los datos existentes son definitivos (empuje máximo de 294.5 N con la hélice 34x12 en *pull*).
- Firmware ESP-IDF: 42 de 42 comprobaciones en simulación (Wokwi); sin prueba en el banco real.
- PCB v2 (KiCad 10): diseñada, con ERC y DRC en 0 errores y cotizada; **no hay registro de fabricación** ni de calibración con masas patrón ni de pruebas de motor con el sistema nuevo.
- Péndulo bifilar del SRA (`07_Pendulo_Bifilar_SRA`): terminado y documentado; la masa (166.95 kg) viene de la hoja de pesos y no se verificó pesando la aeronave completa.

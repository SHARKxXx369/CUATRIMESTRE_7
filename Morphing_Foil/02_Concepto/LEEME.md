# 02_Concepto: diseño del ala morfante del Bixler 3

| Archivo | Contenido |
|---|---|
| [01_requisitos_y_seleccion.md](01_requisitos_y_seleccion.md) | Requisitos, matriz de decisión (gana FishBAC con tendones) e iteraciones del diseño |
| [02_diseno_ala_morfante.md](02_diseno_ala_morfante.md) | Diseño de las versiones A (alerones) y B (alerones y flaps): geometría, módulo morfante, aerodinámica, cargas, servo, masa, fabricación, riesgos y pruebas |
| [03_cableado_y_px4.md](03_cableado_y_px4.md) | Diagramas de cableado, salidas PWM, alimentación, mazo, conector de raíz y parámetros de PX4 v1.17 |
| [04_metamodelo.md](04_metamodelo.md) | Propuesta del metamodelo de Machine Learning: variables, plan y preguntas para Giovanni |
| `parametros_diseno.py` | **Fuente única** de parámetros, que usan el análisis y el CAD |
| `diagrama_cableado.py` | Genera `img/cableado_version_A.png` y `img/cableado_version_B.png` |
| `img/` | Figuras (planta, perfiles, polares, cortes, cableado) |

Para rehacer todo después de medir el ala:

```bash
# 1. editar parametros_diseno.py con la planta medida
cd ../03_Simulacion
python morph_xfoil.py --xs 0.60 && python morph_xfoil.py --xs 0.65 && python morph_xfoil.py --xs 0.70
python analisis_diseno.py
cd ../04_CAD
python ala_morfante_cad.py          # requiere: pip install cadquery
cd ../02_Concepto
python diagrama_cableado.py
```

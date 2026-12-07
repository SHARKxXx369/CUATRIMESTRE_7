# 04_CAD: modelo paramétrico del ala morfante (CadQuery)

`ala_morfante_cad.py` genera la semiala izquierda en sus dos versiones, a partir de `../02_Concepto/parametros_diseno.py` y de los radios de carrete calculados en `../03_Simulacion/resultados/analisis.json`.

```bash
pip install cadquery
python ala_morfante_cad.py              # versiones A y B
python ala_morfante_cad.py --version A --sin-stl
python ala_morfante_cad.py --solo-cortes   # solo las figuras de corte
```

Salida en `salida/A/` y `salida/B/`:

| Archivo | Pieza | Material sugerido |
|---|---|---|
| `ala_rigida.step` | Cuerpo de la semiala, con el alojamiento del tubo de 8 mm y de la varilla de 4 mm, los bolsillos del servo y del conector MPX, el paso del tubo de torsión, las ventanas de los carretes, el canal de cables y los canales de tendones | LW-PLA por tramos, o plantilla para cortar espuma con hilo caliente |
| `espina_<segmento>.step/.stl` | Espina con larguerillos, pared de anclaje y orificios de tendones | PETG |
| `piel_<segmento>.step/.stl` | Piel de la zona morfante, de 0.3 mm | Látex o silicón (el STL sirve como plantilla); TPU 85A si se imprime |
| `carretes_<segmento>.step/.stl` | Carretes sobre el tubo de 6 mm | PETG o nylon |
| `ensamble_version_<X>.step` | Ensamble completo | — |
| `masas.json` | Volúmenes y masas estimadas | — |
| `vista_version_<X>.png` | Vista 3D | — |

**Notas:**
- Eje X en la dirección de la cuerda, Y en la envergadura (desde la raíz) y Z hacia arriba, en mm. La semiala derecha es el espejo en Y.
- Las ventanas de aligeramiento de los larguerillos se consideran en la masa (`masa_g_PETG_con_ventanas`), pero no están dibujadas.
- El borde de fuga tiene 0.4 mm de espesor; el S3021 lo tiene cerrado.
- Para el [metamodelo](../02_Concepto/04_metamodelo.md), la geometría se cambia hoy editando `parametros_diseno.py`; faltan argumentos para generar variantes en serie.
- El modelo no incluye tensor de tendones (propuesta del [documento 10](../01_Antecedentes/10_revision_papers_grupo.md)).

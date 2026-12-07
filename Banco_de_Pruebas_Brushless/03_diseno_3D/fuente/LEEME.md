# Fuentes de los modelos 3D

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

| Archivo | Qué hace |
|---|---|
| `banco_cad.py` | Modelo paramétrico del diseño v3 en CadQuery (cambia `P[...]` para modificar medidas) |
| `export.py` | Exporta las piezas v3 a `../stl/` y `../step/` |
| `interf2.py` | Revisa choques entre piezas v3 y zonas libres de las celdas |
| `sw_prototipo.py` | Genera en SolidWorks 2026 el prototipo conceptual v4 (`../solidworks_v4_prototipo/`) |

`banco_cad.py`, `export.py` e `interf2.py` necesitan CadQuery, que no está instalado en esta PC, y `export.py` todavía apunta a rutas de otra máquina (`/mnt/user-data/...`). `sw_prototipo.py` necesita SolidWorks y `pywin32`.

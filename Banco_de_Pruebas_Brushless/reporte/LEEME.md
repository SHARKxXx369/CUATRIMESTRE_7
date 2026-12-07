# Reporte de estadías

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

| Archivo | Uso |
|---|---|
| `reporte_estadias.tex` | Documento principal: portada, introducción, instrumentación, conclusiones y las secciones generadas |
| `generar_reporte.py` | Convierte los LEEME de todas las carpetas a LaTeX y compila el PDF |
| `secciones/` | Secciones `.tex` generadas; no se editan a mano |
| `logo_unaq.png` | Logo de la portada |
| `reporte_estadias.pdf` | Reporte compilado |
| `reporte_estadias.log` | Registro de la última compilación |

Cada vez que cambies un `.md`:
```
python reporte/generar_reporte.py --pdf
```
Requiere `pdflatex` (MiKTeX).

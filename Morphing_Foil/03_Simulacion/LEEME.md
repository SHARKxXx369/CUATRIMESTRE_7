# 03_Simulacion: XFOIL y dimensionamiento

| Archivo | Contenido |
|---|---|
| `morph_xfoil.py` | Genera el S3021 con borde de fuga morfante (forma cuadrática) y con flap de bisagra, para δ de −10° a +15°, y corre XFOIL a Re de 70 000, 100 000 y 130 000 (Ncrit = 9). Guarda las polares y la distribución de Cp a α = 2° y 6°, solo si la solución convergió. Opción `--xs` para el inicio de la zona morfante |
| `analisis_diseno.py` | Momentos de bisagra (integrando el Cp), par del servo, radios de carrete, torsión del tubo, tensión y estiramiento del tendón, alabeo (teoría de franjas), flaps y crucero. Escribe `resultados/tablas.md`, `resultados/analisis.json` y las figuras en `../02_Concepto/img/` |
| `bin/xfoil.exe` | XFOIL 6.99 para Windows (M. Drela, MIT, GPL), de https://web.mit.edu/drela/Public/web/xfoil/ |
| `resultados/` | 108 polares en CSV, tablas y JSON; `_xfoil/` guarda los archivos intermedios de XFOIL |

Tiempo de cálculo: unos 20 s por cada valor de `--xs` (las corridas son en paralelo).

**Limitaciones:**
- análisis 2D, sin efectos de punta;
- la forma real de la espina se supone cuadrática y hay que validarla en el banco;
- XFOIL a Re ≈ 100 000 es sensible al criterio de transición (Ncrit);
- el C_D puede quedar por debajo del real a C_L medio y alto (Dhileep et al., 2022, con otro perfil y Reynolds); falta contrastarlo.

**Pendiente para el [metamodelo](../02_Concepto/04_metamodelo.md):** pasar δ, Re y Ncrit como argumentos y guardar una tabla con una fila por caso.

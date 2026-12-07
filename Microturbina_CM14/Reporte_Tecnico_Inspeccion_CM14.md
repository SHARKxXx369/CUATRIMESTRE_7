<img src="../Estadías/recursos/logo_unaq.png" alt="UNAQ" height="56">

# UNIVERSIDAD AERONÁUTICA EN QUERÉTARO

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

**Dirección de Carrera – Técnico Superior Universitario en Programación y Sistemas de Aeronaves**

---

## REPORTE TÉCNICO DE LABORATORIO E INSPECCIÓN DE CONSOLA Y MOTOR
**Proyecto:** Evaluación, Diagnóstico Eléctrico y Revisión Operativa del Motor Armfield CM14 ("Microturbina")  
**Equipo:** Módulo de prueba de turbina de gas Armfield CM14  
**Número de Serie / Inventario:** `024930-001`  
**Asignatura / Contexto:** Trabajo de Estadías TSU en Programación y Sistemas de Aeronaves  
**Responsable en la empresa (superior directo):** Dr. Antonio de Jesús Flores Moreno  
**Asesora académica de estadías:** Dra. Angélica María Benítez Castro  
**Lugar de Realización:** Laboratorio de Máquinas Calientes y Laboratorio de Aerodinámica (Taller de Estadías) – UNAQ  
**Fecha de Emisión:** Noviembre de 2026  
**Referencia con el fabricante:** Ticket Armfield Limited No. `14310`  

---

### DATOS DE LOS INTEGRANTES
| Nombre Completo | Programa Educativo |
| :--- | :--- |
| **César Alejandro Duarte Sánchez** | TSU en Programación y Sistemas de Aeronaves |
| **Alejandro Flores López** | TSU en Programación y Sistemas de Aeronaves |
| **Ruben Torres** | TSU en Programación y Sistemas de Aeronaves |

---

## 1. RESUMEN EJECUTIVO

El presente documento detalla las actividades de revisión, inspección física, evaluación de software y diagnóstico de fallas eléctricas realizadas sobre el módulo de prueba de turbina de gas Armfield CM14 (N/S: `024930-001`). Esta intervención forma parte del trabajo de estadías del programa de TSU en Programación y Sistemas de Aeronaves, bajo la supervisión del Dr. Antonio de Jesús Flores Moreno.

A partir de la notificación previa de que el equipo se encontraba "casi listo para operar" (a pesar de contar con un historial de mantenimientos no documentados por personal ajeno), se procedió a la instalación del software oficial *CM14 Gas Turbine Engine*. Para lograr la comunicación, fue indispensable descargar un controlador específico y habilitar parámetros de compatibilidad de controladores en la BIOS/UEFI del equipo de cómputo de prueba.

Durante las pruebas iniciales, el conjunto mecánico y las placas de circuito impreso (PCB) mostraron un excelente estado visual, sin evidencia de quemaduras, sulfatación o degradación por sobrecalentamiento. Sin embargo, ante la presencia de lecturas erráticas en la celda de carga y la imposibilidad de iniciar la secuencia de arranque, se realizó un diagnóstico exhaustivo en la consola de control.

El diagnóstico eléctrico aisló un cortocircuito en la línea principal. Se evaluó una fuente simétrica secundaria ($\pm 12\text{ V}$) que operaba correctamente, mientras que la fuente principal de $0\text{ a }12\text{ V}$ presentaba una caída severa de tensión ($1.5\text{ V} - 2.5\text{ V}$). Aunque el capacitor electrolítico de $10{,}000\ \mu\text{F} / 35\text{ V}$ provocaba un transitorio de cortocircuito en $t=0$ por la falta de un circuito de precarga (*Soft-Start*), el fallo definitivo reapareció al conectar las líneas *Power* y *Signal* de la Unidad de Control Electrónico (ECU). 

Partiendo del criterio OEM de Armfield, se concluye que este fallo de potencia es el resultado de intervenciones de mantenimiento anteriores no documentadas ("manipulación ajena"). Debido a restricciones físicas de diseño (tornillos ocultos de fábrica y caja concentradora sellada), se determinó suspender la intervención interna para salvaguardar la integridad estructural de los módulos.

Posteriormente se levantó un reporte de falla directamente con el fabricante (Armfield Limited, ticket `14310`). Armfield confirmó que **la ECU no se suministra como unidad individual**: el fabricante del motor (AMT) exige la devolución de la turbina completa con su interfaz para investigarla y programar la ECU de acuerdo con el motor. El costo máximo estimado del *overhaul* es de **£5,900 + flete**, con un tiempo de servicio de **8 a 9 semanas** a partir de la recepción en las instalaciones de Armfield.

---

## 2. ANTECEDENTES Y CONTEXTO OPERATIVO

### 2.1. Estado General del Equipo
El banco Armfield CM14 ha sido sujeto a intervenciones previas de mantenimiento por personal y periodos no registrados en la bitácora oficial del laboratorio. Durante la inspección visual inicial en el **Laboratorio de Máquinas Calientes**, **el conjunto mecánico del motor y las placas de circuito impreso (PCB) visibles presentaron un estado general óptimo**, libres de suciedad, corrosión o marcas térmicas. Posteriormente, el equipo fue trasladado al **Laboratorio de Aerodinámica**, espacio que funge como taller para los proyectos de estadías.

### 2.2. Objetivos de la Inspección
1. Validar la conectividad y recepción de datos con la interfaz oficial *CM14 Gas Turbine Engine*.
2. Ejecutar la secuencia de arranque del motor bajo listas de verificación de seguridad.
3. Diagnosticar causas raíz del fallo de arranque y lecturas anómalas en sensores.
4. Aislar fallas eléctricas en la consola de control, ECU y arneses de interconexión.
5. Determinar la factibilidad técnica y reparabilidad del sistema a nivel componente.

---

## 3. PROCEDIMIENTO Y METODOLOGÍA DE PRUEBAS

### 3.1. Normas de Seguridad y Protocolos en Laboratorio
Previo a cualquier manipulación en la consola destapada o en el arnés de sensores, se establecieron estrictas medidas de seguridad industrial y eléctrica:
* **Verificación de Ausencia de Tensión:** Desconexión de la línea principal de $127\text{ V AC}$ antes de manipular conectores internos, verificada con multímetro digital.
* **Descarga Segura:** Confirmación de descarga de capacitores electrolíticos de alta capacidad antes de su manipulación manual.
* **Uso de EPP:** Uso de equipo de protección personal durante las pruebas de energización con el chasis expuesto en el banco de trabajo.

### 3.2. Secuencia Metodológica

#### 3.2.1. Interfaz de Software y Configuración de TI
* **Configuración de Comunicación USB:** Para establecer la comunicación de telemetría entre la consola y la PC, se identificó que el sistema requiere la descarga de un controlador (driver) especial de comunicación USB.
* **Ajuste en BIOS/UEFI:** Fue necesario acceder a la configuración de la **BIOS/UEFI** de la computadora para habilitar la compatibilidad de controladores no firmados / heredados, logrando el enlace de datos con la interfaz de Armfield.
* **Sensores de Temperatura:** Los **Termopares ($T_1 - T_5$)** registraron valores térmicos estables y coherentes con la temperatura ambiente.
* **Celda de Carga / Empuje ($F$):** Presentó lecturas anómalas e inestables en pantalla, sugiriendo una falla en el cableado o la necesidad de una recalibración profunda del puente de Wheatstone.

#### 3.2.2. Inspección Mecánica
* Se identificó un desgaste mecánico relevante: un **O-ring degradado (medidas verificadas: $9.5\text{ cm}$ de diámetro externo y $3\text{ mm}$ de grosor/sección transversal)** ubicado en la toma de aire (*inlet*). Su función es sujetar el anillo instrumentado con la toma de presión estática de entrada; su desgaste compromete la estanqueidad y lectura del sensor.

#### 3.2.3. Intento de Puesta en Marcha
Se ejecutó la lista de verificación de arranque estándar mediante el software, resultando inerte. No se registró activación de la marcha eléctrica ni del sistema de suministro de combustible.

#### 3.2.4. Diagnóstico Eléctrico Interno de Consola
Al retirar la tapa protectora de la consola energizada a $127\text{ V AC}$, se evaluaron los módulos de potencia:
1. **Fuente Simétrica Secundaria:** Se midieron las terminales de $-12\text{ V}$, $\text{COM}$ y $+12\text{ V}$. Los voltajes resultaron nominales y el circuito operaba en perfecto estado.
2. **Fuente Principal ($0-12\text{ V}$):** Presentó parpadeo constante en su LED indicador y el ventilador interno se mantenía inactivo. Las mediciones con multímetro mostraron caídas de tensión entre $1.5\text{ V}$ y $2.5\text{ V}$, confirmando que la fuente entraba en modo de autoprotección por sobrecorriente.

#### 3.2.5. Análisis de Transitorios y Aislamiento de la ECU
* Se aisló un capacitor de $10{,}000\ \mu\text{F} / 35\text{ V}$ conectado directamente a la salida de $0-12\text{ V}$. Debido a su comportamiento analítico ($R \approx 0\ \Omega$ en $t=0$), este componente absorbe una corriente pico (*inrush current*) masiva.
* Al desconectarlo, la fuente logró encender. Las pruebas individuales al capacitor confirmaron que se encuentra en correcto estado operativo.
* Se reconectaron progresivamente los periféricos (5 termopares, sensores de presión, USB, Data Terminal) **sin** el capacitor. El cortocircuito reapareció de forma inmediata al insertar las líneas de energía (**Power**) o de señal (**Signal**) provenientes de la ECU.

#### 3.2.6. Criterio de Paro Técnico
La carcasa de la ECU cuenta con tornillos ocultos de fábrica y la caja concentradora de señales está sellada. Ante el riesgo de destrucción mecánica del chasis o daño irreversible de componentes SMD, se determinó suspender la intervención invasiva.

---

## 4. TABLA DE RESULTADOS Y HALLAZGOS DIAGNOSTICADOS

| Módulo / Componente | Estado Operativo | Diagnóstico / Hallazgo Técnico | Acción Ejecutada / Estado Final |
| :--- | :---: | :--- | :--- |
| **Estructura y PCBs** | **Óptimo** | Inspección visual limpia, libre de suciedad, corrosión o sobrecalentamiento. | Validado sin observaciones. |
| **Comunicación PC** | **Operativo** | Requiere driver especial y ajuste de compatibilidad en BIOS/UEFI. | Enlace de datos USB exitoso. |
| **O-Ring del *Inlet*** | **Desgastado** | No sujeta la toma de presión. Medidas: D.E. $9.5\text{ cm} \times 3\text{ mm}$ de grosor. | Requiere reemplazo mecánico. |
| **Termopares ($T_1 - T_5$)** | **Correcto** | Lecturas estables en software dentro del rango ambiente. | Validados. |
| **Celda de Carga** | **Anómalo** | Lecturas erráticas e inestables en el dashboard del software. | Requiere calibración / revisión de puente. |
| **Fuente Simétrica** | **Correcto** | Entrega voltajes de $-12\text{ V}$, $\text{COM}$ y $+12\text{ V}$ estables. | Validada. |
| **Fuente Consola ($0-12\text{ V}$)** | **Protegida** | Caída a $1.5\text{ V} - 2.5\text{ V}$ por corto franco en la ECU. | Operativa sin carga de la ECU. |
| **Capacitor $10{,}000\ \mu\text{F}$** | **Funcional** | Comportamiento transitorio esperado en $t=0$. Topología alterada sin precarga. | Desconectado temporalmente. |
| **Líneas *Power / Signal*** | **Defectuosas** | Provocan cortocircuito franco en los semiconductores de la ECU. | Causantes del fallo aisladas. |

---

## 5. ANÁLISIS TÉCNICO Y CAUSA RAÍZ

### 5.1. Arquitectura de Distribución Eléctrica Diagnosticada

```text
[Red 127 V AC] ──> [Fuente Principal (0-12 V DC)] ──> [Línea POWER] ──> [ECU Motor CM14] (CORTO INTERNO)
                                   │                  [Línea SIGNAL] ─> [Caja Señales] (CORTO INTERNO)
                                   └── (Modificación) ──> [Capacitor 10,000 µF sin resistencia] 
```

### 5.2. Evaluación de Causa Raíz (Criterio OEM vs. Manipulación Previa)

Tomando como base que **Armfield Ltd.** es un fabricante internacional sujeto a estándares ISO de ingeniería, el diseño original de fábrica no incluiría un capacitor de $10{,}000\ \mu\text{F}$ conectado en directo a una fuente regulada sin un circuito de límite de corriente (*Soft-Start*).

Por consiguiente, el origen del fallo se atribuye a **intervenciones de mantenimiento no documentadas realizadas en el pasado por personal ajeno**:
1. **Alteración del Cableado:** Se modificó la tarjeta reguladora original y se conectó el capacitor directamente a la fuente para filtrar la tensión de forma empírica.
2. **Sobretensión o Polaridad Invertida:** Durante dicha intervención ajena, se energizaron erróneamente las líneas de la ECU, quemando sus diodos de protección o reguladores internos.
3. **Pico de Corriente (*Inrush Current*):** La falta de resistencia de precarga sometió a los componentes a picos masivos de corriente en cada encendido, acelerando la falla de la ECU.

### 5.3. Matriz de Viabilidad y Factibilidad de Reparación

| Módulo del Banco | Nivel de Reparabilidad | Justificación Técnica para el Taller de Estadías |
| :--- | :---: | :--- |
| **O-Ring del Inlet** | **Alta (Mecánica)** | Reemplazo directo con junta tórica de $9.5\text{ cm}\text{ D.E.} \times 3\text{ mm}$. |
| **Software y PC** | **Alta (Sistemas)** | Documentación del ajuste de BIOS/UEFI y controladores USB para futuros usuarios. |
| **Consola y Fuentes** | **Alta (Electrónica)** | Corrección de cableado y adición de un limitador de corriente *Soft-Start*. |
| **Celda de Carga** | **Media** | Calibración por software o revisión del cableado del puente de medición. |
| **Tarjeta ECU y Caja** | **Nula (Restringida)** | Ensamble sellado (OEM). La apertura forzosa destruye el chasis y la garantía. Confirmado por Armfield: solo se atiende mediante devolución de la turbina completa. |

---

## 6. SEGUIMIENTO CON EL FABRICANTE (ARMFIELD LIMITED)

### 6.1. Cronología de la Comunicación (Ticket `14310`)

| Fecha (2026) | Remitente | Contenido |
| :--- | :--- | :--- |
| **22 oct** | César A. Duarte Sánchez (UNAQ) | Reporte de falla: corto interno permanente en la ECU / caja concentradora que lleva a la fuente principal a autoprotección. Se solicitó disponibilidad y cotización de una ECU de reemplazo, confirmación de si se admite reparación a nivel componente y tiempo estimado de entrega. |
| **23 oct** | Katrina Clayton (Armfield Support) | Acuse de recibo; el ticket se asigna al especialista técnico John Quirk. |
| **26 oct** | John Quirk (Armfield Support) | La ECU **no se vende por separado**. AMT requiere la turbina completa para investigarla y programar la ECU. Por la antigüedad del equipo (~15 años) recomienda un *overhaul*. La CM14 ya fue retirada del catálogo, aunque se mantiene el soporte posventa. Para continuar se requiere emitir un **Returns Form**. |
| **28 oct** | César A. Duarte Sánchez (UNAQ) | Se solicita emitir el Returns Form para evaluar logística, trámite aduanal y costos con el comité académico, y se pide un rango estimado de costo y tiempo de reparación antes de enviar el equipo desde México. |
| **29 oct** | John Quirk (Armfield Support) | Referencia de costos y tiempos (ver 6.2). |
| **3 nov** | César A. Duarte Sánchez (UNAQ) | Reenvío del hilo a la asesora académica (Dra. Benítez Castro), al responsable (Dr. Flores Moreno) y a los integrantes del equipo. |

### 6.2. Estimación de Costos y Tiempos Proporcionada por Armfield

| Concepto | Valor | Observación |
| :--- | :---: | :--- |
| Caso de referencia AMT (turbina con ECU destruida por manipulación eléctrica) | £3,800 | Inspección completa y reconstrucción por el fabricante. |
| Marcha eléctrica nueva (no incluida en el caso anterior) | £2,062 | Solo si se requiere su sustitución. |
| **Costo máximo potencial recomendado para la unidad UNAQ** | **£5,900 + flete** | Unidad de arranque por propano, con al menos 12–13 años de antigüedad. |
| **Tiempo de servicio** | **8 – 9 semanas** | Contado a partir de la recepción del equipo en Armfield; no incluye traslado ni trámite aduanal. |

### 6.3. Implicaciones para el Proyecto
* **No es posible sustituir solo la ECU.** El fabricante necesita la turbina completa con su interfaz, porque la ECU se programa para el motor específico.
* **Criterio de paro validado.** El fabricante confirma que la ECU no es un módulo que se repare en sitio, lo que respalda la decisión de no abrir el ensamble sellado (sección 3.2.6).
* **Vía directa con Armfield.** La gestión se llevó a cabo directamente con Armfield Limited, por lo que la cotización de una ECU de reemplazo vía representante local ya no aplica.
* **Decisión institucional.** El envío al Reino Unido implica costos de flete, trámite aduanal de exportación e importación temporal, y la ausencia del equipo durante al menos 2 a 3 meses. Debe evaluarlo el comité académico de la UNAQ.

---

## 7. CONCLUSIONES Y RECOMENDACIONES

### 7.1. Conclusiones
* **Falla Crítica Aislada:** La microturbina no arranca debido a un cortocircuito interno permanente en la ECU, lo que fuerza a la fuente principal a entrar en autoprotección ($1.5\text{ V} - 2.5\text{ V}$).
* **Causa Raíz Identificada:** El cortocircuito es consecuencia directa de modificaciones no documentadas en el cableado interno durante mantenimientos ajenos previos.
* **Estado Físico y de Sistemas:** A excepción de la ECU, las PCBs, fuentes secundarias, termopares, estructura mecánica y el enlace de software operan bajo parámetros nominales.
* **Criterio de Ingeniería:** Se tomó la decisión correcta al detener el desensamble frente a módulos sellados de fábrica, salvaguardando el equipo de daños mecánicos irreversibles. El fabricante confirmó posteriormente que la ECU solo se atiende con la devolución de la turbina completa.
* **Ruta de Reparación Definida:** La única vía oficial para restablecer la operación es un *overhaul* realizado por AMT a través de Armfield, con un costo máximo estimado de £5,900 + flete y un tiempo de servicio de 8 a 9 semanas.

### 7.2. Recomendaciones a la Asesora Académica y al Responsable (Siguientes Pasos)
1. **Adquisición de Insumos:** Adquirir un O-ring de $9.5\text{ cm}$ de diámetro externo y $3\text{ mm}$ de grosor en fluoroelastómero (Viton) resistente a temperatura y combustibles.
2. **Restauración de Cableado:** Previo a conectar una ECU nueva o reparada por el proveedor, es indispensable restaurar el diagrama original de la consola o instalar un circuito *Soft-Start*.
3. **Instructivo de TI:** Elaborar una bitácora detallada con los pasos para la instalación de controladores y la configuración de compatibilidad en BIOS/UEFI.
4. **Decisión sobre el Overhaul:** Presentar al comité académico la estimación de Armfield (£5,900 + flete, de 8 a 9 semanas de servicio) para decidir si se envía la turbina completa con su interfaz al fabricante.
5. **Returns Form:** De aprobarse, recibir y completar el Returns Form del ticket `14310` y coordinar con el área correspondiente de la UNAQ el embalaje, el flete internacional y el trámite aduanal de exportación temporal.
6. **Vigencia del Ticket:** Armfield cierra automáticamente los tickets sin respuesta en 7 días; después hay 28 días para reabrirlos. Conviene responder dentro de ese plazo, aunque sea solo para indicar que la decisión está en evaluación.

---

## 8. FIRMAS DE CONFORMIDAD Y RESPONSABILIDAD

_________________________________________  
**César Alejandro Duarte Sánchez**  
TSU en Programación y Sistemas de Aeronaves  

_________________________________________  
**Alejandro Flores López**  
TSU en Programación y Sistemas de Aeronaves  

_________________________________________  
**Ruben Torres**  
TSU en Programación y Sistemas de Aeronaves  

_________________________________________  
**Vo.Bo. Dr. Antonio de Jesús Flores Moreno**  
Responsable en la empresa (superior directo) / Laboratorios – UNAQ  

---

## 9. ANEXOS

### 9.1. Correspondencia con el Fabricante
* **Anexo A:** Hilo de correo *"[Armfield Limited] 14310 Re: Log a Fault or Functionality Query with Your Armfield Hardware Product"* (22 oct – 3 nov 2026), cuyo resumen se presenta en la sección 6.

### 9.2. Registro Fotográfico

* **Figura 9.1:** *Interior de la consola de control mostrando la fuente secundaria de $\pm 12\text{ V}$ y la fuente principal de $0-12\text{ V}$.*  
  `[ Insertar Fotografía del Interior de la Consola ]`

* **Figura 9.2:** *Vista de la ECU sellada detallando los tornillos ocultos de fábrica.*  
  `[ Insertar Fotografía de la ECU y Caja Concentradora ]`

* **Figura 9.3:** *Detalle del O-ring desgastado en el inlet ($9.5\text{ cm} \times 3\text{ mm}$).*  
  `[ Insertar Fotografía del O-ring ]`

---
*Documento preparado para el seguimiento de Estadías Profesionales – Universidad Aeronáutica en Querétaro (UNAQ).*
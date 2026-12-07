# Banco de pruebas de empuje — Guía de uso

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Esta guía explica cómo conectarte al banco y cómo usar su interfaz para medir y grabar ensayos de empuje. No necesitas instalar ningún programa: solo un celular, tablet o computadora con Wi-Fi y un navegador (Chrome, Edge, Firefox o Safari).

> Si necesitas modificar o cargar el firmware, consulta [CODIGO.md](CODIGO.md).

---

## 1. Cómo funciona, en pocas palabras

- El banco tiene **3 celdas de carga** (C1, C2 y C3). El **empuje** es la suma de las tres, convertida a Newtons.
- La placa (ESP32-S3) **crea su propia red Wi-Fi**. No necesita router ni internet.
- Los ensayos se graban **dentro de la placa**. Aunque se cierre el navegador o se caiga el Wi-Fi, la grabación continúa. Al terminar, descargas el archivo CSV.

---

## 2. Antes de empezar

1. Revisa que las 3 celdas estén conectadas y que **no haya carga sobre ellas**. Esto incluye no empujar el motor ni apoyarse en la estructura.
2. Alimenta la placa: por USB o con la fuente del banco.
3. Espera unos **5 segundos**. Al encender, la placa **se tara sola**, es decir, toma como cero lo que esté midiendo en ese momento.

> ⚠️ Si la enciendes con algo encima, ese peso quedará como "cero". Si pasa, quita la carga y pulsa **Tarar las 3 celdas**.

---

## 3. Conectarse

| Dato | Valor |
|---|---|
| Red Wi-Fi | **BANCO_EMPUJE** |
| Contraseña | **CAMBIA_ESTA_CLAVE** |
| Dirección en el navegador | **http://192.168.4.1** |

1. En tu dispositivo abre la configuración de **Wi-Fi** y elige la red **BANCO_EMPUJE**.
2. Escribe la contraseña.
3. El dispositivo avisará **"Sin conexión a internet"**. Es normal, porque la red del banco no tiene internet:
   - **Windows:** acepta seguir conectado.
   - **Android:** si pregunta, elige *"Mantener conexión"* o *"Usar esta red de todos modos"*. Si la página no carga, **desactiva los datos móviles** mientras usas el banco.
   - **iPhone:** si aparece una ventana de inicio de sesión, ciérrala con *"Cancelar"* → *"Usar sin internet"*.
4. Abre el navegador y escribe **`http://192.168.4.1`** en la barra de direcciones, no en el buscador. Escribe `http://` completo.

Pueden conectarse hasta **4 dispositivos** a la vez, y todos ven las mismas lecturas.

---

## 4. La interfaz

Arriba a la derecha hay un indicador de estado:

| Indicador | Significado |
|---|---|
| 🟢 **Conectado** | Todo bien. |
| 🔴 **● Grabando** | Hay un ensayo grabándose. |
| 🔴 **Sin conexión** | El navegador dejó de recibir datos. Revisa que sigas en la red BANCO_EMPUJE. Si había un ensayo, **sigue grabando** en la placa. |

La página tiene cinco secciones.

### 4.1 Lectura en vivo

- **Número grande:** empuje total en **Newtons (N)**.
- **Total:** la suma de las 3 celdas en **kg**.
- **Hz:** cuántas lecturas por segundo está entregando el banco. Lo normal es **~10 Hz**, o **~80 Hz** si los módulos están configurados en modo rápido.
- **Gráfica:** el empuje de los últimos 30 segundos.
- **C1, C2, C3:** la lectura de cada celda en kg, con un punto de color:
  - 🟢 verde: la celda responde.
  - 🔴 rojo: la celda **no está enviando datos**. Revisa su cable.

### 4.2 Ensayo

- **Nombre (opcional):** una etiqueta para identificar el archivo, por ejemplo `34x12_PULL` o `helice_nueva_50pct`. Usa letras, números, `-` o `_`; los espacios se convierten en `_` y otros signos se ignoran.
- **Iniciar:** empieza a grabar. Debajo verás el archivo, el tiempo y las muestras guardadas.
- **Detener:** termina la grabación y muestra un resumen en *Eventos*.

### 4.3 Tara y calibración

- **Tarar las 3 celdas:** pone en cero las tres. Úsalo **siempre sin carga** antes de cada ensayo.
- **Tarar** (en cada celda): pone en cero solo esa celda.
- **Calibrar:** ver la [sección 6](#6-calibrar-una-celda). Debajo de cada celda se muestra su *factor* actual.

### 4.4 Ensayos guardados

- La barra muestra cuánta **memoria** de la placa está ocupada.
- La lista muestra los archivos, del más reciente al más antiguo:
  - **Descargar:** guarda el CSV en tu dispositivo, normalmente en la carpeta *Descargas*.
  - **Borrar:** lo elimina de la placa. Pide confirmación y **no se puede deshacer**.

### 4.5 Eventos

Un historial de lo que ha pasado: confirmaciones en verde y errores o avisos en rojo. Si algo no funciona, **mira aquí primero**.

---

## 5. Hacer un ensayo paso a paso

1. Conéctate (sección 3) y comprueba que **C1, C2 y C3 tengan punto verde**.
2. Sin carga ni motor encendido, pulsa **Tarar las 3 celdas**. Las lecturas deben quedar cerca de **0.000**.
3. (Opcional) Escribe un **nombre** para el ensayo.
4. Pulsa **Iniciar** y confirma que el indicador cambie a **● Grabando**.
5. Realiza la prueba: arranca el motor y sigue el procedimiento del banco (ver *01_Documentacion/PROCEDIMIENTO DE ARRANQUE Y PARO DE MOTOR MANUAL*).
6. Al terminar, pulsa **Detener**. En *Eventos* aparecerá un resumen como:
   `Ensayo detenido: E004_34x12_PULL.csv, 1523 muestras en 152.3 s. Sin cortes detectados.`
7. En **Ensayos guardados**, pulsa **Descargar** en tu archivo.
8. Copia el CSV a la carpeta del proyecto: `04_Datos/Celdas_de_carga/`.

> 💡 Mientras graba, puedes cerrar el navegador o alejarte: la placa sigue grabando sola. Al volver a abrir `http://192.168.4.1` verás el ensayo en curso.

---

## 6. Calibrar una celda

Calibra cuando instales una celda nueva, cambies el cableado o notes que las lecturas no coinciden con un peso conocido. La calibración se **guarda en la placa** y no se pierde al apagarla.

Necesitas un **peso conocido**: una pesa patrón o un objeto pesado en una báscula confiable. Cuanto más cerca del rango de trabajo, mejor; por ejemplo, 1 a 5 kg.

1. Deja la celda **sin carga** y pulsa su botón **Tarar**.
2. Coloca el peso conocido sobre esa celda, en la misma dirección en que actúa el empuje.
3. Escribe el peso **en kg** en el recuadro de esa celda. Usa punto decimal, por ejemplo `2.500`.
4. Pulsa **Calibrar** y confirma.
5. En *Eventos* aparecerá `C1 calibrada con 2.500 kg. Nuevo factor: …`.
6. Comprueba que ahora la celda marque el peso colocado.
7. Retira el peso y repite con las otras celdas si hace falta.

> Si aparece *"casi no cambió su lectura"*, el peso no se detectó. Revisa que esté sobre la celda correcta y que la hayas tarado sin carga antes.

---

## 7. El archivo CSV

Se abre directamente en Excel, MATLAB, Python, etc.

| Columna | Unidad | Significado |
|---|---|---|
| `Tiempo_ms` | ms | Tiempo desde que se pulsó *Iniciar* |
| `C1_kg`, `C2_kg`, `C3_kg` | kg | Lectura de cada celda |
| `Total_kg` | kg | Suma de las 3 celdas |
| `Empuje_N` | N | Total × 9.80665 |

Ejemplo:

```
Tiempo_ms,C1_kg,C2_kg,C3_kg,Total_kg,Empuje_N
0,0.012,-0.004,0.021,0.029,0.28
100,0.015,-0.002,0.019,0.032,0.31
```

Los archivos se llaman `E001.csv`, `E002_nombre.csv`, etc. El número aumenta solo y **nunca se sobrescribe un ensayo anterior**.

> En Excel con configuración regional en español, si todo aparece en una sola columna: *Datos → Texto en columnas → Delimitado → Coma*.

---

## 8. Memoria de la placa

La placa guarda aproximadamente **1.8 horas** de ensayos a 10 Hz, o unos **14 minutos** a 80 Hz.

- **Descarga y borra** los ensayos viejos con regularidad.
- Si la memoria se llena durante un ensayo, la grabación **se detiene sola** y avisa en *Eventos*. Lo grabado hasta ese momento **queda guardado**.

---

## 9. Problemas comunes

| Síntoma | Qué hacer |
|---|---|
| No aparece la red **BANCO_EMPUJE** | Revisa que la placa esté alimentada. Espera 10 s. Desconecta y vuelve a conectar la alimentación. |
| Conectado al Wi-Fi pero la página no carga | Escribe `http://192.168.4.1` completo. Desactiva los datos móviles. Confirma que sigues en BANCO_EMPUJE: algunos teléfonos cambian solos a otra red con internet. |
| Indicador **Sin conexión** | Te alejaste o el teléfono cambió de red. Reconéctate; si había un ensayo, sigue grabando. |
| Punto 🔴 en una celda | Esa celda no envía datos: revisa su conector y cables (VCC, GND, DT, SCK). |
| Lecturas que no regresan a 0 sin carga | Pulsa **Tarar**. Si siguen variando mucho, revisa la sujeción mecánica de la celda. |
| Lectura negativa al empujar | Normal si la celda está montada al revés: el empuje se calcula con la suma, así que **calibra** esa celda en la dirección del empuje. |
| "Ya hay un ensayo en curso" | Otro dispositivo inició un ensayo. Detenlo cuando termine. |
| "No se puede descargar el ensayo que se está grabando" | Pulsa **Detener** primero. |
| "Memoria flash llena" | Descarga y borra ensayos viejos. |
| Hz muy bajo (menos de 5) | Alguna celda está desconectada y la placa la espera; revisa los puntos rojos. |
| Los valores no tienen sentido después de cambiar celdas | Calibra las celdas de nuevo (sección 6). |

Si nada funciona, **desconecta y vuelve a conectar la alimentación**. Los ensayos grabados y la calibración no se pierden; solo recuerda que al encender se tara sola, así que hazlo **sin carga**.

---

## 10. Conexión de las celdas (referencia)

Cada módulo HX711 tiene 4 pines hacia la placa:

| HX711 | C1 | C2 | C3 |
|---|---|---|---|
| VCC | 3V3 | 3V3 | 3V3 |
| GND | GND | GND | GND |
| SCK | GPIO4 | GPIO6 | GPIO15 |
| DT | GPIO5 | GPIO7 | GPIO16 |

Y cada celda de carga se conecta a su HX711: **E+** rojo, **E−** negro, **A−** blanco, **A+** verde. Los colores pueden variar según el fabricante; consulta la hoja de datos de la celda.

> Si tu PCB usa otros pines, se ajustan en el firmware. Ver [CODIGO.md §6](CODIGO.md#6-pines-y-pcb).

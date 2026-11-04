#include "HX711.h"

// ✓ Nombres sin conflicto con la librería HX711/ESP32
const int HX711_SCK = 1; 
const int HX711_DOUT1 = 2; 
const int HX711_DOUT2 = 42; 
const int HX711_DOUT3 = 41; 

HX711 scale1, scale2, scale3;

float factor1 = 1.0, factor2 = 1.0, factor3 = 1.0;
bool streaming = false;
unsigned long startTime = 0;

void setup() {
  Serial.begin(115200);
  delay(2000);

  scale1.begin(HX711_DOUT1, HX711_SCK);
  scale2.begin(HX711_DOUT2, HX711_SCK);
  scale3.begin(HX711_DOUT3, HX711_SCK);

  mostrarMenu();
}

void loop() {
  // Manejo del menú por puerto serie
  if (Serial.available() > 0) {
    char cmd = Serial.read();
    
    if (!streaming) {
      switch (cmd) {
        case '0': mostrarMenu(); break;
        case '1': tararCeldas(); break;
        case '2': calibrarCelda(scale1, factor1, "Celda 1"); break;
        case '3': calibrarCelda(scale2, factor2, "Celda 2"); break;
        case '4': calibrarCelda(scale3, factor3, "Celda 3"); break;
        case '5': iniciarTelemetria(); break;
      }
    } else {
      if (cmd == '6') {
        streaming = false;
        Serial.println("\n[Telemetría detenida]");
        mostrarMenu();
      }
    }
  }

  // Rutina de envío de datos (Stream CSV)
  if (streaming) {
    if (scale1.is_ready() && scale2.is_ready() && scale3.is_ready()) {
      float w1 = scale1.get_units(1);
      float w2 = scale2.get_units(1);
      float w3 = scale3.get_units(1);
      float total_kg = w1 + w2 + w3;
      float total_N = total_kg * 9.80665;
      
      unsigned long currentTime = millis() - startTime;

      // Formato CSV estricto para que Python lo lea sin errores
      Serial.print(currentTime); Serial.print(",");
      Serial.print(w1, 3); Serial.print(",");
      Serial.print(w2, 3); Serial.print(",");
      Serial.print(w3, 3); Serial.print(",");
      Serial.print(total_kg, 3); Serial.print(",");
      Serial.println(total_N, 2);
    }
    delay(50); // Muestreo a ~20 Hz. Ajusta según necesites.
  }
}

void mostrarMenu() {
  Serial.println("\n=== PANEL DE CONTROL DE EMPUJE ===");
  Serial.println("[0] Ver este menú");
  Serial.println("[1] Tarar las 3 celdas (Establecer Cero)");
  Serial.println("[2] Calibrar Celda 1 (Individual)");
  Serial.println("[3] Calibrar Celda 2 (Individual)");
  Serial.println("[4] Calibrar Celda 3 (Individual)");
  Serial.println("[5] INICIAR ADQUISICIÓN DE DATOS (CSV)");
  Serial.println("[6] Detener telemetría");
  Serial.println("==================================");
  Serial.println("Envía un número para seleccionar:");
}

void tararCeldas() {
  Serial.println("\nTarando celdas... Asegúrate de que no haya carga.");
  scale1.set_scale(); 
  scale2.set_scale(); 
  scale3.set_scale();
  scale1.tare(); 
  scale2.tare(); 
  scale3.tare();
  Serial.println(">> Cero establecido en las 3 celdas <<\n");
  delay(500);
  mostrarMenu();
}

void calibrarCelda(HX711 &escala, float &factor, String nombre) {
  Serial.print("\n--- Calibrando "); Serial.print(nombre); Serial.println(" ---");
  Serial.println("Coloca el peso conocido SOLO sobre esta celda.");
  Serial.println("Escribe el peso exacto en kg y presiona ENTER:");
  
  // Timeout de 30 segundos para ingresar el peso
  unsigned long timeoutStart = millis();
  const unsigned long TIMEOUT_MS = 30000;
  
  while (Serial.available() == 0) {
    if (millis() - timeoutStart > TIMEOUT_MS) {
      Serial.println("\n[TIMEOUT] No se recibió entrada en 30s. Cancelando calibración.");
      delay(1000);
      mostrarMenu();
      return;
    }
    delay(10);
  }
  
  float pesoConocido = Serial.parseFloat();
  while (Serial.available()) Serial.read(); // Limpiar buffer

  if (pesoConocido > 0) {
    Serial.println("Adquiriendo datos de la celda (15 muestras)...");
    long raw = escala.get_value(15);
    factor = (float)raw / pesoConocido;
    escala.set_scale(factor);
    Serial.print(">> Factor calculado para "); Serial.print(nombre); Serial.print(": ");
    Serial.println(factor, 2);
  } else {
    Serial.println("Peso inválido (≤0). Cancelando calibración.");
  }
  
  delay(1000);
  mostrarMenu();
}

void iniciarTelemetria() {
  Serial.println("\nIniciando flujo de datos...");
  delay(1000);
  Serial.println("TIEMPO_MS,C1_KG,C2_KG,C3_KG,TOTAL_KG,EMPUJE_N");
  startTime = millis();
  streaming = true;
}

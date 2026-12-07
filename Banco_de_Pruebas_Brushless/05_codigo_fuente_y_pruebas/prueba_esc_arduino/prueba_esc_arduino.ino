/*
  PRUEBA DEL ESC CON ARDUINO UNO / NANO (señal de 5 V)
  Sirve para saber si el ESC y el motor funcionan sin el ESP32.
  Si con este programa el motor gira y con el ESP32 no, el problema es el
  nivel de 3.3 V de la señal del ESP32.

  SIN HÉLICE.
  Conexiones:
    Pin 9 del Arduino  -> cable de señal del ESC
    GND del Arduino    -> cable GND (café/negro) del ESC
    Cable rojo del ESC -> SIN CONECTAR
    Arduino alimentado por USB.

  Uso:
    1. Carga el programa y abre el Monitor Serie a 115200.
    2. Con el Arduino ya encendido, conecta la batería del ESC.
    3. Escucha los tonos y escribe en el Monitor Serie cualquier tecla + Enter
       para empezar la secuencia. Escribe 'x' + Enter en cualquier momento para parar.
*/
#include <Servo.h>

Servo esc;
const int PIN_ESC = 9;
const int PASOS_US[] = {1000, 1100, 1150, 1200, 1250, 1300, 1000};
const int N_PASOS = sizeof(PASOS_US) / sizeof(PASOS_US[0]);

bool parar() {
  while (Serial.available()) {
    if (Serial.read() == 'x') {
      esc.writeMicroseconds(1000);
      Serial.println("PARO: pulso en 1000 us.");
      return true;
    }
  }
  return false;
}

void setup() {
  Serial.begin(115200);
  esc.attach(PIN_ESC, 1000, 2000);
  esc.writeMicroseconds(1000);   // mínimo desde el arranque para que el ESC arme
  Serial.println("Pulso en 1000 us. Conecta la bateria del ESC y espera sus tonos.");
  Serial.println("Escribe cualquier tecla + Enter para empezar (x = paro).");
  while (!Serial.available()) {}
  while (Serial.available()) Serial.read();
}

void loop() {
  for (int i = 0; i < N_PASOS; i++) {
    esc.writeMicroseconds(PASOS_US[i]);
    Serial.print("Pulso: ");
    Serial.print(PASOS_US[i]);
    Serial.println(" us (3 s)");
    for (int t = 0; t < 30; t++) {
      if (parar()) { while (true) {} }
      delay(100);
    }
  }
  Serial.println("Secuencia terminada. Pulso en 1000 us. Reinicia el Arduino para repetir.");
  while (true) { if (parar()) {} }
}

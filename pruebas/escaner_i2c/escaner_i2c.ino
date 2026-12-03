/*
 * ESCANER I2C
 * Sirve para saber la direccion de la pantalla LCD (normalmente 0x27 o 0x3F).
 *
 * 1. Conecta la LCD: SDA -> A4, SCL -> A5, VCC -> 5V, GND -> GND
 * 2. Sube este programa
 * 3. Abre el Monitor Serie a 9600 baudios
 * 4. Anota la direccion que aparece y ponla en LCD_DIRECCION
 *    dentro de contador_monedas.ino
 */
#include <Wire.h>

void setup() {
  Wire.begin();
  Serial.begin(9600);
  while (!Serial) {}
  Serial.println(F("\nBuscando dispositivos I2C..."));
}

void loop() {
  byte encontrados = 0;
  for (byte dir = 1; dir < 127; dir++) {
    Wire.beginTransmission(dir);
    if (Wire.endTransmission() == 0) {
      Serial.print(F("  Encontrado en 0x"));
      if (dir < 16) Serial.print('0');
      Serial.println(dir, HEX);
      encontrados++;
    }
  }
  if (encontrados == 0) {
    Serial.println(F("  No se encontro nada. Revisa los cables SDA (A4) y SCL (A5)."));
  } else {
    Serial.println(F("  Listo. Esa es la direccion de tu pantalla."));
  }
  Serial.println();
  delay(4000);
}

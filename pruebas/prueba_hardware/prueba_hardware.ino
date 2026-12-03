/*
 * PRUEBA DE HARDWARE  (usar ANTES del programa principal)
 *
 * Prueba cada pieza por separado:
 *   - La pantalla LCD muestra el estado de todo.
 *   - Cada CLIC del boton arcade prende / apaga el rele (motor del hopper).
 *   - Cada vez que pasa una moneda por el sensor del hopper se cuenta y
 *     se muestra en el Monitor Serie cuanto duro el pulso.
 *
 * Abre el Monitor Serie a 9600 baudios para ver los detalles.
 *
 * QUE MIRAR:
 *   - "Sensor en reposo: ALTO" + las monedas generan BAJADAS  -> deja FLANCO_SENSOR en FALLING
 *   - "Sensor en reposo: BAJO" + las monedas generan SUBIDAS   -> cambia FLANCO_SENSOR a RISING
 *   - Si el rele hace "clic" al reves (prende cuando deberia apagar)
 *     cambia RELE_ACTIVO_BAJO a 0 (aqui y en el programa principal).
 *   - Si por cada moneda cuenta 2 o mas pulsos, sube ANTIRREBOTE_SENSOR_US
 *     en el programa principal.
 */
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define LCD_DIRECCION    0x27   // o 0x3F (usa el escaner I2C si no se ve nada)
#define RELE_ACTIVO_BAJO 1

const byte PIN_SENSOR = 2;
const byte PIN_BOTON  = 4;
const byte PIN_RELE   = 7;

LiquidCrystal_I2C lcd(LCD_DIRECCION, 16, 2);

volatile unsigned long bajadas = 0, subidas = 0;
volatile unsigned long tUltimoCambio = 0, anchoUltimoPulsoUs = 0;

void isrSensor() {
  unsigned long t = micros();
  if (digitalRead(PIN_SENSOR) == LOW) bajadas++;
  else subidas++;
  anchoUltimoPulsoUs = t - tUltimoCambio;
  tUltimoCambio = t;
}

bool rele = false;
bool botonAntes = false;
unsigned long tBoton = 0;
unsigned long clics = 0;

void ponerRele(bool on) {
  rele = on;
  bool nivel = RELE_ACTIVO_BAJO ? !on : on;
  digitalWrite(PIN_RELE, nivel ? HIGH : LOW);
  digitalWrite(LED_BUILTIN, on ? HIGH : LOW);
}

void setup() {
  digitalWrite(PIN_RELE, RELE_ACTIVO_BAJO ? HIGH : LOW);
  pinMode(PIN_RELE, OUTPUT);
  pinMode(LED_BUILTIN, OUTPUT);
  ponerRele(false);
  pinMode(PIN_BOTON, INPUT_PULLUP);
  pinMode(PIN_SENSOR, INPUT_PULLUP);

  Serial.begin(9600);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0); lcd.print(F("PRUEBA HARDWARE"));
  lcd.setCursor(0, 1); lcd.print(F("LCD funciona :)"));

  Serial.println(F("\n=== PRUEBA DE HARDWARE ==="));
  Serial.print(F("Sensor en reposo: "));
  Serial.println(digitalRead(PIN_SENSOR) == HIGH ? F("ALTO") : F("BAJO"));
  Serial.println(F("Clic en el boton = prende/apaga el rele."));
  Serial.println(F("Pase monedas por el sensor (a mano o con el motor)."));

  attachInterrupt(digitalPinToInterrupt(PIN_SENSOR), isrSensor, CHANGE);
  delay(1500);
}

void loop() {
  // --- boton: cada clic cambia el rele
  bool b = (digitalRead(PIN_BOTON) == LOW);
  if (b != botonAntes && millis() - tBoton > 40) {
    tBoton = millis();
    botonAntes = b;
    if (b) {
      clics++;
      ponerRele(!rele);
      Serial.print(F("Boton presionado -> rele "));
      Serial.println(rele ? F("PRENDIDO (motor andando)") : F("APAGADO"));
    }
  }

  // --- sensor: mostrar cambios
  static unsigned long bajadasAntes = 0, subidasAntes = 0;
  noInterrupts();
  unsigned long bj = bajadas, sb = subidas, ancho = anchoUltimoPulsoUs;
  interrupts();
  if (bj != bajadasAntes || sb != subidasAntes) {
    Serial.print(F("Sensor: bajadas="));
    Serial.print(bj);
    Serial.print(F(" subidas="));
    Serial.print(sb);
    Serial.print(F("  ultimo tramo: "));
    Serial.print(ancho / 1000.0, 1);
    Serial.println(F(" ms"));
    bajadasAntes = bj;
    subidasAntes = sb;
  }

  // --- pantalla
  static unsigned long tLcd = 0;
  if (millis() - tLcd > 200) {
    tLcd = millis();
    char l1[17], l2[17];
    snprintf(l1, sizeof(l1), "Sen:%s B%-3lu S%-3lu", digitalRead(PIN_SENSOR) ? "AL" : "BA", bj % 1000, sb % 1000);
    snprintf(l2, sizeof(l2), "Rele:%-3s Btn:%-3lu", rele ? "ON" : "OFF", clics % 1000);
    lcd.setCursor(0, 0); lcd.print(l1);
    lcd.setCursor(0, 1); lcd.print(l2);
  }
}

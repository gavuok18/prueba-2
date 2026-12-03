/*
 * PRUEBA DE HARDWARE  (usar ANTES del programa principal)
 *
 * Prueba cada pieza por separado:
 *   - La pantalla LCD muestra el ultimo boton presionado del teclado.
 *   - El boton OK prende / apaga el rele (motor del hopper).
 *   - PARAR apaga el rele.
 *   - Cada vez que pasa una moneda por el sensor se cuenta, y en el
 *     Monitor Serie se ve cuanto duro el pulso.
 *
 * Abre el Monitor Serie a 9600 baudios para ver los detalles.
 *
 * QUE MIRAR:
 *   - Cada boton debe mostrar SU nombre. Si sale otro, estan cruzados los cables.
 *   - "Sensor en reposo: ALTO" + las monedas generan BAJADAS  -> deja FLANCO_SENSOR en FALLING
 *   - "Sensor en reposo: BAJO" + las monedas generan SUBIDAS   -> cambia FLANCO_SENSOR a RISING
 *   - Si el rele prende cuando deberia apagar, cambia RELE_ACTIVO_BAJO a 0
 *     (aqui y en el programa principal).
 *   - Si por cada moneda cuenta 2 o mas, sube ANTIRREBOTE_SENSOR_US en el programa principal.
 *
 * Primero prueba el rele SIN el motor de 110 V conectado (solo se oye el "clic").
 */
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define LCD_DIRECCION    0x27   // o 0x3F (usa el escaner I2C si no se ve nada)
#define RELE_ACTIVO_BAJO 1

const byte PIN_SENSOR = 2;
const byte PIN_RELE   = 7;

const byte N = 6;
const byte PINES[N] = {3, 4, 5, 6, 8, 9};
const char *const NOMBRES[N] = {"PARAR", "OK", "SUBIR", "BAJAR", "CONTAR", "ENTREGAR"};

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
bool antes[N];
unsigned long tCambio[N];
const char *ultimo = "(ninguno)";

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
  for (byte i = 0; i < N; i++) {
    pinMode(PINES[i], INPUT_PULLUP);
    antes[i] = false;
    tCambio[i] = 0;
  }
  pinMode(PIN_SENSOR, INPUT_PULLUP);

  Serial.begin(9600);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0); lcd.print(F("PRUEBA HARDWARE"));
  lcd.setCursor(0, 1); lcd.print(F("LCD funciona :)"));

  Serial.println(F("\n=== PRUEBA DE HARDWARE ==="));
  Serial.print(F("Sensor en reposo: "));
  Serial.println(digitalRead(PIN_SENSOR) == HIGH ? F("ALTO") : F("BAJO"));
  Serial.println(F("Presione cada boton del teclado. OK prende/apaga el rele, PARAR lo apaga."));
  Serial.println(F("Pase monedas por el sensor (a mano o con el motor)."));

  attachInterrupt(digitalPinToInterrupt(PIN_SENSOR), isrSensor, CHANGE);
  delay(1500);
}

void loop() {
  // --- teclado
  for (byte i = 0; i < N; i++) {
    bool b = (digitalRead(PINES[i]) == LOW);
    if (b != antes[i] && millis() - tCambio[i] > 40) {
      tCambio[i] = millis();
      antes[i] = b;
      if (b) {
        ultimo = NOMBRES[i];
        Serial.print(F("Boton ")); Serial.print(NOMBRES[i]);
        Serial.print(F(" (pin D")); Serial.print(PINES[i]); Serial.println(F(")"));
        if (PINES[i] == 4) ponerRele(!rele);
        if (PINES[i] == 3) ponerRele(false);
        if (PINES[i] == 4 || PINES[i] == 3) {
          Serial.print(F("  rele -> "));
          Serial.println(rele ? F("PRENDIDO (motor andando)") : F("APAGADO"));
        }
      }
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
    snprintf(l1, sizeof(l1), "Btn:%-9s%s", ultimo, rele ? "ON " : "OFF");
    snprintf(l2, sizeof(l2), "Sen:%s B%-3lu S%-3lu", digitalRead(PIN_SENSOR) ? "AL" : "BA", bj % 1000, sb % 1000);
    lcd.setCursor(0, 0); lcd.print(l1);
    lcd.setCursor(0, 1); lcd.print(l2);
  }
}

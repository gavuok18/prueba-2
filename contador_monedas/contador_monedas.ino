/*
 * =====================================================================
 *   CONTADOR Y DISPENSADOR DE MONEDAS  -  Arduino UNO + hopper
 *   Monedas colombianas: $100, $200, $500 y $1000
 * =====================================================================
 *
 *  QUE HACE
 *   1) CONTAR: eliges el tipo de moneda, echas todas las monedas de ese
 *      tipo en el hopper y el hopper las saca una por una mientras el
 *      Arduino las cuenta. Al final muestra cuantas monedas son y cuanta
 *      plata hay. Cada tanda se suma a los TOTALES, que quedan guardados
 *      aunque se desconecte el Arduino.
 *   2) ENTREGAR: eliges el tipo de moneda y el monto (ej. $20.000) y el
 *      hopper entrega exactamente las monedas necesarias
 *      (ej. 40 monedas de $500). Sirve para armar bolsas o rollos.
 *
 *  COMO SE MANEJA (un solo boton, el boton arcade azul)
 *     CLIC corto         = siguiente opcion / sumar
 *     MANTENER 1 segundo = aceptar / iniciar
 *     Con el motor andando, cualquier toque = PARAR
 *
 *  Tambien se maneja desde el computador (Monitor Serie a 9600 baudios).
 *  Escribe ? y Enter para ver los comandos. Ejemplo:  E500 20000
 *
 *  CONEXIONES (ver README.md para el diagrama completo)
 *     LCD I2C  SDA -> A4   SCL -> A5   VCC -> 5V   GND -> GND
 *     Rele     IN  -> D7   VCC -> 5V   GND -> GND
 *     Sensor de monedas del hopper -> D2
 *     Boton arcade -> D4 y GND
 *     (Opcional) Boton SUBIR -> D5 y GND, Boton BAJAR -> D6 y GND
 *     (Opcional) Buzzer -> D8
 *
 *  LIBRERIA NECESARIA: "LiquidCrystal I2C" de Frank de Brabander
 *  (Arduino IDE > Herramientas > Administrar bibliotecas)
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <EEPROM.h>

// =====================================================================
//  CONFIGURACION  (lo que normalmente toca ajustar al probar)
// =====================================================================
#define LCD_DIRECCION      0x27     // si la pantalla no muestra texto prueba 0x3F (usa el escaner I2C)
#define RELE_ACTIVO_BAJO   1        // 1 = el rele se activa con LOW (normal en los modulos azules)
#define FLANCO_SENSOR      FALLING  // FALLING o RISING, segun el sensor del hopper (ver prueba_hardware)
#define SENSOR_PULLUP      1        // 1 = activa la resistencia interna del pin del sensor
#define BOTONES_EXTRA      0        // 0 = solo boton arcade | 1 = tambien botones SUBIR y BAJAR

const unsigned long ESPERA_PRIMERA_MS     = 6000;   // contar: tiempo maximo esperando la primera moneda
const unsigned long FIN_CONTEO_MS         = 3000;   // contar: si no sale moneda en este tiempo, termino
const unsigned long ATASCO_MS             = 4000;   // entregar: sin monedas este tiempo = vacio o atasco
const unsigned long ASENTAR_MS            = 600;    // espera despues de apagar el motor (moneda en camino)
const unsigned long ANTIRREBOTE_SENSOR_US = 25000UL;// ignora pulsos mas seguidos que esto (25 ms)
const unsigned long PULSACION_LARGA_MS    = 900;    // cuanto hay que mantener el boton para "aceptar"
const unsigned long PRUEBA_MOTOR_MAX_MS   = 20000;  // en "Prueba hopper" el motor se apaga solo
const unsigned long MONTO_MAXIMO          = 1000000;// monto maximo a entregar
const unsigned long MONTO_MAX_UN_BOTON    = 200000; // con un solo boton, al pasar de aqui vuelve a $0

// =====================================================================
//  PINES
// =====================================================================
const byte PIN_SENSOR = 2;   // salida de monedas del hopper (interrupcion)
const byte PIN_BOTON  = 4;   // boton arcade
const byte PIN_SUBIR  = 5;   // opcional
const byte PIN_BAJAR  = 6;   // opcional
const byte PIN_RELE   = 7;   // IN del modulo rele (motor del hopper)
const byte PIN_BUZZER = 8;   // opcional

const unsigned int DENOM[4] = {100, 200, 500, 1000};

// =====================================================================
//  TOTALES GUARDADOS EN EEPROM
// =====================================================================
struct Totales {
  uint32_t magia;
  uint32_t monedas[4];
};
const uint32_t MAGIA = 0x4D4F4E31UL;   // "MON1"
Totales tot;

LiquidCrystal_I2C lcd(LCD_DIRECCION, 16, 2);

// =====================================================================
//  SENSOR DE MONEDAS Y MOTOR
// =====================================================================
volatile unsigned long pulsos = 0;          // monedas detectadas
volatile unsigned long objetivoPulsos = 0;  // 0 = sin limite (modo contar)
volatile unsigned long ultimoPulsoUs = 0;
volatile unsigned long ultimoPulsoMs = 0;
volatile bool motorOn = false;

void escribirRele(bool encender) {
  motorOn = encender;
  bool nivel = RELE_ACTIVO_BAJO ? !encender : encender;
  digitalWrite(PIN_RELE, nivel ? HIGH : LOW);
  digitalWrite(LED_BUILTIN, encender ? HIGH : LOW);
}

// Se ejecuta cada vez que pasa una moneda por el sensor
void isrMoneda() {
  unsigned long ahora = micros();
  if (ahora - ultimoPulsoUs < ANTIRREBOTE_SENSOR_US) return;
  ultimoPulsoUs = ahora;
  ultimoPulsoMs = millis();
  pulsos++;
  // En modo entregar se apaga el motor AQUI MISMO al llegar a la cantidad,
  // sin esperar al loop, para que no salgan monedas de mas.
  if (objetivoPulsos > 0 && pulsos >= objetivoPulsos && motorOn) {
    escribirRele(false);
  }
}

unsigned long leerPulsos() {
  noInterrupts();
  unsigned long n = pulsos;
  interrupts();
  return n;
}

unsigned long msSinMonedas() {
  noInterrupts();
  unsigned long t = ultimoPulsoMs;
  interrupts();
  return millis() - t;
}

void reiniciarPulsos(unsigned long objetivo) {
  noInterrupts();
  pulsos = 0;
  objetivoPulsos = objetivo;
  ultimoPulsoMs = millis();
  interrupts();
}

// =====================================================================
//  BOTONES
// =====================================================================
enum Evento : byte { EV_NADA, EV_PRESION, EV_CLIC, EV_LARGO, EV_REPETIR };

struct Boton {
  byte pin;
  bool repetir;        // true = repite mientras se mantiene (SUBIR / BAJAR)
  bool estable;        // estado ya filtrado (true = presionado)
  bool lectura;
  bool largoHecho;
  bool ignorar;        // ignorar hasta que se suelte
  unsigned long tCambio;
  unsigned long tPresion;
  unsigned long tRepeticion;
};

Boton btnOk    = {PIN_BOTON, false, false, false, false, false, 0, 0, 0};
Boton btnSubir = {PIN_SUBIR, true,  false, false, false, false, 0, 0, 0};
Boton btnBajar = {PIN_BAJAR, true,  false, false, false, false, 0, 0, 0};

void iniciarBoton(Boton &b) {
  pinMode(b.pin, INPUT_PULLUP);
  b.lectura = b.estable = (digitalRead(b.pin) == LOW);
  b.ignorar = b.estable;            // si arranco presionado, no hacer nada hasta soltarlo
  b.tCambio = millis();
}

Evento leerBoton(Boton &b) {
  unsigned long ahora = millis();
  bool l = (digitalRead(b.pin) == LOW);
  if (l != b.lectura) { b.lectura = l; b.tCambio = ahora; }
  if (ahora - b.tCambio < 30) return EV_NADA;               // antirrebote

  if (l != b.estable) {
    b.estable = l;
    if (l) {                                                  // se acaba de presionar
      b.tPresion = b.tRepeticion = ahora;
      b.largoHecho = false;
      return b.repetir ? EV_CLIC : EV_PRESION;
    }
    if (b.ignorar) { b.ignorar = false; return EV_NADA; }     // se acaba de soltar
    if (!b.repetir && !b.largoHecho) return EV_CLIC;
    return EV_NADA;
  }

  if (b.estable && !b.ignorar) {
    if (b.repetir) {
      if (ahora - b.tPresion >= 500 && ahora - b.tRepeticion >= 150) {
        b.tRepeticion = ahora;
        return EV_REPETIR;
      }
    } else if (!b.largoHecho && ahora - b.tPresion >= PULSACION_LARGA_MS) {
      b.largoHecho = true;
      return EV_LARGO;
    }
  }
  return EV_NADA;
}

void ignorarHastaSoltar(Boton &b) {
  if (b.estable) b.ignorar = true;
}

// =====================================================================
//  ESTADOS
// =====================================================================
enum Estado : byte {
  E_MENU, E_MONEDA, E_MONTO, E_LISTO, E_CONTANDO, E_ENTREGANDO,
  E_ASENTANDO, E_RES_CONTEO, E_RES_ENTREGA, E_TOTALES, E_PRUEBA, E_BORRAR
};
enum Modo : byte { M_CONTAR, M_ENTREGAR };
enum Accion : byte { A_NADA, A_SIG, A_ANT, A_OK, A_ATRAS };

const byte N_MENU = 5;
const char *const MENU_TXT[N_MENU] = {
  "1.Contar monedas", "2.Entregar monto", "3.Ver totales", "4.Prueba hopper", "5.Borrar totales"
};

Estado estado = E_MENU;
Modo modo = M_CONTAR;
byte opMenu = 0;
byte idxMon = 2;                 // 0..3 = $100..$1000, 4 = "Volver"  (empieza en $500)
unsigned long monto = 0;         // pesos a entregar
unsigned long objetivo = 0;      // monedas a entregar
unsigned long contadas = 0;      // resultado de la ultima operacion
unsigned long tEstado = 0;
unsigned long tMotorPrueba = 0;
unsigned long ultimoReportado = 0;
byte idxTot = 0;
bool cancelado = false;

char msg1[17], msg2[17];
unsigned long msgHasta = 0;

void irA(Estado e) {
  estado = e;
  tEstado = millis();
}

bool motorTrabajando() {
  return estado == E_CONTANDO || estado == E_ENTREGANDO;
}

// =====================================================================
//  UTILIDADES
// =====================================================================

// 1234500 -> "$1.234.500"
void pesos(char *out, unsigned long v) {
  char tmp[12];
  ultoa(v, tmp, 10);
  byte len = strlen(tmp), j = 0;
  out[j++] = '$';
  for (byte i = 0; i < len; i++) {
    out[j++] = tmp[i];
    byte resto = len - i - 1;
    if (resto > 0 && resto % 3 == 0) out[j++] = '.';
  }
  out[j] = 0;
}

void imprimirPesos(unsigned long v) {
  char p[16];
  pesos(p, v);
  Serial.print(p);
}

int indiceDenominacion(unsigned long valor) {
  for (byte i = 0; i < 4; i++) if (DENOM[i] == valor) return i;
  return -1;
}

unsigned long totalGeneral() {
  unsigned long s = 0;
  for (byte i = 0; i < 4; i++) s += tot.monedas[i] * DENOM[i];
  return s;
}

void cargarTotales() {
  EEPROM.get(0, tot);
  if (tot.magia != MAGIA) {
    memset(&tot, 0, sizeof(tot));
    tot.magia = MAGIA;
    EEPROM.put(0, tot);
  }
}

void guardarTotales() { EEPROM.put(0, tot); }

void borrarTotales() {
  for (byte i = 0; i < 4; i++) tot.monedas[i] = 0;
  guardarTotales();
}

void pitido(byte veces) {
  for (byte i = 0; i < veces; i++) {
    tone(PIN_BUZZER, 2200, 110);
    delay(170);
  }
}

void mensaje(const char *a, const char *b, unsigned long ms) {
  strncpy(msg1, a, 16); msg1[16] = 0;
  strncpy(msg2, b, 16); msg2[16] = 0;
  msgHasta = millis() + ms;
}

bool mensajeActivo() {
  return msgHasta != 0 && (long)(msgHasta - millis()) > 0;
}

// Paso al sumar el monto con un solo boton: de 1.000 en 1.000 hasta 10.000,
// de 5.000 en 5.000 hasta 50.000 y despues de 10.000 en 10.000.
unsigned long pasoUnBoton(unsigned long m) {
  if (m < 10000) return 1000;
  if (m < 50000) return 5000;
  return 10000;
}

// Con botones SUBIR/BAJAR: de 1.000 en 1.000; si se mantiene mas de 2,5 s, de 10.000 en 10.000
unsigned long pasoBotones(const Boton &b) {
  return (b.estable && millis() - b.tPresion > 2500) ? 10000 : 1000;
}

// =====================================================================
//  INICIAR / PARAR EL HOPPER
// =====================================================================
void iniciarConteo() {
  modo = M_CONTAR;
  cancelado = false;
  ultimoReportado = 0;
  reiniciarPulsos(0);
  escribirRele(true);
  irA(E_CONTANDO);
  Serial.print(F(">> Contando monedas de $"));
  Serial.println(DENOM[idxMon]);
}

// continuar = true: sigue una entrega que quedo incompleta (no reinicia la cuenta)
void iniciarEntrega(bool continuar) {
  modo = M_ENTREGAR;
  cancelado = false;
  if (continuar) {
    noInterrupts();
    objetivoPulsos = objetivo;
    ultimoPulsoMs = millis();
    interrupts();
  } else {
    ultimoReportado = 0;
    reiniciarPulsos(objetivo);
  }
  escribirRele(true);
  irA(E_ENTREGANDO);
  Serial.print(continuar ? F(">> Continuando entrega de ") : F(">> Entregando "));
  imprimirPesos(monto);
  Serial.print(F(" = "));
  Serial.print(objetivo);
  Serial.print(F(" monedas de $"));
  Serial.println(DENOM[idxMon]);
}

void pararMotor(bool porUsuario) {
  escribirRele(false);
  if (porUsuario) cancelado = true;
  ignorarHastaSoltar(btnOk);
  ignorarHastaSoltar(btnSubir);
  ignorarHastaSoltar(btnBajar);
  irA(E_ASENTANDO);
}

void imprimirTotales() {
  Serial.println(F("------ TOTALES CONTADOS ------"));
  for (byte i = 0; i < 4; i++) {
    Serial.print(F("  $"));
    Serial.print(DENOM[i]);
    Serial.print(F(": "));
    Serial.print(tot.monedas[i]);
    Serial.print(F(" monedas = "));
    imprimirPesos(tot.monedas[i] * DENOM[i]);
    Serial.println();
  }
  Serial.print(F("  TOTAL GENERAL: "));
  imprimirPesos(totalGeneral());
  Serial.println();
  Serial.println(F("------------------------------"));
}

// Se llama un momento despues de apagar el motor
void finalizar() {
  unsigned long n = leerPulsos();
  unsigned int d = DENOM[idxMon];
  contadas = n;

  if (modo == M_CONTAR) {
    if (n > 0) {
      tot.monedas[idxMon] += n;
      guardarTotales();
    }
    Serial.println(F("====== CONTEO TERMINADO ======"));
    Serial.print(F("  Monedas de $")); Serial.print(d); Serial.print(F(": ")); Serial.println(n);
    Serial.print(F("  Valor de esta tanda: ")); imprimirPesos(n * d); Serial.println();
    Serial.print(F("  Acumulado de $")); Serial.print(d); Serial.print(F(": "));
    Serial.print(tot.monedas[idxMon]); Serial.print(F(" monedas = "));
    imprimirPesos(tot.monedas[idxMon] * d); Serial.println();
    if (n == 0) Serial.println(F("  No salio ninguna moneda. Hopper vacio?"));
    irA(E_RES_CONTEO);
    pitido(n > 0 ? 2 : 1);
  } else {
    Serial.println(F("====== ENTREGA TERMINADA ======"));
    Serial.print(F("  Pedido: ")); imprimirPesos(monto);
    Serial.print(F(" (")); Serial.print(objetivo); Serial.print(F(" monedas de $")); Serial.print(d); Serial.println(F(")"));
    Serial.print(F("  Entregadas: ")); Serial.print(n); Serial.print(F(" = ")); imprimirPesos(n * d); Serial.println();
    if (n > objetivo) {
      Serial.print(F("  OJO: salieron ")); Serial.print(n - objetivo); Serial.println(F(" moneda(s) de mas."));
    } else if (n < objetivo) {
      Serial.print(F("  Faltan ")); Serial.print(objetivo - n); Serial.println(F(" monedas."));
      Serial.println(cancelado ? F("  Parado por el usuario.") : F("  El hopper esta vacio o atascado."));
      Serial.println(F("  Recargue y envie S para seguir."));
    } else {
      Serial.println(F("  Entrega exacta. OK"));
    }
    irA(E_RES_ENTREGA);
    pitido(n == objetivo ? 2 : 3);
  }
}

// Revisa el hopper mientras el motor esta andando
void vigilarMotor() {
  unsigned long n = leerPulsos();
  unsigned long quieto = msSinMonedas();

  if (n != ultimoReportado) {
    ultimoReportado = n;
    Serial.print(F("  moneda #")); Serial.print(n);
    Serial.print(F("  ")); imprimirPesos(n * DENOM[idxMon]); Serial.println();
  }

  if (estado == E_CONTANDO) {
    unsigned long limite = (n == 0) ? ESPERA_PRIMERA_MS : FIN_CONTEO_MS;
    if (quieto >= limite) pararMotor(false);
  } else {                                     // E_ENTREGANDO
    if (n >= objetivo) pararMotor(false);      // el motor ya lo apago la interrupcion
    else if (quieto >= ATASCO_MS) pararMotor(false);
  }
}

// =====================================================================
//  PANTALLA
// =====================================================================
char lineaMostrada[2][17];

void lcdLinea(byte fila, const char *txt) {
  char buf[17];
  byte i = 0;
  for (; i < 16 && txt[i]; i++) buf[i] = txt[i];
  for (; i < 16; i++) buf[i] = ' ';
  buf[16] = 0;
  if (strcmp(buf, lineaMostrada[fila]) != 0) {      // solo escribe si cambio (sin parpadeo)
    strcpy(lineaMostrada[fila], buf);
    lcd.setCursor(0, fila);
    lcd.print(buf);
  }
}

// Alterna entre k textos cada 2 segundos
byte fase(byte k) {
  return ((millis() - tEstado) / 2000UL) % k;
}

// "$20.000 = 40 mon" (se acorta si no cabe)
void montoYMonedas(char *out, unsigned long valor, unsigned long n) {
  char p[16];
  pesos(p, valor);
  snprintf(out, 24, "%s = %lu mon", p, n);
  if (strlen(out) > 16) snprintf(out, 24, "%s=%lu mon", p, n);
  if (strlen(out) > 16) snprintf(out, 24, "%s=%lum", p, n);
}

// "37 mon = $18.500" (se acorta si no cabe)
void monedasYMonto(char *out, unsigned long n, unsigned long valor) {
  char p[16];
  pesos(p, valor);
  snprintf(out, 24, "%lu mon = %s", n, p);
  if (strlen(out) > 16) snprintf(out, 24, "%lu mon %s", n, p);
  if (strlen(out) > 16) snprintf(out, 24, "%lu=%s", n, p);
}

const char *pista(const char *conUnBoton, const char *conTres) {
  return BOTONES_EXTRA ? conTres : conUnBoton;
}

void actualizarPantalla() {
  static unsigned long tUlt = 0;
  if (millis() - tUlt < 100) return;
  tUlt = millis();

  if (mensajeActivo()) {
    lcdLinea(0, msg1);
    lcdLinea(1, msg2);
    return;
  }

  char a[24] = "", b[24] = "", p[16];
  unsigned int d = idxMon < 4 ? DENOM[idxMon] : 0;

  switch (estado) {
    case E_MENU:
      strcpy(a, MENU_TXT[opMenu]);
      strcpy(b, pista("Clic=sig Sost=OK", "Subir/Bajar y OK"));
      break;

    case E_MONEDA:
      strcpy(a, modo == M_CONTAR ? "Contar moneda:" : "Entregar moneda:");
      if (idxMon < 4) snprintf(b, sizeof(b), "   < $%u >", d);
      else strcpy(b, "   < Volver >");
      break;

    case E_MONTO:
      snprintf(a, sizeof(a), "Monto en $%u:", d);
      if (monto == 0) strcpy(b, pista("$0  Clic=sumar", "$0  Subir=sumar"));
      else montoYMonedas(b, monto, monto / d);
      break;

    case E_LISTO:
      snprintf(a, sizeof(a), "Cargue mon $%u", d);
      if (modo == M_ENTREGAR && fase(2) == 0) montoYMonedas(b, monto, objetivo);
      else strcpy(b, pista("Sost = INICIAR", "OK = INICIAR"));
      break;

    case E_CONTANDO:
      snprintf(a, sizeof(a), "Contando $%u", d);
      { unsigned long n = leerPulsos(); monedasYMonto(b, n, n * d); }
      break;

    case E_ENTREGANDO: {
      unsigned long n = leerPulsos();
      snprintf(a, sizeof(a), "Entregando $%u", d);
      pesos(p, n * d);
      snprintf(b, sizeof(b), "%lu/%lu %s", n, objetivo, p);
      if (strlen(b) > 16) snprintf(b, sizeof(b), "%lu/%lu", n, objetivo);
      break;
    }

    case E_ASENTANDO:
      return;                                   // deja lo que estaba en pantalla

    case E_RES_CONTEO:
      if (contadas == 0) {
        strcpy(a, "0 monedas");
        strcpy(b, fase(2) == 0 ? "Hopper vacio?" : pista("Sost=otra tanda", "OK=otra tanda"));
      } else {
        snprintf(a, sizeof(a), "%lu x $%u", contadas, d);
        byte f = fase(3);
        if (f == 0)      { pesos(p, contadas * d);           snprintf(b, sizeof(b), "Total %s", p); }
        else if (f == 1) { pesos(p, tot.monedas[idxMon] * d); snprintf(b, sizeof(b), "Acum. %s", p); }
        else strcpy(b, pista("Sost=otra tanda", "OK=otra tanda"));
      }
      break;

    case E_RES_ENTREGA: {
      byte f = fase(2);
      if (contadas >= objetivo) {
        pesos(p, monto);
        snprintf(a, sizeof(a), "Listo! %s", p);
        if (f == 0) {
          if (contadas > objetivo) snprintf(b, sizeof(b), "Ojo: %lu de mas", contadas - objetivo);
          else snprintf(b, sizeof(b), "%lu monedas", contadas);
        } else strcpy(b, pista("Sost = repetir", "OK = repetir"));
      } else {
        snprintf(a, sizeof(a), "Faltan %lu mon", objetivo - contadas);
        if (f == 0) strcpy(b, cancelado ? "Parado por usted" : "Vacio o atasco");
        else strcpy(b, pista("Sost = seguir", "OK = seguir"));
      }
      break;
    }

    case E_TOTALES:
      if (idxTot < 4) {
        snprintf(a, sizeof(a), "$%u: %lu mon", DENOM[idxTot], (unsigned long)tot.monedas[idxTot]);
        pesos(p, tot.monedas[idxTot] * DENOM[idxTot]);
      } else {
        strcpy(a, "TOTAL GENERAL:");
        pesos(p, totalGeneral());
      }
      snprintf(b, sizeof(b), "= %s", p);
      break;

    case E_PRUEBA:
      snprintf(a, sizeof(a), "Pulsos: %lu", leerPulsos());
      snprintf(b, sizeof(b), "%s%s", pista("Clic=motor: ", "Subir=motor:"), motorOn ? "ON" : "OFF");
      break;

    case E_BORRAR:
      strcpy(a, "Borrar totales?");
      strcpy(b, pista("Sost=SI Clic=NO", "OK=SI  Bajar=NO"));
      break;
  }
  lcdLinea(0, a);
  lcdLinea(1, b);
}

// =====================================================================
//  QUE HACE CADA BOTON EN CADA PANTALLA
// =====================================================================
Accion traducir(Evento eOk, Evento eSu, Evento eBa) {
  if (BOTONES_EXTRA) {
    if (eSu == EV_CLIC || eSu == EV_REPETIR) return A_SIG;
    if (eBa == EV_CLIC || eBa == EV_REPETIR) return A_ANT;
    if (eOk == EV_CLIC) return A_OK;
    if (eOk == EV_LARGO) return A_ATRAS;
  } else {
    if (eOk == EV_CLIC) return A_SIG;
    if (eOk == EV_LARGO) return A_OK;
  }
  return A_NADA;
}

void manejar(Accion a) {
  if (a == A_NADA) return;

  switch (estado) {
    case E_MENU:
      if (a == A_SIG) opMenu = (opMenu + 1) % N_MENU;
      else if (a == A_ANT) opMenu = (opMenu + N_MENU - 1) % N_MENU;
      else if (a == A_OK) {
        if (idxMon > 3) idxMon = 2;
        switch (opMenu) {
          case 0: modo = M_CONTAR;    irA(E_MONEDA); break;
          case 1: modo = M_ENTREGAR;  irA(E_MONEDA); break;
          case 2: idxTot = 0;         irA(E_TOTALES); break;
          case 3: reiniciarPulsos(0); irA(E_PRUEBA); break;
          case 4:                     irA(E_BORRAR); break;
        }
      }
      break;

    case E_MONEDA:
      if (a == A_SIG) idxMon = (idxMon + 1) % 5;
      else if (a == A_ANT) idxMon = (idxMon + 4) % 5;
      else if (a == A_ATRAS) irA(E_MENU);
      else if (a == A_OK) {
        if (idxMon == 4) { idxMon = 2; irA(E_MENU); }
        else if (modo == M_CONTAR) irA(E_LISTO);
        else {
          if (monto % DENOM[idxMon] != 0) monto = 0;
          irA(E_MONTO);
        }
      }
      break;

    case E_MONTO:
      if (a == A_SIG) {
        if (BOTONES_EXTRA) {
          monto += pasoBotones(btnSubir);
          if (monto > MONTO_MAXIMO) monto = MONTO_MAXIMO;
        } else {
          monto += pasoUnBoton(monto);
          if (monto > MONTO_MAX_UN_BOTON) monto = 0;   // da la vuelta
        }
      } else if (a == A_ANT) {
        unsigned long paso = pasoBotones(btnBajar);
        monto = monto > paso ? monto - paso : 0;
      } else if (a == A_ATRAS) {
        irA(E_MONEDA);
      } else if (a == A_OK) {
        if (monto == 0) irA(E_MONEDA);                 // aceptar con $0 = volver
        else { objetivo = monto / DENOM[idxMon]; irA(E_LISTO); }
      }
      break;

    case E_LISTO:
      if (a == A_OK) {
        if (modo == M_CONTAR) iniciarConteo();
        else iniciarEntrega(false);
      } else {
        irA(modo == M_CONTAR ? E_MONEDA : E_MONTO);
      }
      break;

    case E_RES_CONTEO:
      if (a == A_OK) iniciarConteo();                  // otra tanda del mismo tipo
      else irA(E_MENU);
      break;

    case E_RES_ENTREGA:
      if (a == A_OK) iniciarEntrega(contadas < objetivo);   // seguir o repetir
      else irA(E_MENU);
      break;

    case E_TOTALES:
      if (a == A_SIG) idxTot = (idxTot + 1) % 5;
      else if (a == A_ANT) idxTot = (idxTot + 4) % 5;
      else irA(E_MENU);
      break;

    case E_PRUEBA:
      if (a == A_SIG) {
        escribirRele(!motorOn);
        tMotorPrueba = millis();
      } else {
        escribirRele(false);
        irA(E_MENU);
      }
      break;

    case E_BORRAR:
      if (a == A_OK) {
        borrarTotales();
        Serial.println(F(">> Totales borrados"));
        mensaje("Totales", "borrados", 1500);
        pitido(1);
      }
      irA(E_MENU);
      break;

    default:
      break;
  }
}

// =====================================================================
//  COMANDOS DESDE EL COMPUTADOR (Monitor Serie, 9600 baudios)
// =====================================================================
void ayuda() {
  Serial.println();
  Serial.println(F("=== CONTADOR DE MONEDAS - comandos ==="));
  Serial.println(F("  C500         contar monedas de $500 (C100, C200, C500, C1000)"));
  Serial.println(F("  E500 20000   entregar $20.000 en monedas de $500"));
  Serial.println(F("  P            parar el motor"));
  Serial.println(F("  S            seguir una entrega que quedo incompleta"));
  Serial.println(F("  T            ver totales contados"));
  Serial.println(F("  BORRAR       borrar los totales"));
  Serial.println(F("  ?            esta ayuda"));
  Serial.println(F("======================================"));
}

char bufSerie[32];
byte lenSerie = 0;
unsigned long tSerie = 0;

void ejecutarComando(char *s) {
  // quita espacios iniciales y puntos de miles ("20.000" -> "20000")
  while (*s == ' ') s++;
  char *w = s;
  for (char *r = s; *r; r++) if (*r != '.') *w++ = *r;
  *w = 0;
  if (*s == 0) return;

  char c = toupper(s[0]);

  if (c == 'P') {
    if (motorTrabajando()) { pararMotor(true); Serial.println(F(">> Parado")); }
    else { escribirRele(false); Serial.println(F(">> El motor ya estaba quieto")); }
    return;
  }
  if (motorTrabajando()) {
    Serial.println(F("Ocupado: el hopper esta andando. Envie P para parar."));
    return;
  }
  if (estado == E_ASENTANDO) return;

  if (c == '?' || c == 'H' || c == 'A') { ayuda(); return; }
  if (c == 'T') { imprimirTotales(); return; }

  if (c == 'B') {
    if (strcasecmp(s, "BORRAR") == 0) {
      borrarTotales();
      Serial.println(F(">> Totales borrados"));
      mensaje("Totales", "borrados", 1500);
      irA(E_MENU);
    } else {
      Serial.println(F("Para borrar los totales escriba la palabra BORRAR"));
    }
    return;
  }

  if (c == 'S') {
    if (modo == M_ENTREGAR && objetivo > 0 && contadas < objetivo &&
        (estado == E_RES_ENTREGA)) {
      escribirRele(false);
      iniciarEntrega(true);
    } else {
      Serial.println(F("No hay ninguna entrega pendiente."));
    }
    return;
  }

  if (c == 'C' || c == 'E') {
    char *fin;
    unsigned long den = strtoul(s + 1, &fin, 10);
    int idx = indiceDenominacion(den);
    if (idx < 0) {
      Serial.println(F("Moneda no valida. Use 100, 200, 500 o 1000. Ej: C500  o  E500 20000"));
      return;
    }
    escribirRele(false);
    msgHasta = 0;

    if (c == 'C') {
      idxMon = idx;
      iniciarConteo();
      return;
    }

    while (*fin == ' ' || *fin == ',' || *fin == '=' || *fin == ';' || *fin == '$') fin++;
    unsigned long m = strtoul(fin, NULL, 10);
    if (m == 0) {
      Serial.println(F("Falta el monto. Ejemplo: E500 20000"));
      return;
    }
    if (m > MONTO_MAXIMO) {
      Serial.print(F("Monto muy grande. Maximo: ")); imprimirPesos(MONTO_MAXIMO); Serial.println();
      return;
    }
    if (m % den != 0) {
      unsigned long ajustado = (m / den) * den;
      Serial.print(F("Con monedas de $")); Serial.print(den);
      Serial.print(F(" no se puede dar exacto ")); imprimirPesos(m);
      Serial.print(F(". Se entregan ")); imprimirPesos(ajustado); Serial.println();
      m = ajustado;
      if (m == 0) return;
    }
    idxMon = idx;
    monto = m;
    objetivo = m / den;
    iniciarEntrega(false);
    return;
  }

  Serial.print(F("No entiendo \"")); Serial.print(s); Serial.println(F("\". Envie ? para ver los comandos."));
}

void leerSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    tSerie = millis();
    if (c == '\n' || c == '\r') {
      bufSerie[lenSerie] = 0;
      lenSerie = 0;
      ejecutarComando(bufSerie);
    } else if (lenSerie < sizeof(bufSerie) - 1) {
      bufSerie[lenSerie++] = c;
    }
  }
  // por si el Monitor Serie esta en "Sin ajuste de linea"
  if (lenSerie > 0 && millis() - tSerie > 300) {
    bufSerie[lenSerie] = 0;
    lenSerie = 0;
    ejecutarComando(bufSerie);
  }
}

// =====================================================================
//  SETUP Y LOOP
// =====================================================================
void setup() {
  // Rele apagado ANTES de ponerlo como salida: asi el motor no arranca al encender
  digitalWrite(PIN_RELE, RELE_ACTIVO_BAJO ? HIGH : LOW);
  pinMode(PIN_RELE, OUTPUT);
  pinMode(LED_BUILTIN, OUTPUT);
  escribirRele(false);

  pinMode(PIN_SENSOR, SENSOR_PULLUP ? INPUT_PULLUP : INPUT);
  iniciarBoton(btnOk);
  if (BOTONES_EXTRA) {
    iniciarBoton(btnSubir);
    iniciarBoton(btnBajar);
  }

  Serial.begin(9600);
  lcd.init();
  lcd.backlight();
  memset(lineaMostrada, 0, sizeof(lineaMostrada));

  cargarTotales();
  attachInterrupt(digitalPinToInterrupt(PIN_SENSOR), isrMoneda, FLANCO_SENSOR);

  mensaje("CONTADOR MONEDAS", "100-200-500-1000", 2000);
  ayuda();
  imprimirTotales();
}

void loop() {
  leerSerial();

  Evento eOk = leerBoton(btnOk);
  Evento eSu = BOTONES_EXTRA ? leerBoton(btnSubir) : EV_NADA;
  Evento eBa = BOTONES_EXTRA ? leerBoton(btnBajar) : EV_NADA;
  bool hubo = (eOk != EV_NADA || eSu != EV_NADA || eBa != EV_NADA);

  if (motorTrabajando()) {
    if (hubo) {                                    // cualquier toque = PARAR
      pararMotor(true);
      Serial.println(F(">> Parado con el boton"));
    } else {
      vigilarMotor();
    }
  } else if (estado == E_ASENTANDO) {
    if (millis() - tEstado >= ASENTAR_MS) finalizar();
  } else if (hubo) {
    if (mensajeActivo()) {
      if (eOk == EV_CLIC || eOk == EV_LARGO || eSu != EV_NADA || eBa != EV_NADA) msgHasta = 0;
    } else {
      manejar(traducir(eOk, eSu, eBa));
    }
  }

  // seguridad: en modo prueba el motor no queda andando para siempre
  if (estado == E_PRUEBA && motorOn && millis() - tMotorPrueba > PRUEBA_MOTOR_MAX_MS) {
    escribirRele(false);
  }

  actualizarPantalla();
}

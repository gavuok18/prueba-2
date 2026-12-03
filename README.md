# Contador y dispensador de monedas con Arduino

Cuenta y entrega monedas colombianas de **$100, $200, $500 y $1.000** usando un hopper, un Arduino UNO,
una pantalla LCD 16×2 con I2C, un relé y un botón arcade.

- **Contar:** eliges el tipo de moneda, echas todas las monedas de ese tipo y el hopper las saca una por una
  mientras el Arduino las cuenta. Muestra cuántas monedas son y cuánta plata hay. Cada tanda se va sumando
  a un total que queda guardado aunque se desconecte.
- **Entregar:** eliges la moneda y el monto (por ejemplo $20.000) y el hopper entrega exactamente las monedas
  necesarias (40 monedas de $500, o 20 de $1.000, o 100 de $200...).

![Componentes](docs/componentes.jpg)

## Archivos

| Carpeta / archivo | Qué es |
|---|---|
| `contador_monedas/contador_monedas.ino` | El programa principal |
| `pruebas/escaner_i2c/escaner_i2c.ino` | Encuentra la dirección de la pantalla LCD |
| `pruebas/prueba_hardware/prueba_hardware.ino` | Prueba pantalla, botón, relé y sensor por separado |
| `maqueta/maqueta_3d.html` | Maqueta 3D interactiva, diagrama de conexiones y medidas (ábrelo con el navegador) |

---

## Conexiones

> Todas las tierras (**GND**) van unidas: fuente, convertidor, Arduino, relé, sensor y botón.
> Sin esa unión el Arduino no ve los pulsos del sensor.

| Pieza | Pin de la pieza | Se conecta a |
|---|---|---|
| Pantalla LCD I2C | GND · VCC · SDA · SCL | GND · 5V · **A4** · **A5** |
| Relé (lado Arduino) | VCC · GND · IN | 5V · GND · **D7** |
| Relé (lado motor) | COM · NO | + de la fuente · + del motor |
| Motor del hopper | − | GND de la fuente |
| Sensor del hopper | SEÑAL · GND | **D2** · GND |
| Botón arcade | las dos patas del pulsador | **D4** · GND |
| Convertidor DC-DC (entrada) | IN+ · IN− | + · GND de la fuente |
| Convertidor DC-DC (salida 7,5 V) | OUT+ · OUT− | **VIN** · GND |
| Opcional: botones Subir / Bajar | cada uno a GND | D5 · D6 |
| Opcional: buzzer | + · − | D8 · GND |

```
POTENCIA
  Fuente (+) ──┬───────────────────────────► COM ┐
               │                                  RELÉ
               │        (+) motor hopper ◄─── NO  ┘
               │        (−) motor hopper ───► GND de la fuente
               │        diodo 1N4007 entre (+) y (−) del motor, raya hacia el (+)
               │
               └──► IN+  CONVERTIDOR  OUT+ (7,5 V) ──► VIN del Arduino
  Fuente (−) ─────► IN−               OUT−         ──► GND del Arduino

SEÑALES (Arduino UNO)
  A4  ──► SDA de la LCD           D2 ◄── SEÑAL del sensor del hopper
  A5  ──► SCL de la LCD           D4 ◄── botón arcade (la otra pata a GND)
  5V  ──► VCC de la LCD y relé    D7 ──► IN del relé
  GND ──► GND de todo
```

**Antes de conectar, ojo con esto:**

1. **Mira la etiqueta del motor del hopper.** Si dice 12 V, la fuente es de 12 V; si dice 24 V, de 24 V.
   Que sea de 2 A o más.
2. **Ajusta el convertidor ANTES de conectarlo al Arduino.** Conecta solo la fuente a IN+ / IN−, gira el
   tornillito del potenciómetro azul hasta que el display marque **7.5** y después conectas OUT+ al VIN.
3. **Sensor:** se alimenta con lo que pida el hopper. Si su señal sale con más de 5 V (mídelo con el
   multímetro), pon un divisor: 10 kΩ de la señal a D2 y 4,7 kΩ de D2 a GND, y cambia `SENSOR_PULLUP` a `0`.
4. **Diodo 1N4007 en paralelo con el motor** (la raya hacia el +). Evita chispas en el relé y que el Arduino
   se reinicie cuando arranca el motor.

---

## Paso a paso para mañana

### 1. Preparar el computador (una sola vez)

1. Instala **Arduino IDE 2** desde <https://www.arduino.cc/en/software>.
2. Conecta el Arduino con el cable USB. Si el computador no lo reconoce, instala el **driver CH340**
   (las placas UNO genéricas como la tuya casi siempre usan ese chip).
3. En el IDE: **Herramientas → Placa → Arduino AVR Boards → Arduino Uno**, y en **Herramientas → Puerto**
   elige el que aparece al conectar (COM3, COM4... en Windows).
4. Instala la librería de la pantalla: **Herramientas → Administrar bibliotecas**, busca
   `LiquidCrystal I2C` y elige la de **Frank de Brabander**.
5. Descarga esta carpeta del repositorio (botón verde **Code → Download ZIP**) y descomprímela.

### 2. Probar la pantalla

1. Conecta solo la LCD (GND, VCC, SDA→A4, SCL→A5).
2. Abre `pruebas/escaner_i2c/escaner_i2c.ino` y súbelo (botón de la flecha →).
3. Abre el **Monitor Serie** (lupa arriba a la derecha) a **9600 baudios**.
   Anota la dirección que sale: casi siempre `0x27` o `0x3F`.
4. Si la pantalla prende pero no muestra letras, gira el tornillito azul de atrás (contraste).

### 3. Probar botón, relé y sensor (sin motor todavía)

1. Conecta el botón (D4 y GND), el relé (VCC, GND, IN→D7) y el sensor del hopper (SEÑAL→D2, GND).
2. Abre `pruebas/prueba_hardware/prueba_hardware.ino`. Si tu LCD salió en `0x3F`, cámbialo en
   `LCD_DIRECCION`. Súbelo.
3. Cada **clic** del botón debe hacer sonar el relé. Si prende cuando debería apagar, cambia
   `RELE_ACTIVO_BAJO` a `0`.
4. Pasa una moneda por el sensor con la mano y mira el Monitor Serie:
   - Si dice `Sensor en reposo: ALTO` y las monedas suman **bajadas** → deja `FLANCO_SENSOR FALLING`.
   - Si dice `Sensor en reposo: BAJO` y suman **subidas** → usa `FLANCO_SENSOR RISING`.

### 4. Conectar el motor

1. Fuente + → COM del relé. NO del relé → + del motor. − del motor → GND de la fuente. Diodo en el motor.
2. Ajusta el convertidor a 7,5 V (ver arriba) y conecta OUT+ → VIN, OUT− → GND.
3. Con `prueba_hardware` todavía cargado, da clic: el motor debe arrancar y las monedas salir contándose.
   Debe contar **un pulso por moneda**. Si cuenta dos, sube `ANTIRREBOTE_SENSOR_US` en el programa principal.

### 5. Cargar el programa principal

1. Abre `contador_monedas/contador_monedas.ino`.
2. Arriba, en **CONFIGURACIÓN**, pon lo que encontraste en las pruebas: `LCD_DIRECCION`,
   `RELE_ACTIVO_BAJO`, `FLANCO_SENSOR`.
3. Súbelo. En la pantalla sale `CONTADOR MONEDAS` y luego el menú.
4. Entra a **4.Prueba hopper**: cada clic prende o apaga el motor y la pantalla cuenta los pulsos.
   Echa 10 monedas y verifica que diga 10.

---

## Cómo se usa

**Un solo botón:**

| Acción | Qué hace |
|---|---|
| Clic corto | Siguiente opción / sumar |
| Mantener 1 segundo | Aceptar / arrancar |
| Tocarlo con el motor andando | Parar |

**Contar:** `1.Contar monedas` (mantener) → clic hasta tu moneda (mantener) → echa las monedas → mantener.
Para solo 3 segundos después de la última moneda y muestra cantidad, total y acumulado.
Mantener otra vez = contar otra tanda del mismo tipo.

**Entregar:** `2.Entregar monto` (mantener) → elige la moneda (mantener) → cada clic suma
$1.000 hasta $10.000, luego $5.000 hasta $50.000 y luego $10.000 → mantener → carga el hopper → mantener.
Para justo en la moneda que completa el monto. Si el hopper se queda sin monedas sale `Faltan X mon`:
recarga y mantén para seguir. Al terminar, mantener repite el mismo monto (sirve para armar bolsas).

**Otras opciones del menú:** `3.Ver totales` (lo contado por tipo y el total general),
`4.Prueba hopper`, `5.Borrar totales`.

**Desde el computador** (Monitor Serie a 9600 baudios, con "Nueva línea"):

| Comando | Qué hace |
|---|---|
| `C500` | Contar monedas de $500 (`C100`, `C200`, `C1000`) |
| `E500 20000` | Entregar $20.000 en monedas de $500 |
| `P` | Parar el motor |
| `S` | Seguir una entrega que quedó incompleta |
| `T` | Ver totales |
| `BORRAR` | Borrar los totales |
| `?` | Ayuda |

**Con 3 botones (opcional):** si agregas dos pulsadores en D5 (Subir) y D6 (Bajar), cambia
`BOTONES_EXTRA` a `1`. Así Subir/Bajar mueven el menú y el monto de $1.000 en $1.000 (manteniendo,
de $10.000 en $10.000), clic en el botón arcade acepta y mantenerlo vuelve atrás.

---

## Ajustes del programa

Todos están al principio de `contador_monedas.ino`:

| Ajuste | Para qué |
|---|---|
| `LCD_DIRECCION` | Dirección de la pantalla (`0x27` o `0x3F`) |
| `RELE_ACTIVO_BAJO` | `1` si el relé se activa con LOW (lo normal), `0` si es al revés |
| `FLANCO_SENSOR` | `FALLING` o `RISING` según el sensor |
| `SENSOR_PULLUP` | `1` activa la resistencia interna del pin D2 |
| `BOTONES_EXTRA` | `1` si agregas los botones Subir y Bajar |
| `FIN_CONTEO_MS` | Cuánto espera sin monedas para dar por terminado el conteo (3000 = 3 s) |
| `ATASCO_MS` | En una entrega, cuánto espera sin monedas antes de avisar vacío/atasco |
| `ANTIRREBOTE_SENSOR_US` | Súbelo si una moneda cuenta doble |

## Si algo falla

| Problema | Qué revisar |
|---|---|
| La LCD prende pero no se ven letras | Contraste (tornillito de atrás) y `LCD_DIRECCION` |
| No cuenta nada | GND común entre hopper y Arduino; probar `RISING` en vez de `FALLING` |
| Cuenta doble | Subir `ANTIRREBOTE_SENSOR_US` (por ejemplo a 40000) |
| Se detiene antes de terminar de contar | Subir `FIN_CONTEO_MS` |
| El Arduino se reinicia al arrancar el motor | Diodo en el motor, cables del motor lejos de los de señal |
| Salen monedas de más al entregar | El motor sigue girando por inercia; el programa avisa `Ojo: 1 de mas` |
| Se atascan las monedas | Ajustar el disco o la guía del hopper al tamaño de la moneda |

**Tamaños de las monedas (aprox.):** $100 ≈ 20 mm · $200 ≈ 22 mm · $500 ≈ 24 mm · $1.000 ≈ 27 mm.
Las monedas de la serie anterior tienen otro tamaño: cuéntalas aparte de las nuevas.

# Contador y dispensador de monedas con Arduino

Cuenta y entrega monedas colombianas de **$100, $200, $500 y $1.000** usando un hopper, un Arduino UNO,
una pantalla LCD 16×2 con I2C, un relé y un **teclado de 6 botones arcade**.

- **Contar:** eliges el tipo de moneda, echas todas las monedas de ese tipo y el hopper las saca una por una
  mientras el Arduino las cuenta. Muestra cuántas monedas son y cuánta plata hay. Cada tanda se va sumando
  a un total que queda guardado aunque se desconecte.
- **Entregar:** eliges la moneda y el monto (por ejemplo $20.000) y el hopper entrega exactamente las monedas
  necesarias (40 monedas de $500, o 20 de $1.000, o 100 de $200...).

> **⚠️ El motor del hopper es de 110 V (corriente alterna).** En la versión anterior de esta guía decía que
> se le pusiera un diodo 1N4007 al motor: **NO lo pongas.** Ese diodo es solo para motores de corriente
> continua; en 110 V hace un corto. Lee la sección [Motor de 110 V](#motor-de-110-v) antes de conectarlo.

| Componentes | Motor del hopper (110 V) | Tarjeta del sensor | Adaptador 12 V | Interruptor |
|---|---|---|---|---|
| ![Componentes](docs/componentes.jpg) | ![Motor](docs/motor_hopper.jpg) | ![Sensor](docs/sensor_hopper.jpg) | ![Adaptador](docs/adaptador.jpg) | ![Interruptor](docs/interruptor.jpg) |

**Todo va con cables directos, sin protoboard.**

---

## ¿Cuántos botones se necesitan?

**6 botones arcade** (tú ya los tienes). Con **4** también funciona: PARAR, OK, SUBIR y BAJAR; CONTAR y
ENTREGAR son atajos, y sin ellos se entra por el menú.

```
   ┌──────────────────────────────────────────┐
   │           CONTADOR DE MONEDAS            │
   │            ┌──────────────────┐          │
   │            │ 1.Contar monedas │  ← LCD   │
   │            │ Total $0         │          │
   │            └──────────────────┘          │
   │                                          │
   │    (azul)       (blanco)     (amarillo)  │
   │    CONTAR       ▲ SUBIR      ENTREGAR    │
   │                                          │
   │    (rojo)       (blanco)      (verde)    │
   │    PARAR        ▼ BAJAR         OK       │
   └──────────────────────────────────────────┘
```

| Botón | Pin | Qué hace |
|---|---|---|
| CONTAR | **D8** | Va directo a contar |
| ▲ SUBIR | **D5** | Sube en el menú, cambia la moneda, suma $1.000 (mantenido: corre solo y a los 2 s va de $10.000) |
| ENTREGAR | **D9** | Va directo a entregar |
| PARAR | **D3** | Para el motor / vuelve atrás |
| ▼ BAJAR | **D6** | Baja en el menú, cambia la moneda, resta $1.000 |
| OK | **D4** | Acepta / arranca |

Los colores son una sugerencia: usa los que tengas, pero que PARAR sea rojo y OK verde ayuda mucho.
Con el motor andando, **cualquier** botón lo para.

**Cómo se conecta cada botón:** el microswitch del botón arcade tiene 2 o 3 patas. Si tiene 3, usa
**COM** y **NO** (la NC queda libre). Una pata va a su pin del Arduino y la otra a GND. La pata de GND de
los 6 botones se une en cadena con un solo cable negro que va a un GND del Arduino. No llevan
resistencias: el programa usa las resistencias internas del Arduino.

---

## Archivos

| Carpeta / archivo | Qué es |
|---|---|
| `contador_monedas/contador_monedas.ino` | El programa principal |
| `pruebas/escaner_i2c/escaner_i2c.ino` | Encuentra la dirección de la pantalla LCD |
| `pruebas/prueba_hardware/prueba_hardware.ino` | Prueba pantalla, los 6 botones, relé y sensor por separado |
| `maqueta/maqueta_3d.html` | Maqueta 3D interactiva con el teclado funcionando, diagrama de conexiones y medidas (ábrelo con el navegador) |

---

## Conexiones (cables directos, sin protoboard)

Hay dos partes que **no se tocan entre sí**:

- **La electrónica** (5 V a 12 V): adaptador, convertidor, Arduino, LCD, teclado, sensor y la bobina del relé.
- **Los 110 V del motor**: enchufe, interruptor, contactos del relé y motor.

El relé es el único puente entre las dos: su bobina la maneja el Arduino y sus contactos prenden el motor.

Cada cable va directo de una pieza a otra. Como el Arduino solo tiene un pin de 5V y tres de GND en los
conectores negros, también se usan:

- **El conector ICSP:** los 6 pines machos al lado del chip grande. Tiene un 5V y un GND más.
- **Los tornillos del convertidor:** en cada tornillo caben dos cables.

### Pin por pin

| Pin del Arduino | Cable directo a |
|---|---|
| **VIN** | OUT+ del convertidor |
| **GND** (conector de abajo, junto a 5V) | OUT− del convertidor |
| **GND** (el otro de abajo) | GND de la LCD |
| **5V** | VCC de la LCD |
| **A4** · **A5** | SDA · SCL de la LCD |
| **5V del ICSP** | VCC del relé |
| **GND del ICSP** | GND del relé |
| **D7** | IN del relé |
| **GND** (conector de arriba, junto al pin 13) | cadena de GND de los 6 botones |
| **D3 · D4 · D5 · D6** | PARAR · OK · SUBIR · BAJAR |
| **D8 · D9** | CONTAR · ENTREGAR |
| **D2** | SEÑAL del sensor |
| **D10** | + del buzzer (opcional; su − se suelda a la cadena de GND del teclado) |

| Tornillo del convertidor | Cables |
|---|---|
| **IN+** | + del adaptador · V+ del sensor si funciona con 12 V |
| **IN−** | − del adaptador · GND del sensor |
| **OUT+ · OUT−** | VIN · GND del Arduino (ver tabla de arriba) |

**El sensor**, según el voltaje que necesite (ver [Sensor](#sensor-identificar-los-pines)):

- **Con 12 V:** su V+ va al tornillo IN+ del convertidor.
- **Con 5 V:** su V+ se empalma con el cable de VCC del relé, y ese cable va al 5V del ICSP. Para
  empalmar: pela las dos puntas, tuércelas juntas con la del cable que va al Arduino, suelda y cubre con
  termoencogible.

```
ELECTRÓNICA
  Adaptador (+) ──► IN+ ┐                   ┌ OUT+ (7,5 V) ──► VIN
  Adaptador (−) ──► IN− ┘   CONVERTIDOR     └ OUT−         ──► GND
  Sensor V+ (12 V) ─► IN+     Sensor GND ─► IN−

  LCD:  GND ─► GND    VCC ─► 5V    SDA ─► A4    SCL ─► A5
  Relé: VCC ─► 5V del ICSP    GND ─► GND del ICSP    IN ─► D7
  Sensor: SEÑAL ─► D2
  Teclado: PARAR ─► D3   OK ─► D4   SUBIR ─► D5   BAJAR ─► D6   CONTAR ─► D8   ENTREGAR ─► D9
           la otra pata de los 6, en cadena ─► GND (junto al pin 13)

110 V  (trabaja SIEMPRE con el enchufe desconectado)
  ENCHUFE ══ hilo 1 ══► INTERRUPTOR ══► COM ┐
     ║                                       ├─ contactos del RELÉ
     ║          MOTOR ◄══ hilo 1 ═══════ NO ─┘
     ║            ▲
     ╚═ hilo 2 ═══╝     (el hilo 2 no se corta)
```

### El conector ICSP

Son 6 pines machos (2 filas de 3) al lado del chip grande, en el borde contrario al USB:

```
  MISO  ● ●  5V
  SCK   ● ●  MOSI
  RESET ● ●  GND
```

El **5V** y el **GND** están en los dos extremos de la misma columna, con MOSI en el medio. Antes de
conectar el relé, compruébalo con el multímetro. Con el USB conectado, pon la punta roja en el que crees
que es 5V y la negra en el que crees que es GND:

- Si marca **+5 V**, acertaste.
- Si marca **−5 V**, están al revés.

No conectes nada al pin **RESET**: eso reinicia el Arduino.

### Cables

- Los conectores negros del Arduino son **hembra**: ahí entra la punta macho de los dupont.
- La LCD, el ICSP y los pines del relé son **machos**: ahí va la punta hembra.
- Para pasar de uno a otro usa dupont **macho-hembra**, o **hembra-hembra** para el ICSP.
- Al convertidor y a los contactos del relé el cable va pelado, apretado con el tornillo.
- El motor vibra: cuando todo funcione, pega los dupont con una gota de **silicona caliente** para que no
  se suelten.

### Tu adaptador de 12 V (DVE DV-1280-3)

Es un adaptador de transformador: 12 V y 1 A, positivo al centro. Alcanza de sobra, porque toda la
electrónica gasta unos 0,25 A.

- **No lo conectes al jack redondo del Arduino.** Sin carga estos adaptadores marcan 15 a 17 V, y el
  regulador de los Arduino genéricos aguanta hasta unos 15 V. Por eso pasa por el convertidor, que sí
  aguanta.
- Para conectarlo:
  1. Corta el plug redondo.
  2. Pasa el cable por el hueco de atrás y hazle un nudo por dentro, para que un jalón no lo suelte.
  3. Separa los dos hilos.
  4. Con el adaptador enchufado y el multímetro en voltaje DC, toca un hilo con la punta roja y el otro
     con la negra. Si marca **positivo**, el de la punta roja es el **+**. Ese va a **IN+** y el otro a
     **IN−**.

### Tu interruptor

El de balancín O/I va en la tapa de atrás, en el **hilo 1** del cable del motor, antes del relé. Al lado
debe decir **6A 250V** o **10A 125V**; cualquiera de los dos sirve para este motor. Sus patas deben ir
soldadas y cubiertas con termoencogible, como ya las tienes. El hueco para ese tamaño es de unos
13 × 19 mm: mídelo antes de cortar.

---

## Motor de 110 V

El motor del hopper es de corriente alterna (polo sombreado con caja reductora) y trae su propio cable
con enchufe. El relé lo prende y lo apaga cortando **uno** de los dos hilos de ese cable.

1. **Desenchufa** el motor. Todo lo que sigue se hace sin corriente.
2. El cable es de dos hilos pegados. Sepáralos unos 20 cm por la ranura del medio, sin pelar el cobre.
3. Corta **solo uno** de los dos hilos. Si una pata del enchufe es más ancha que la otra, corta el hilo que
   va a la pata **angosta** (es la fase en un tomacorriente bien instalado).
4. Pela 7 mm de cada punta. La punta que viene del enchufe va al interruptor, del interruptor sale un
   tramo al **COM** del relé, y la punta que va al motor entra al **NO** del relé. El otro hilo sigue entero.
5. Aprieta bien los tornillos, cubre el bornero del relé con termoencogible o cinta aislante y amarra el
   cable a la madera con una abrazadera, para que un jalón no lo suelte de los tornillos.
6. Que el relé diga **10A 250VAC** encima (los módulos azules normales lo dicen). El motor es pequeño.

**Cuidados:**

- **No pongas el diodo 1N4007.** Es solo para motores de corriente continua.
- Atornilla el módulo del relé a la madera con separadores y no lo toques mientras esté enchufado: los
  tornillos de 110 V quedan a pocos milímetros de los pines del lado del Arduino.
- Lleva los cables de 110 V por un lado del gabinete y los del Arduino por el otro.
- El interruptor de atrás apaga el motor aunque el Arduino se quede pegado.
- Si el Arduino se reinicia o la pantalla muestra letras raras cuando el motor arranca o para, pon un
  **snubber RC** entre COM y NO: una resistencia de 100 Ω (½ W) en serie con un condensador de 100 nF tipo
  **X2** (de 275 V o más). Otra opción es cambiar el relé por un **relé de estado sólido (SSR)**.
  El programa de todas formas redibuja la pantalla cada 5 segundos.

---

## Sensor: identificar los pines

La tarjeta verde del sensor tiene un conector blanco de **4 pines sin marcas**. Hay que averiguar cuál es
V+ (alimentación), GND y SEÑAL. Con el motor desenchufado y el multímetro:

1. **Numera los pines** del 1 al 4 con un marcador.
2. **GND:** voltea la tarjeta y mira las pistas de cobre. La pista más ancha, la que llega a varios
   componentes, casi siempre es GND. Pon el multímetro en continuidad (el que pita) y busca qué pin del
   conector pita con esa pista.
3. **V+:** suele ser el pin que llega (a veces pasando por una resistencia) a la pata larga del LED verde y
   del LED infrarrojo. Mide resistencia entre ese pin y GND: debe dar un valor, no 0 (si da 0 es un corto).
4. **Prueba con 5 V:** conecta GND y V+ al GND y 5V del Arduino. Si el LED verde prende o cambia cuando pasas
   una moneda por la ranura, funciona a 5 V. Si no hace nada, prueba con los 12 V del adaptador (solo
   después de estar seguro de cuál es GND y cuál V+). Si algo se calienta, desconecta enseguida.
5. **SEÑAL:** con la tarjeta alimentada, mide el voltaje de los otros dos pines contra GND mientras pasas
   una moneda o un papel por la ranura. El que cambia (por ejemplo de 5 V a 0 V) es la SEÑAL → va a **D2**.
6. Si la señal sube a más de 5 V (por ejemplo 12 V), **no la conectes directo**: pon un divisor (10 kΩ de
   la señal a D2 y 4,7 kΩ de D2 a GND) y cambia `SENSOR_PULLUP` a `0`.
7. Comprueba con `prueba_hardware` que cuente un pulso por cada moneda.

**Plan B:** si la tarjeta no responde, pon en la salida del hopper un sensor infrarrojo de 5 V de los
baratos (de ranura, tipo "sensor de velocidad H206", o de reflexión, tipo TCRT5000 / FC-51): VCC a 5V,
GND a GND y la salida digital a D2. El programa funciona igual.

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
5. Descarga el proyecto: en <https://github.com/gavuok18/prueba-2> botón verde **Code → Download ZIP**
   y descomprímelo. Abre cada `.ino` desde su carpeta (el IDE exige que la carpeta y el archivo se
   llamen igual, y ya vienen así).

### 2. Probar la pantalla

1. Conecta solo la LCD (GND, VCC, SDA→A4, SCL→A5).
2. Abre `pruebas/escaner_i2c/escaner_i2c.ino` y súbelo (botón de la flecha →).
3. Abre el **Monitor Serie** (lupa arriba a la derecha) a **9600 baudios**.
   Anota la dirección que sale: casi siempre `0x27` o `0x3F`.
4. Si la pantalla prende pero no muestra letras, gira el tornillito azul de atrás (contraste).

### 3. Probar teclado, relé y sensor (sin 110 V todavía)

1. Conecta los 6 botones (cada uno a su pin y la cadena de GND al GND junto al pin 13), el relé (VCC y
   GND al ICSP, IN→D7) y, si ya lo identificaste, el sensor (SEÑAL→D2). **El motor sigue desenchufado y
   sin conectar al relé.** Por ahora todo se alimenta del USB.
2. Abre `pruebas/prueba_hardware/prueba_hardware.ino`. Si tu LCD salió en `0x3F`, cámbialo en
   `LCD_DIRECCION`. Súbelo.
3. Pulsa cada botón: la pantalla debe mostrar **su** nombre (`Btn:CONTAR`, `Btn:OK`...). Si sale otro,
   esos dos cables están cruzados.
4. **OK** hace sonar el "clic" del relé (prende/apaga) y **PARAR** lo apaga. Si prende cuando debería
   apagar, cambia `RELE_ACTIVO_BAJO` a `0`.
5. Pasa una moneda por el sensor con la mano y mira el Monitor Serie:
   - Si dice `Sensor en reposo: ALTO` y las monedas suman **bajadas** → deja `FLANCO_SENSOR FALLING`.
   - Si dice `Sensor en reposo: BAJO` y suman **subidas** → usa `FLANCO_SENSOR RISING`.

### 4. Conectar la alimentación y el motor

1. Prepara el cable del adaptador e identifica su + (ver [Tu adaptador](#tu-adaptador-de-12-v-dve-dv-1280-3)).
2. Ajusta el convertidor **antes** de conectarlo al Arduino:
   1. Conecta solo el adaptador a IN+ / IN−.
   2. Gira el tornillito del potenciómetro azul hasta que el display marque **7.5**. Si el display muestra
      el voltaje de entrada, el botoncito del módulo lo cambia a la salida.
   3. Ya ajustado, conecta OUT+ → VIN y OUT− → GND.
3. Si el sensor es de 12 V, conecta su V+ y su GND a los tornillos IN+ e IN− del convertidor.
4. Con el motor **desenchufado**, haz el corte del cable y conéctalo al relé y al interruptor como dice
   [Motor de 110 V](#motor-de-110-v).
5. Revisa que no haya cobre a la vista, enchufa el motor, prende el interruptor y, con `prueba_hardware`
   todavía cargado, pulsa **OK**: el motor arranca y las monedas salen contándose. Debe contar **un pulso
   por moneda**. Si cuenta dos, sube `ANTIRREBOTE_SENSOR_US` en el programa principal.

### 5. Cargar el programa principal

1. Abre `contador_monedas/contador_monedas.ino`.
2. Arriba, en **CONFIGURACIÓN**, pon lo que encontraste en las pruebas: `LCD_DIRECCION`,
   `RELE_ACTIVO_BAJO`, `FLANCO_SENSOR` y `SENSOR_PULLUP`.
3. Súbelo. Al compilar, abajo debe decir algo parecido a *“El sketch usa 18168 bytes (56%)… Las variables
   globales usan 1393 bytes (68%)”* (puede variar unos bytes según la versión) y luego *“Subido”*.
   En la pantalla sale `CONTADOR MONEDAS` y luego el menú.
4. Entra a **4.Prueba hopper** (▼ hasta esa opción y OK): **OK** prende o apaga el motor y la pantalla
   cuenta los pulsos. Echa 10 monedas y verifica que diga 10. **PARAR** sale.

---

## Cómo se usa

**Contar:** `CONTAR` → con ▲ ▼ elige la moneda → `OK` → echa las monedas en la tolva → `OK`.
Para solo 3 segundos después de la última moneda y muestra cantidad, total y acumulado.
`OK` = contar otra tanda del mismo tipo. `PARAR` = volver al menú.

**Entregar:** `ENTREGAR` → elige la moneda con ▲ ▼ → `OK` → pon el monto con ▲ ▼ (arranca en $20.000;
cada toque ±$1.000; mantenido corre solo y a los 2 s va de $10.000 en $10.000) → `OK` → carga el hopper →
`OK`. Para justo en la moneda que completa el monto. Si el hopper se queda sin monedas sale
`Faltan X mon`: recarga y pulsa `OK` para seguir. Al terminar, `OK` repite el mismo monto (sirve para
armar bolsas).

**Menú** (▲ ▼ para moverse, `OK` para entrar, `PARAR` para volver): `1.Contar monedas`,
`2.Entregar monto`, `3.Ver totales` (▲ ▼ pasan por cada moneda y el total general), `4.Prueba hopper`,
`5.Borrar totales` (`OK` = sí, `PARAR` = no).

En la maqueta 3D (`maqueta/maqueta_3d.html`) el teclado del panel funciona igual que el del Arduino:
sirve para practicar antes de armarlo.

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

---

## Ajustes del programa

Todos están al principio de `contador_monedas.ino`:

| Ajuste | Para qué |
|---|---|
| `LCD_DIRECCION` | Dirección de la pantalla (`0x27` o `0x3F`) |
| `RELE_ACTIVO_BAJO` | `1` si el relé se activa con LOW (lo normal), `0` si es al revés |
| `FLANCO_SENSOR` | `FALLING` o `RISING` según el sensor |
| `SENSOR_PULLUP` | `1` activa la resistencia interna del pin D2 (`0` si usas el divisor) |
| `FIN_CONTEO_MS` | Cuánto espera sin monedas para dar por terminado el conteo (3000 = 3 s) |
| `ATASCO_MS` | En una entrega, cuánto espera sin monedas antes de avisar vacío/atasco |
| `ANTIRREBOTE_SENSOR_US` | Súbelo si una moneda cuenta doble |
| `MONTO_INICIAL` | El monto que aparece la primera vez (20000) |
| `PASO_MONTO` / `PASO_MONTO_RAPIDO` | Cuánto suma cada toque de ▲ ▼ (1000) y manteniendo (10000) |
| `PIN_...` | Los pines de cada botón, si prefieres conectarlos en otro orden |

## Si algo falla

| Problema | Qué revisar |
|---|---|
| No aparece ningún puerto en **Herramientas → Puerto** | Instalar el driver CH340; probar otro cable USB (algunos solo cargan, no pasan datos) |
| `LiquidCrystal_I2C.h: No such file or directory` | Falta la librería **LiquidCrystal I2C** de Frank de Brabander (paso 1.4) |
| `avrdude: stk500_recv(): programmer is not responding` | Puerto o placa equivocados, o el Monitor Serie de otro programa tiene el puerto ocupado; desconecta lo que esté en D0/D1 |
| La LCD prende pero no se ven letras | Contraste (tornillito de atrás) y `LCD_DIRECCION` |
| El relé no suena / el Arduino se apaga al conectarlo | 5V y GND del ICSP al revés: mídelos con el multímetro |
| Algo falla a ratos con el motor andando | Un dupont flojo por la vibración: revísalos y pégalos con silicona caliente |
| Un botón hace lo de otro | Cables cruzados: mira qué nombre sale en `prueba_hardware` |
| Un botón no hace nada | Que su otra pata llegue a la cadena de GND; en microswitch de 3 patas, usar COM y NO |
| No cuenta nada | GND común entre sensor y Arduino; pines del sensor bien identificados; probar `RISING` |
| Cuenta doble | Subir `ANTIRREBOTE_SENSOR_US` (por ejemplo a 40000) |
| Se detiene antes de terminar de contar | Subir `FIN_CONTEO_MS` |
| El Arduino se reinicia o la LCD muestra basura al arrancar o parar el motor | Snubber RC (100 Ω + 100 nF X2) entre COM y NO, o un SSR; cables de 110 V lejos de los de señal |
| El relé suena pero el motor no arranca | Interruptor de atrás apagado; el hilo debe ir a **COM** y **NO** (no a NC) |
| Salen monedas de más al entregar | El motor sigue girando por inercia; el programa avisa `Ojo: 1 de mas` |
| Se atascan las monedas | Ajustar el disco o la guía del hopper al tamaño de la moneda |

**Tamaños de las monedas (aprox.):** $100 ≈ 20 mm · $200 ≈ 22 mm · $500 ≈ 24 mm · $1.000 ≈ 27 mm.
Las monedas de la serie anterior tienen otro tamaño: cuéntalas aparte de las nuevas.

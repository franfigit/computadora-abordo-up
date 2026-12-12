# Arquitectura de Software y Hardware: Computadora de Abordo OBD-II (VW Take up! 2019)

## 1. Resumen del Proyecto

Sistema embebido de bajo costo basado en **ESP32-WROOM-32** y pantalla LCD TFT SPI (**ST7789 320x170 en orientación apaisada**) diseñado para funcionar como computadora de abordo suplementaria en un **Volkswagen Take up! 2019 (Motor 1.0 MPI - 3 cilindros, 999 cc, sin MAF)**.

El sistema se comunica de forma inalámbrica mediante **Bluetooth Classic (SPP - Serial Port Profile)** con un transceptor **ELM327 v2.1** conectado al bus **ISO 15765-4 CAN (11-bit ID, 500 kbps)**. Implementa un esquema de **doble modo de operación** (*Normal* y *Racing*) sobre **FreeRTOS Dual-Core** para minimizar la latencia de lectura de RPM y un motor de renderizado optimizado con **Sprites parciales** (sin framebuffer completo) para operar con holgura dentro de los 520 KB de SRAM del WROOM-32.

## 2. Stack Tecnológico y Hardware

### 2.1. Hardware Objetivo

* **Microcontrolador:** ESP32-WROOM-32 (NodeMCU DevKit 38 pines USB-C, Dual-Core Xtensa LX6 @ 240 MHz, 520 KB SRAM, Bluetooth Classic + BLE).
* **Display:** LCD TFT IPS 1.9" **ST7789** configurado en **orientación apaisada / Landscape (`320x170` píxeles, `setRotation(1)` o `3`, RGB565)** conectado por bus **VSPI** a 40 MHz.
* **Interfaz Vehicular:** Escáner OBD-II Bluetooth Classic **ELM327 v2.1** (PIN estándar `1234` o `0000`).
* **Control de Usuario (Botón Único Multifunción):** **1x Pulsador físico** con resistencia `INPUT_PULLUP` (`GPIO 27`) gestionado por máquina de estados (toque corto, doble toque y pulsación larga). No se requieren pulsadores adicionales para navegar entre pantallas o ajustar brillo.
* **Alimentación:** Regulador Buck DC-DC 12V a 5V (o cargador USB-C de auto conectado a toma 12V) + desconexión manual del ELM327 si el vehículo queda detenido >4 días (el clon genérico consume ~30 mA en reposo).

### 2.2. Mapa de Pines Seguro (ESP32-WROOM-32 38 Pines -> ST7789)

*Nota: Se evitan los pines GPIO 6–11 (flash SPI interna), pines solo-entrada GPIO 34–39 para salidas y strapping pins conflictivos al flashear como `GPIO 2`.*

| Señal Display ST7789 | Pin ESP32-WROOM-32 | Función Hardware |
| :--- | :--- | :--- |
| **VCC** | `3V3` | Alimentación lógica 3.3V |
| **GND** | `GND` | Masa común |
| **SCL / SCK** | `GPIO 18` | VSPI Clock (SCLK) |
| **SDA / MOSI** | `GPIO 23` | VSPI Data Out (MOSI) |
| **RES / RST** | `GPIO 4` | Hardware Reset |
| **DC / RS** | `GPIO 16` | Data / Command (evita strapping pin GPIO 2) |
| **CS** | `GPIO 5` | VSPI Chip Select |
| **BLK (Backlight)** | `GPIO 15` | Control PWM de brillo (LEDC: Día 100% / Noche 25%) |
| **Botón Único** | `GPIO 27` | Entrada `INPUT_PULLUP` (Toque corto / largo / doble) |

### 2.3. Dependencias y Librerías (PlatformIO / Arduino Framework)

* `BluetoothSerial` (Nativa del core `arduino-esp32`): Cliente SPP en modo Master para comunicación serial directa con el ELM327.
* `Bodmer/TFT_eSPI` o `lovyan03/LovyanGFX`: Driver gráfico SPI con soporte para `TFT_eSprite` parciales en SRAM y rotación apaisada (`rotation = 1` o `3`).

## 3. Especificación del Protocolo OBD-II (Compatibilidad ELM327 v2.1)

### 3.1. Secuencia de Inicialización AT (Tolerante a Clones v2.1)

Los adaptadores económicos v2.1 suelen rechazar comandos avanzados de temporización (`ATAT2`, `ATST`). Por ello, la secuencia de arranque usa exclusivamente comandos estándar soportados por el firmware v2.1, ignorando respuestas `?` no críticas:

1. `ATZ\r` -> Reinicio de hardware (esperar `500 ms`).
2. `ATE0\r` -> Desactivar eco de comandos (reduce bytes por trama).
3. `ATL0\r` -> Desactivar saltos de línea extra.
4. `ATS0\r` -> Intentar eliminar espacios entre bytes hexadecimales (si devuelve `?`, el parser limpia espacios dinámicamente).
5. `ATSP6\r` -> Fijar protocolo **ISO 15765-4 CAN (11-bit, 500 kbps)** del VW up! evitando el escaneo lento de protocolos.

### 3.2. PIDs Utilizados y Optimización de Latencia (`sufijo 1`)

Todos los comandos Mode 01 incluyen el sufijo `1` (ej. `010C1\r`) para forzar al chip ELM327 v2.1 a retornar inmediatamente tras recibir **1 trama CAN** de la ECU, esquivando el *timeout* fijo de 200 ms del chip económico.

| Parámetro | Comando | Respuesta Esperada | Fórmula de Decodificación | Prioridad |
| :--- | :--- | :--- | :--- | :--- |
| **RPM Motor** | `010C1\r` | `410C[A][B]` | $\text{RPM} = \frac{(A \times 256) + B}{4}$ | Crítica (Ambas) |
| **Temp. Refrigerante** | `01051\r` | `4105[A]` | $T_{agua} = A - 40 \text{ [}^\circ\text{C]}$ | Media / Watchdog |
| **Velocidad** | `010D1\r` | `410D[A]` | $V = A \text{ [km/h]}$ | Media (Normal) |
| **Presión Múltiple (MAP)** | `010B1\r` | `410B[A]` | $P_{MAP} = A \text{ [kPa]}$ | Baja (Normal) |
| **Temp. Aire Admisión (IAT)** | `010F1\r` | `410F[A]` | $T_{IAT} = A - 40 \text{ [}^\circ\text{C]}$ | Baja (Normal) |
| **Voltaje Batería** | `ATRV\r` | `14.1V` | Parseo directo float ASCII | Baja / Apagado |

### 3.3. Cálculo de Consumo Instantáneo en `km/L` (Speed-Density sin MAF)

Dado que el motor 1.0 MPI utiliza sensor MAP en lugar de MAF, el flujo másico de aire ($\dot{m}_{aire}$ en $\text{g/s}$) se estima mediante la ley de gases ideales:

$$
\dot{m}_{aire} = \frac{\text{RPM}}{120} \cdot V_d \cdot \eta_v \cdot \frac{P_{MAP} \cdot M_{aire}}{R \cdot (T_{IAT} + 273.15)}
$$

Donde:
* $V_d = 0.999 \text{ L}$ (cilindrada total).
* $\eta_v \approx 0.85$ (eficiencia volumétrica nominal calibrable).
* $M_{aire} = 28.97 \text{ g/mol}$, $R = 8.314 \text{ J/(mol}\cdot\text{K)}$.

Con relación estequiométrica nafta ($AFR = 14.7$) y densidad ($\rho_{nafta} \approx 745 \text{ g/L}$), se obtiene primero el caudal horario ($\text{L/h}$) y luego el rendimiento principal en **$\text{km/L}$**:

$$
\text{Consumo [L/h]} = \frac{\dot{m}_{aire} \times 3600}{14.7 \times 745}
$$

$$
\text{Consumo [km/L]} = \frac{V\text{ [km/h]}}{\text{Consumo [L/h]}}
$$

* **Guarda de vehículo detenido:** Si $V < 5\text{ km/h}$ o $\text{Consumo [L/h]} \le 0.05$, la pantalla conmuta automáticamente a mostrar el caudal en **`L/h`** (o `--.- km/L`) para evitar divisiones por cero o lecturas de `0.0 km/L` en semáforos.

## 4. Arquitectura de Software (FreeRTOS Dual-Core + Sprites Parciales)

El sistema separa la comunicación Bluetooth Classic (bloqueante en lectura serial) del renderizado SPI en pantalla.

```
+-------------------------------------------------------------------+
|                     ESP32-WROOM-32 (240 MHz)                      |
|                                                                   |
|  +-----------------------------+   +---------------------------+  |
|  |      CORE 0: BT_OBD_Task    |   |    CORE 1: UI_Render_Task |  |
|  |  - BluetoothSerial (Master) |   |  - Lectura estado (Mutex) |  |
|  |  - Scheduler por Modo       |   |  - Interpolación RPM      |  |
|  |  - Parser Hex tolerante     |   |  - Sprites Parciales SPI  |  |
|  +--------------+--------------+   +-------------+-------------+  |
|                 |                                ^                |
|                 v                                |                |
|        +--------------------------------------------------+       |
|        |   VehicleDataStore (Struct protegida por Mutex)  |       |
|        |   - rpm_raw, rpm_timestamp                       |       |
|        |   - coolant_temp, speed_kmh, battery_v           |       |
|        |   - fuel_kml, fuel_lh, map_kpa, iat_temp         |       |
|        |   - current_mode (NORMAL / RACING), alert_flags  |       |
|        +--------------------------------------------------+       |
+-------------------------------------------------------------------+
```

### 4.1. Lógica de Interacción con Botón Único (`GPIO 27`)

Un gestor de eventos (`ButtonManager`) asigna una acción única e inequívoca a cada gesto sobre el pulsador:

| Acción del Usuario | Efecto en el Sistema |
| :--- | :--- |
| **Toque Corto** (`< 400 ms`) | Alterna entre las **sub-vistas** dentro de Modo Normal (Vista 1: *Viaje* con `km/L` y Velocidad vs. Vista 2: *Diagnóstico* con `L/h`, `MAP` y `IAT`). |
| **Pulsación Larga** (`> 900 ms`) | Alterna entre **Modo Normal** (`320x170` completo) y **Modo Racing** (`320x170` tacómetro + `SHIFT!`). |
| **Doble Toque Rápido** (`< 350 ms` entre clics) | Alterna el **Nivel de Brillo PWM** (`Día 100%` / `Noche 25%`) en cualquier modo. |
| **Disparo Automático (Opcional)** | Si está habilitado en `Config.h`, al superar **4.200 RPM** en Modo Normal cambia solo a Modo Racing y regresa al bajar de **2.500 RPM** durante 4 segundos. |

### 4.2. Diseño Visual Apaisado (`320x170 px`) y Shift-Light (Motor 1.0 MPI 75 CV)

El motor **1.0 MPI EA211** entrega su torque máximo (**95 Nm**) entre **3.000 y 4.300 RPM**, potencia máxima (**75 CV**) a **6.200 RPM** y tiene el corte de inyección a **~6.600 RPM**. Para acelerar al máximo sin exigir innecesariamente el motor ni acercarse al corte, el punto óptimo de cambio es **5.700 RPM** (cayendo en la marcha siguiente alrededor de ~3.800 RPM, dentro de la meseta máxima de torque).

#### Layout A: `MODE_NORMAL` (320 × 170 px)

```
+------------------------------------------------------------------+
| [ RPM: 2450 ]  ========================>...............  [ 3ra ] |  <- Alto: 54 px
+--------------------------------+---------------------------------+
|         TEMP AGUA              |            BATERÍA              |
|           89 °C                |            14.2 V               |  <- Alto: 58 px
+--------------------------------+---------------------------------+
|         VELOCIDAD              |            CONSUMO              |
|          78 km/h               |          14.8 km/L              |  <- Alto: 58 px
+--------------------------------+---------------------------------+
```

#### Layout B: `MODE_RACING` + Shift-Light Dinámico (320 × 170 px)

En este modo no se consulta la velocidad (`010D1`), por lo que el bloque derecho se dedica exclusivamente al indicador **`SHIFT!`** para lograr la máxima frecuencia de muestreo de RPM.

```
+------------------------------------------------------------------+
|  =======================================================>......  |  <- Barra RPM (304x44 px)
+----------------------------------------------+-------------------+
|                                              |                   |
|               5740 RPM                       |      SHIFT!       |  <- Alto: 126 px
|        (Fondo cambia según umbral)           |  (Visible >=5200) |
+----------------------------------------------+-------------------+
```

#### Estados de Color de Fondo (Shift-Light en Modo Racing)

1. **Zona Normal (`< 5.200 RPM`):** Fondo Negro (`#000000`), dígitos blancos, barra verde/cian. Bloque derecho apagado (o mostrando texto sutil `READY`).
2. **Zona Pre-Aviso (`5.200 – 5.699 RPM`):** **Fondo Amarillo Intenso (`#FFE600`)**, texto y barra en negro de alto contraste. Bloque derecho muestra `PREP`.
3. **Zona Óptima de Cambio (`5.700 – 5.999 RPM`):** **Fondo Rojo Sólido (`#E60000`)**, texto blanco. Bloque derecho en grande: **`SHIFT!`**. Señal visual periférica para pasar de marcha inmediatamente (~900 RPM antes del corte).
4. **Zona Sobre-Régimen (`>= 6.000 RPM`):** **Fondo Rojo Parpadeante (10 Hz)** + **`SHIFT!`** parpadeante como protección preventiva antes del corte de fábrica (6.600 RPM).

### 4.3. Gestión de Memoria y Sprites Parciales (Sin PSRAM)

Dado que el stack de Bluetooth Classic (`BluetoothSerial`) consume ~110 KB de SRAM y el ESP32-WROOM-32 no posee PSRAM, **queda prohibido alocar un framebuffer de pantalla completa** ($320 \times 170 \times 2\text{ B} = 108.8\text{ KB}$). En su lugar:

1. **Fondo Estático y Cambios de Estado Shift-Light:** Se dibujan directamente sobre el bus SPI únicamente cuando cambia el modo o cuando el estado de color de fondo transiciona (ej. `NORMAL -> AMARILLO -> ROJO`), evitando redibujar toda la pantalla en cada frame.
2. **Sprites Dinámicos Reutilizables (~43 KB totales en SRAM):**
   * `spriteRpmBar` ($304 \times 42\text{ px} \times 2\text{ B} = 25.5\text{ KB}$): Renderiza la barra horizontal de revoluciones en orientación apaisada sin parpadeo.
   * `spriteNumeric` ($180 \times 48\text{ px} \times 2\text{ B} = 17.2\text{ KB}$): Buffer único reutilizado secuencialmente para renderizar los dígitos grandes de RPM, `SHIFT!`, temperatura, velocidad, voltaje y consumo antes de hacer `pushSprite()`.

### 4.4. Máquina de Estados del Scheduler (`BT_OBD_Task` - Core 0)

#### Estado A: `MODE_NORMAL` (Monitoreo Integral)

Ejecuta un ciclo *Round-Robin* ponderado donde las RPM se consultan en cada iteración alternando con un único sensor secundario:

1. Consultar `010C1\r` (RPM) -> Actualizar `VehicleDataStore`.
2. Consultar `SensorSecundario[idx]` -> Actualizar `VehicleDataStore`.
3. `idx = (idx + 1) % 4` (Rotación entre `01051`, `010D1`, `ATRV`, y bloque `010B1`+`010F1`).

#### Estado B: `MODE_RACING` (Baja Latencia / Shift-Light)

Suspende la lectura de sensores secundarios para dedicar el 100% del enlace SPP a las consultas de RPM:

1. Consultar `010C1\r` (RPM) en bucle continuo.
2. **Watchdog Térmico:** Cada `5000 ms`, inyectar una única consulta `01051\r` (Temperatura de refrigerante). Si $T_{agua} \ge 103^\circ\text{C}$, disparar bandera `ALERT_OVERHEAT` (mostrando banner superior `TEMP ALTA!` incluso en Modo Racing).
3. **Watchdog de Motor Apagado:** Si `010C1` devuelve `0 RPM` o `NO DATA` durante más de `5000 ms` consecutivos, inyectar una lectura de `ATRV` cada `5000 ms` para habilitar la detección de apagado y *Deep Sleep* incluso estando en Modo Racing.

### 4.5. Interpolación Visual y Estimador de Marcha (`UI_Render_Task` - Core 1)

* **Interpolación de RPM (60 FPS):**

$$
\text{RPM}_{display}(t) = \text{RPM}_{display}(t-1) + \alpha \cdot \left(\text{RPM}_{raw} - \text{RPM}_{display}(t-1)\right)
$$

  Con $\alpha = 0.50$ en *Modo Racing* y $\alpha = 0.30$ en *Modo Normal*.

* **Estimador de Marcha (Solo en `MODE_NORMAL`, Caja MQ200 VW up! 1.0 MPI):**
  * **Guarda contra división por cero:** Si `speed_kmh < 5` o `rpm_raw < 600`, devolver `'-'` (detenido / ralentí).
  * **Cálculo de relación:** $R = \frac{\text{RPM}}{\text{Velocidad [km/h]}}$.
  * **Bandas de tolerancia ($\pm 10\%$):**
    * **1ra:** $124 \le R \le 152$ (nominal $138$)
    * **2da:** $67 \le R \le 83$ (nominal $75$)
    * **3ra:** $46 \le R \le 56$ (nominal $51$)
    * **4ta:** $34 \le R \le 42$ (nominal $38$)
    * **5ta:** $28 \le R \le 34$ (nominal $31$)
  * **Guarda de embrague pisado / transición:** Si $R$ cae fuera de todas las bandas de tolerancia (ej. embrague presionado o punto muerto en movimiento), mostrar `'-'` (o `'N'`) y aplicar un filtro de estabilidad de `250 ms` antes de cambiar el dígito mostrado.

## 5. Estructura de Directorios Sugerida (PlatformIO)

```
vw-up-obd-dashboard/
├── platformio.ini              # Configuración esp32dev (WROOM-32), TFT_eSPI / LovyanGFX
├── include/
│   ├── Config.h                # Pines VSPI ST7789 (DC=GPIO16), rotación apaisada, MAC ELM327, umbrales 5200/5700 RPM
│   ├── VehicleData.h           # Estructura compartida (fuel_kml, fuel_lh), enums de modo/shift-light y Mutex
│   └── ObdParser.h             # Decodificación HEX tolerante a espacios y cálculo Speed-Density (km/L y L/h)
├── src/
│   ├── main.cpp                # Inicialización hardware, ButtonManager (1 botón) y tareas FreeRTOS
│   ├── BtObdManager.cpp        # Conexión BluetoothSerial Master, comandos AT, Scheduler y Watchdogs
│   ├── DisplayManager.cpp      # Layouts apaisados 320x170, Shift-Light ('SHIFT!') y Sprites parciales (~43 KB)
│   └── PowerManager.cpp        # Control PWM backlight (Día/Noche) y Deep Sleep por caída de tensión
└── test/
    └── test_obd_parser.cpp     # Tests unitarios de tramas ELM327 v2.1, Speed-Density y bandas de marcha
```

## 6. Gestión de Energía y Reconexión

1. **Reconexión Automática:** Si se cae el enlace SPP (ej. al dar arranque al motor), `BtObdManager` reintenta `SerialBT.connect()` cada `2500 ms` en Core 0 sin congelar la interfaz en Core 1 (mostrando indicador `OBD: RECONECTANDO...`).
2. **Detección de Motor Apagado (en ambos modos):** Si el voltaje reportado por `ATRV` (consultado en el ciclo normal o por el *Watchdog de Motor Apagado* en Modo Racing cuando `RPM == 0`) cae por debajo de `12.6 V` durante más de `30 segundos` consecutivos, el display atenúa el backlight PWM al 10% y tras `60 segundos` entra en `esp_deep_sleep_start()`, despertando por interrupción externa en `GPIO 27` (el mismo pulsador único).
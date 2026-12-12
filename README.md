# Computadora de Abordo OBD-II (VW Take up! 2019)

Firmware para **ESP32-WROOM-32** + pantalla **ST7789 1.9" (320x170)** + adaptador **ELM327 v2.1 Bluetooth Classic SPP** + **botón único** (`GPIO 27`).

## Compilar y flashear con Arduino IDE

1. **Abrir el sketch:**
   Abrí `computadora_abordo/computadora_abordo.ino` desde **Arduino IDE** (`Archivo -> Abrir...`).

2. **Instalar soporte ESP32:**
   - En *Gestor de placas*, instalá **esp32** (by Espressif Systems).
   - Seleccioná la placa **ESP32 Dev Module** (velocidad de subida `921600` o `115200`, Partition Scheme `Default 4MB with spiffs`).

3. **Instalar y configurar `TFT_eSPI`:**
   - Desde *Gestor de bibliotecas*, instalá **TFT_eSPI** (`2.5.43` o superior).
   - Copiá el contenido de [`docs/TFT_eSPI_User_Setup.h`](docs/TFT_eSPI_User_Setup.h) dentro del archivo `User_Setup.h` de la librería `TFT_eSPI` (por ejemplo `~/Arduino/libraries/TFT_eSPI/User_Setup.h` en Linux o `Documentos\Arduino\libraries\TFT_eSPI\User_Setup.h` en Windows).
   - *Nota:* `BluetoothSerial` y `esp_sleep` ya vienen incluidos con el core ESP32.

4. **Compilar y subir:**
   Conectá la ESP32 por USB, elegí el puerto serie y presioná **Subir**.

## Conexión de pines (ESP32-WROOM-32)

| Señal | GPIO | Notas |
| --- | --- | --- |
| `SCK` | `18` | VSPI Clock |
| `MOSI` | `23` | VSPI MOSI |
| `CS` | `5` | Chip Select |
| `RST` | `4` | Reset |
| `DC` | `16` | Data / Command |
| `BLK` | `15` | Backlight PWM (LEDC) |
| `BTN` | `27` | Botón único (`INPUT_PULLUP` a GND) + Wake Deep Sleep |

## Tests unitarios nativos (host)

```bash
for t in \
  "test/test_scaffold.cpp" \
  "test/test_obd_parser.cpp computadora_abordo/ObdParser.cpp" \
  "test/test_speed_density.cpp computadora_abordo/SpeedDensity.cpp" \
  "test/test_gear_estimator.cpp computadora_abordo/GearEstimator.cpp" \
  "test/test_normal_scheduler.cpp computadora_abordo/NormalScheduler.cpp" \
  "test/test_button_manager.cpp computadora_abordo/ButtonManager.cpp computadora_abordo/PowerManager.cpp" \
  "test/test_racing_mode.cpp computadora_abordo/RacingScheduler.cpp computadora_abordo/AutoRacingSwitcher.cpp computadora_abordo/ShiftLight.cpp" \
  "test/test_power_manager.cpp computadora_abordo/PowerManager.cpp computadora_abordo/RacingScheduler.cpp"; do
  g++ -std=c++17 -Wall -Wextra -Werror -pthread -Icomputadora_abordo $t -o /tmp/test_runner && /tmp/test_runner
done
```

// Copiar este contenido en:
//   ~/Arduino/libraries/TFT_eSPI/User_Setup.h
// (en Windows: Documentos\Arduino\libraries\TFT_eSPI\User_Setup.h)
// reemplazando o comentando cualquier otro driver / pinout activo.

#define USER_SETUP_INFO "VW_UP_ST7789_320x170"

// Compatibilidad con arduino-esp32 >= 4.x (ESP-IDF 6), donde VSPI_HOST/HSPI_HOST fueron removidos
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 4)
  #ifndef VSPI_HOST
    #define VSPI_HOST SPI3_HOST
  #endif
  #ifndef HSPI_HOST
    #define HSPI_HOST SPI2_HOST
  #endif
#endif

#define ST7789_DRIVER

#define TFT_WIDTH  170
#define TFT_HEIGHT 320

#define TFT_MOSI 23
#define TFT_SCLK 18
#define TFT_CS    5
#define TFT_DC   16
#define TFT_RST   4
#define TFT_BL   15
#define TFT_BACKLIGHT_ON HIGH

#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_FONT6
#define LOAD_FONT7
#define LOAD_GFXFF
#define SMOOTH_FONT

#define SPI_FREQUENCY 40000000

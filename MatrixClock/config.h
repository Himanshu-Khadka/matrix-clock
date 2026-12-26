// Matrix clock: pins and fixed limits. Everything else is set on the clock's web page.
// Board: ESP32-C3 Super Mini. The pins match matrix-clock-wiring.pdf.
#pragma once

#define FW_VERSION "1.1"   // the build number from version.h comes after it

// Updates need two copies of the program in the flash, and this one is too big for most of the other schemes.
#if defined(ARDUINO_PARTITION_default) || defined(ARDUINO_PARTITION_no_ota) || defined(ARDUINO_PARTITION_huge_app) || defined(ARDUINO_PARTITION_minimal)
#error "In the Arduino IDE pick Tools > Board > MakerGO ESP32 C3 SuperMini, then Tools > Partition Scheme > Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)"
#endif

// ----- 8x32 matrix (four MAX7219 chips) -----
#define PIN_MATRIX_DIN   6
#define PIN_MATRIX_CS    10
#define PIN_MATRIX_CLK   4
#define MATRIX_SPI_HZ    1000000   // slow on purpose: the matrix gets 3.3 V signals on a 5 V supply

// ----- MAX98357A amplifier -----
#define PIN_AMP_DIN      5
#define PIN_AMP_BCLK     7
#define PIN_AMP_LRC      20

// ----- TTP223 touch sensors, high while touched (pads A and B left open) -----
#define PIN_TOUCH_1      3
#define PIN_TOUCH_2      1
#define PIN_TOUCH_3      0
#define TOUCH_ACTIVE     HIGH

// ----- Restart button, between GPIO 8 and GND -----
// GPIO 8 also has the board's blue LED on it, so the LED lights while the button is held.
// Never set this pin as an output: pressing the button would short it to GND.
#define PIN_RESTART      8

// ----- Limits that keep one USB cable enough for everything -----
#define MAX_BRIGHTNESS   8         // the matrix goes to 15, which pulls far more current
#define MAX_LOUDNESS     0.60f     // share of full scale at volume 100

// ----- Timing -----
#define FRAME_MS             33UL
#define BUTTON_DEBOUNCE_MS   30UL
#define TOUCH_HOLD_MS        700UL
#define WIFI_TIMEOUT_MS      20000UL
#define WIFI_RETRY_MS        60000UL
#define WEATHER_EVERY_MS     (15UL * 60UL * 1000UL)
#define WEATHER_RETRY_MS     (60UL * 1000UL)
#define WEATHER_STALE_S      (3L * 3600L)     // older than this: hide it
#define UPDATE_FIRST_MS      (60UL * 1000UL)            // first look for a new version after this
#define UPDATE_EVERY_MS      (60UL * 60UL * 1000UL)     // and then once an hour
#define UPDATE_TRIAL_MS      (45UL * 1000UL)            // a new version must run this long, and be online
#define UPDATE_GIVE_UP_MS    (10UL * 60UL * 1000UL)     // or it is undone after this
#define UPDATE_CLEAR_S       600                        // no update this close to the next alarm
#define MAX_FIRMWARE         0x1E0000                   // half of the flash, as "Minimal SPIFFS" divides it
#define RING_LIMIT_MS        (10UL * 60UL * 1000UL)   // stops ringing by itself after this

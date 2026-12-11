#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <RadioLib.h>
#include "SSD1306Wire.h"

// Pines Heltec WiFi LoRa 32 V3 (HTIT-WB32LAF)
#define PIN_PRG         0
#define PIN_VEXT        36
#define PIN_OLED_SDA    17
#define PIN_OLED_SCL    18
#define PIN_OLED_RST    21
#define PIN_LED         35

#define PIN_LORA_NSS    8
#define PIN_LORA_SCK    9
#define PIN_LORA_MOSI   10
#define PIN_LORA_MISO   11
#define PIN_LORA_RST    12
#define PIN_LORA_BUSY   13
#define PIN_LORA_DIO1   14

// Tiempo de pulsacion larga en PRG para apagar (ms)
#define POWER_OFF_HOLD_MS   2000
// Intervalo entre envios (ms)
#define TX_INTERVAL_MS      30000

// ============================================================================
// CREDENCIALES TTN (US915 FSB 1 - LoRaWAN 1.0.4)
// Reemplazar con los valores generados en The Things Network Console
// ============================================================================
uint64_t joinEUI = 0x0000000000000000ULL;
uint64_t devEUI  = 0xACA704FFFE092F5CULL;

uint8_t appKey[] = {
  0x73, 0x89, 0x18, 0x74, 0x7F, 0xA1, 0x45, 0x91,
  0xB4, 0xD8, 0xC6, 0x95, 0xAA, 0x57, 0x58, 0x25
};
uint8_t nwkKey[] = {
  0x73, 0x89, 0x18, 0x74, 0x7F, 0xA1, 0x45, 0x91,
  0xB4, 0xD8, 0xC6, 0x95, 0xAA, 0x57, 0x58, 0x25
};
// ============================================================================

SPIClass loraSPI(HSPI);
SX1262 radio = new Module(PIN_LORA_NSS, PIN_LORA_DIO1, PIN_LORA_RST, PIN_LORA_BUSY, loraSPI);

// US915 Sub-banda 1 (FSB 1: canales 0 al 7, 902.3 - 903.7 MHz)
LoRaWANNode node(&radio, &US915, 1);

SSD1306Wire display(0x3C, PIN_OLED_SDA, PIN_OLED_SCL, GEOMETRY_128_64);

uint32_t uplinkCounter = 0;
bool isJoined = false;

void vextOn() {
  pinMode(PIN_VEXT, OUTPUT);
  digitalWrite(PIN_VEXT, LOW); // LOW enciende Vext en Heltec V3
}

void vextOff() {
  pinMode(PIN_VEXT, OUTPUT);
  digitalWrite(PIN_VEXT, HIGH); // HIGH apaga Vext en Heltec V3
}

void showScreen(const String& l1, const String& l2 = "", const String& l3 = "", const String& l4 = "") {
  display.clear();
  display.setFont(ArialMT_Plain_10);
  display.drawString(0, 0, l1);
  display.drawString(0, 16, l2);
  display.drawString(0, 32, l3);
  display.drawString(0, 48, l4);
  display.display();
}

void enterDeepSleep() {
  Serial.println("\n[PWR] Apagando sistema (Deep Sleep)...");
  showScreen("Apagando equipo...", "Suelte el boton PRG", "Modo bajo consumo");

  // Apagar radio SX1262 y LED
  radio.sleep(false);
  digitalWrite(PIN_LED, LOW);

  // Esperar a que el usuario suelte el boton PRG (GPIO 0 vuelve a HIGH)
  while (digitalRead(PIN_PRG) == LOW) {
    delay(20);
  }
  delay(150);

  // Cortar alimentacion del OLED (Vext)
  display.displayOff();
  vextOff();

  // Desactivar wakeup para que no se encienda accidentalmente;
  // para encender de nuevo, presionar RST.
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_deep_sleep_start();
}

void checkPowerButton() {
  if (digitalRead(PIN_PRG) == LOW) {
    unsigned long t0 = millis();
    while (digitalRead(PIN_PRG) == LOW) {
      unsigned long elapsed = millis() - t0;
      if (elapsed >= POWER_OFF_HOLD_MS) {
        enterDeepSleep();
      }
      if (elapsed > 300) {
        int pct = min(100, (int)((elapsed * 100) / POWER_OFF_HOLD_MS));
        showScreen("Mantenga PRG para", "apagar el nodo...", "Progreso: " + String(pct) + "%");
      }
      delay(20);
    }
  }
}

void delayWithButtonCheck(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    checkPowerButton();
    delay(50);
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(PIN_PRG, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);

  // Encender Vext y resetear OLED
  vextOn();
  delay(50);
  pinMode(PIN_OLED_RST, OUTPUT);
  digitalWrite(PIN_OLED_RST, LOW);
  delay(20);
  digitalWrite(PIN_OLED_RST, HIGH);
  delay(20);

  display.init();
  display.flipScreenVertically();
  showScreen("Heltec V3 LoRaWAN", "US915 FSB1 (Ch 0-7)", "Iniciando radio...", "Hold PRG 2s = Apagar");

  Serial.println("\n=== Heltec V3 LoRaWAN US915 FSB1 ===");

  // Inicializar SPI y SX1262
  loraSPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_NSS);
  int16_t state = radio.begin();
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("[ERR] radio.begin() fallo: %d\n", state);
    showScreen("Error SX1262!", "Codigo: " + String(state));
    while (true) {
      checkPowerButton();
      delay(100);
    }
  }

  // Configurar OTAA en LoRaWAN 1.0.4 (en 1.0.x nwkKey = appKey)
  state = node.beginOTAA(joinEUI, devEUI, nwkKey, appKey);
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("[ERR] beginOTAA fallo: %d\n", state);
    showScreen("Error beginOTAA!", "Codigo: " + String(state));
    while (true) {
      checkPowerButton();
      delay(100);
    }
  }
}

void loop() {
  checkPowerButton();

  if (!isJoined) {
    Serial.println("[LoRa] Enviando Join OTAA (FSB1)...");
    showScreen("Conectando a TTN...", "US915 Sub-banda 1", "Join OTAA...", "Hold PRG 2s = Apagar");

    int16_t state = node.activateOTAA();
    if (state == RADIOLIB_LORAWAN_NEW_SESSION || state == RADIOLIB_ERR_NONE) {
      isJoined = true;
      Serial.println("[LoRa] JOIN EXITOSO!");
      showScreen("TTN Conectado!", "Join OTAA OK", "Listo para TX", "Hold PRG 2s = Apagar");
      delayWithButtonCheck(2000);
    } else {
      Serial.printf("[LoRa] Join fallido (%d). Reintentando...\n", state);
      showScreen("Join fallido: " + String(state), "Reintentando en 10s", "Hold PRG 2s = Apagar");
      delayWithButtonCheck(10000);
      return;
    }
  }

  // Enviar paquete de prueba (contador de 4 bytes)
  uplinkCounter++;
  uint8_t payload[4];
  payload[0] = (uplinkCounter >> 24) & 0xFF;
  payload[1] = (uplinkCounter >> 16) & 0xFF;
  payload[2] = (uplinkCounter >> 8) & 0xFF;
  payload[3] = uplinkCounter & 0xFF;

  Serial.printf("[LoRa] Enviando uplink #%lu...\n", uplinkCounter);
  showScreen("TTN Conectado", "Enviando TX #" + String(uplinkCounter), "Frec: US915 FSB1", "Hold PRG 2s = Apagar");
  digitalWrite(PIN_LED, HIGH);

  int16_t state = node.sendReceive(payload, sizeof(payload));
  digitalWrite(PIN_LED, LOW);

  if (state >= RADIOLIB_ERR_NONE) {
    Serial.printf("[LoRa] TX #%lu OK (code %d)\n", uplinkCounter, state);
    showScreen("TTN Conectado", "TX #" + String(uplinkCounter) + " OK", "RSSI: " + String(radio.getRSSI(), 1) + " dBm", "Hold PRG 2s = Apagar");
  } else {
    Serial.printf("[LoRa] Error en TX #%lu: %d\n", uplinkCounter, state);
    showScreen("TTN Conectado", "TX #" + String(uplinkCounter) + " Err: " + String(state), "Reintento en 30s", "Hold PRG 2s = Apagar");
  }

  delayWithButtonCheck(TX_INTERVAL_MS);
}

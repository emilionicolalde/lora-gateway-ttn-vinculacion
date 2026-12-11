# Integración de Gateway LoRaWAN Microchip DV164140-2 a The Things Network (TTN) y Compatibilidad Multi-Nodo

**Universidad de Cuenca — Facultad de Ingeniería (Proyecto de Vinculación)**  
**Autores:** Emilio Nicolalde y Diego Portilla

Este repositorio documenta y contiene los archivos de configuración, firmware de prueba, registros de telemetría y reporte técnico en LaTeX para la puesta en marcha del **Microchip LoRa Technology Evaluation Kit 900 (`DV164140-2`)** en **The Things Network (TTN v3, clúster `nam1`)**, así como la validación de interoperabilidad abierta con un nodo **Heltec WiFi LoRa 32 V3 (`HTIT-WB32LAF`)**.

---

## Estructura del Repositorio

```text
.
├── docs/
│   ├── Reporte_Gateway_LoRaWAN_TTN.tex   # Fuente LaTeX del informe técnico (compilable con Tectonic)
│   └── Reporte_Gateway_LoRaWAN_TTN.pdf   # Informe técnico compilado
├── gateway/
│   ├── config.json                       # Configuración final lista para microSD del Gateway Microchip
│   └── config.json.original              # Respaldo del archivo original de fábrica
├── firmware/
│   └── Heltec_V3_TTN/                    # Proyecto PlatformIO (ESP32-S3 + SX1262 con RadioLib)
│       ├── platformio.ini
│       └── src/main.cpp
├── logs/
│   ├── microchip-lora-gw-900_live_data.json   # Telemetría Live Data del Gateway en TTN
│   └── pruebas-vinculacion_live_data.json     # Telemetría Live Data del End Device Heltec V3 (OTAA + ADR)
└── backups/                              # Respaldos locales (los binarios .bin se excluyen del control de versiones)
```

---

## Resumen Técnico

### 1. Gateway Microchip `DV164140-2` (915 MHz)
* **Almacenamiento:** El firmware del gateway reside en la memoria flash interna del PIC32MZ; la tarjeta microSD únicamente contiene el archivo de configuración [`gateway/config.json`](gateway/config.json).
* **Correcciones aplicadas:**
  * Se corrigió `gw_if_mode` a `"dhcp"` (evitando el *typo* `"dchp"` presente en la plantilla comentada del fabricante).
  * Se asignó un **Gateway EUI** único (`0004A3FFFE355319`) para resolver la colisión global en TTN con el ID de fábrica.
  * Se apuntó `server_ip` directamente a la IPv4 del clúster de Norteamérica (`54.219.100.33`, puerto UDP `1700`).
* **Banda real verificada:** El concentrador Semtech SX1301 del kit opera en **US915 Sub-banda 1 (FSB 1, canales 0–7: 902.3–903.7 MHz)** con Sync Word público `0x34`.

### 2. Interoperabilidad con Heltec WiFi LoRa 32 V3 (`HTIT-WB32LAF`)
* **Hardware:** ESP32-S3FN8 + transceptor Semtech **SX1262** (`NSS=8`, `DIO1=14`, `RST=12`, `BUSY=13`) + OLED SSD1306.
* **Firmware:** Implementado en PlatformIO con **RadioLib** (`firmware/Heltec_V3_TTN/src/main.cpp`), restringido a **US915 Sub-banda 1 (FSB 1)** en modo OTAA (LoRaWAN 1.0.4).
* **Gestión de energía (Deep Sleep):** Mantener presionado el botón superior **`PRG` (`GPIO0`) durante 2 segundos** duerme el radio SX1262, corta la alimentación `Vext` (`GPIO36`) de la pantalla OLED y pone el ESP32-S3 en `esp_deep_sleep_start()` (~10–15 µA). Para encender nuevamente se presiona `RST`.
* **Validación en TTN (`nam1`):** Join OTAA exitoso, envío de uplinks consecutivos (`f_cnt` 0–3) y ajuste automático de **ADR** de `SF10` a `SF7` con RSSI alrededor de `-30 dBm` y SNR positivo (`+9.3` a `+13.3 dB`).

---

## Compilación y Uso Rápido

### Compilar el reporte PDF localmente
```bash
cd docs
tectonic Reporte_Gateway_LoRaWAN_TTN.tex
```

### Compilar y subir el firmware del Heltec V3
1. Registra tu dispositivo en **TTN Console (`nam1`)** con plan de frecuencias **`United States 902-928 MHz, FSB 1`**.
2. Actualiza `joinEUI`, `devEUI`, `appKey` y `nwkKey` en [`firmware/Heltec_V3_TTN/src/main.cpp`](firmware/Heltec_V3_TTN/src/main.cpp).
3. Compila y sube con PlatformIO:
   ```bash
   cd firmware/Heltec_V3_TTN
   pio run --target upload --upload-port /dev/ttyUSB0
   ```

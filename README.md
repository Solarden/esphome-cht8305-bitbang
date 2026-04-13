# ESPHome CHT8305 Bitbang I2C + IR Blaster for Kmeasion YK06

Custom ESPHome external component enabling the CHT8305 temperature & humidity sensor on BK7231N devices where hardware I2C is unavailable. Developed for the **Kmeasion YK06 WiFi IR Blaster** but works with any BK7231N device using a CHT8305 sensor on arbitrary GPIO pins.

## The Problem

The BK7231N QFN32 chip (used in many cheap Tuya IR blasters) does not support hardware I2C in ESPHome/LibreTiny. The standard `i2c:` component rejects all pin combinations with *"This pin mode is not supported"*. This means the onboard CHT8305 temperature/humidity sensor — which works fine with the original Tuya firmware — becomes inaccessible after flashing ESPHome.

## The Solution

A custom ESPHome external component (`cht8305_bitbang`) that implements **software (bitbang) I2C** using direct Arduino `digitalWrite`/`digitalRead` calls, completely bypassing ESPHome's I2C pin validation. This enables reading the CHT8305 sensor on any GPIO pin the chip physically supports.

## Hardware: Kmeasion YK06 IR Blaster

| Component | GPIO Pin |
|-----------|----------|
| IR Transmitter | P8 |
| IR Receiver | P24 |
| CHT8305 SDA | P6 |
| CHT8305 SCL | P26 |
| Status LED | P9 |
| Button (shared with SDA) | P6 |

**Chip:** BK7231N QFN32 (not a module — bare chip soldered to PCB)

### Important Notes

- **USB-C Power:** The YK06 board lacks a USB-C Power Delivery negotiation chip. It will only work with **simple 5V chargers** (no PD/QC). Smart chargers that negotiate voltage will output ~1.5V which is insufficient. This is not a defect — it's a design limitation.
- **Button vs Sensor:** P6 is shared between the physical button and CHT8305 SDA. When using the temperature sensor, the physical button is unavailable. This is an acceptable tradeoff since the button has no practical use with custom firmware.

## GPIO Discovery Process

The GPIO pinout was discovered through a combination of:
1. **IR Receiver (P24):** Found by trial and error — tested P7, P8, P24 until signals appeared in ESPHome logs
2. **IR Transmitter (P8):** Verified with phone camera (IR LEDs visible in camera when transmitting)
3. **CHT8305 SDA/SCL (P6/P26):** Discovered by flashing OpenBeken firmware (which supports software I2C), configuring CHT8305 driver on various pin pairs, and scanning until the sensor responded. Reference device found on [Elektroda.com](https://www.elektroda.com/rtvforum/topic3964328.html) confirmed P6=SDA, P26=SCL.

## Installation

### 1. Clone or copy the component

Copy the `components/cht8305_bitbang/` folder into your ESPHome project directory:

```
your_project/
├── your-device.yaml
└── components/
    └── cht8305_bitbang/
        ├── __init__.py
        ├── sensor.py
        └── cht8305_bitbang.h
```

### 2. Add to your YAML

```yaml
external_components:
  - source:
      type: local
      path: components

cht8305_bitbang:
  sda_pin: 6    # GPIO number (not Pxx format)
  scl_pin: 26
  update_interval: 60s

sensor:
  - platform: cht8305_bitbang
    temperature:
      name: "Temperature"
    humidity:
      name: "Humidity"
```

### 3. Or use directly from GitHub

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/Solarden/esphome-cht8305-bitbang
      ref: main
    components: [cht8305_bitbang]
```

## Full Example YAML (YK06 IR Blaster)

See [ir-blaster-yk06.yaml](ir-blaster-yk06.yaml) for a complete configuration including:
- CHT8305 temperature & humidity sensor
- IR transmitter and receiver
- 18 pre-mapped NEC IR buttons for LED strip control
- Web server for local control
- Home Assistant native API integration

## How It Works

The component implements I2C communication entirely in software:

1. **GPIO Control:** Uses `pinMode(INPUT_PULLUP)` for high state (open-drain emulation) and `pinMode(OUTPUT) + digitalWrite(LOW)` for low state
2. **Bit Banging:** Manually clocks SDA/SCL lines at ~100kHz following the I2C protocol specification
3. **CHT8305 Protocol:** Writes register address 0x00 to trigger measurement, waits 20ms, then reads 4 bytes (2 temperature + 2 humidity)
4. **Conversion:** Temperature = `(raw / 65535) × 165 − 40` °C, Humidity = `(raw / 65535) × 100` %

The approach bypasses ESPHome's I2C pin validation entirely — it never touches the `i2c:` component. This means it works on **any GPIO pin** the BK7231N can physically toggle, regardless of whether ESPHome considers it "I2C capable."

## Flashing Guide

### Initial Flash (from Tuya firmware)

1. Open the YK06 enclosure (3 clips)
2. Solder wires to TX1, RX1, GND, 3.3V, and CEN pads
3. Connect CP2102 USB-UART adapter: TX→RX, RX→TX, GND→GND
4. Power with external 3.3V (e.g., Raspberry Pi GPIO pin 1) — **not from USB-C**
5. Backup original firmware: `ltchiptool flash read -d /dev/cu.usbserial-0001 bk7231n backup.bin`
6. Compile: `esphome compile ir-blaster-yk06.yaml`
7. Flash: `ltchiptool flash write -d /dev/cu.usbserial-0001 firmware.uf2`
8. During flash, short CEN to GND momentarily to enter bootloader

### Subsequent Updates

Once ESPHome is running, use OTA:
```bash
esphome run ir-blaster-yk06.yaml  # Select "Over The Air"
```

## Compatibility

- **Tested on:** BK7231N QFN32 (Kmeasion YK06)
- **Sensor:** CHT8305 (should also work with CHT8310 — same register layout)
- **ESPHome:** 2026.3.3+
- **LibreTiny:** v1.12.1+

Other BK7231N-based Tuya IR blasters with CHT8305 sensors likely have similar pinouts. Known similar devices:
- AVATTO S06 / S08 / S08Pro
- Generic Tuya IR blaster with temp/humidity (AliExpress)

## Contributing

Found a bug? Have another device with CHT8305 on BK7231N? Open an issue or PR!

## License

MIT License — see [LICENSE](LICENSE).

## Acknowledgments

- [LibreTiny](https://github.com/libretiny-eu/libretiny) — ESPHome platform for BK7231N
- [OpenBeken](https://github.com/openshwprojects/OpenBK7231T_App) — used for GPIO discovery
- [Elektroda.com community](https://www.elektroda.com/) — invaluable teardown database
- [ltchiptool](https://github.com/libretiny-eu/ltchiptool) — flashing tool

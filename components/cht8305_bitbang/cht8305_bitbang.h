#pragma once

#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/core/log.h"
#include <Arduino.h>

namespace esphome {
namespace cht8305_bitbang {

static const char *const TAG = "cht8305_bitbang";

class CHT8305BitbangComponent : public PollingComponent {
 public:
  CHT8305BitbangComponent(uint8_t sda_pin, uint8_t scl_pin)
      : sda_pin_(sda_pin), scl_pin_(scl_pin) {}

  void set_temperature_sensor(sensor::Sensor *s) { temperature_sensor_ = s; }
  void set_humidity_sensor(sensor::Sensor *s) { humidity_sensor_ = s; }

  void setup() override {
    ESP_LOGCONFIG(TAG, "Setting up CHT8305 bitbang I2C on SDA=P%d, SCL=P%d",
                  sda_pin_, scl_pin_);

    sda_high();
    scl_high();
    delayMicroseconds(100);

    // A probe that fails at boot must not mark the component failed: that stops every update()
    // until the next reboot, so a sensor that is slow to power up would stay silent for good.
    if (!probe_()) {
      ESP_LOGW(TAG, "CHT8305 not found on P%d/P%d, probing again on each update", sda_pin_, scl_pin_);
      this->status_set_warning();
    }
  }

  void update() override {
    if (!found_) {
      if (!probe_())
        return;

      this->status_clear_warning();
    }

    if (!write_register_(0x00)) {
      ESP_LOGW(TAG, "Failed to trigger measurement");
      return;
    }

    delay(20);

    uint8_t data[4] = {0};
    if (!read_bytes_(data, 4)) {
      ESP_LOGW(TAG, "Failed to read sensor data");
      return;
    }

    uint16_t raw_temp = (data[0] << 8) | data[1];
    uint16_t raw_hum = (data[2] << 8) | data[3];

    float temperature = (float(raw_temp) / 65535.0f) * 165.0f - 40.0f;
    float humidity = (float(raw_hum) / 65535.0f) * 100.0f;
    if (humidity > 100.0f) humidity = 100.0f;
    if (humidity < 0.0f) humidity = 0.0f;

    ESP_LOGD(TAG, "Temperature=%.1f°C, Humidity=%.1f%%", temperature, humidity);

    if (temperature_sensor_ != nullptr)
      temperature_sensor_->publish_state(temperature);
    if (humidity_sensor_ != nullptr)
      humidity_sensor_->publish_state(humidity);
  }

  void dump_config() override {
    ESP_LOGCONFIG(TAG, "CHT8305 Bitbang I2C:");
    ESP_LOGCONFIG(TAG, "  SDA: P%d", sda_pin_);
    ESP_LOGCONFIG(TAG, "  SCL: P%d", scl_pin_);
    ESP_LOGCONFIG(TAG, "  Address: 0x40");
    LOG_SENSOR("  ", "Temperature", temperature_sensor_);
    LOG_SENSOR("  ", "Humidity", humidity_sensor_);
  }

  float get_setup_priority() const override { return setup_priority::DATA; }

 protected:
  uint8_t sda_pin_;
  uint8_t scl_pin_;
  sensor::Sensor *temperature_sensor_{nullptr};
  sensor::Sensor *humidity_sensor_{nullptr};
  bool found_{false};

  bool probe_() {
    uint8_t data[2] = {0};
    if (!read_register_(0xFE, data, 2))
      return false;

    ESP_LOGI(TAG, "CHT8305 found, manufacturer ID 0x%04X", (data[0] << 8) | data[1]);
    found_ = true;
    return true;
  }

  static const uint8_t ADDR = 0x40;
  static const int DLY = 5;

  void sda_high() { pinMode(sda_pin_, INPUT_PULLUP); }
  void sda_low()  { pinMode(sda_pin_, OUTPUT); digitalWrite(sda_pin_, LOW); }
  void scl_high() { pinMode(scl_pin_, INPUT_PULLUP); }
  void scl_low()  { pinMode(scl_pin_, OUTPUT); digitalWrite(scl_pin_, LOW); }

  void i2c_start_() {
    sda_high(); scl_high(); delayMicroseconds(DLY);
    sda_low(); delayMicroseconds(DLY);
    scl_low(); delayMicroseconds(DLY);
  }

  void i2c_stop_() {
    sda_low(); delayMicroseconds(DLY);
    scl_high(); delayMicroseconds(DLY);
    sda_high(); delayMicroseconds(DLY);
  }

  bool i2c_write_byte_(uint8_t b) {
    for (int i = 7; i >= 0; i--) {
      if (b & (1 << i)) sda_high(); else sda_low();
      delayMicroseconds(DLY);
      scl_high(); delayMicroseconds(DLY);
      scl_low(); delayMicroseconds(DLY);
    }
    sda_high(); delayMicroseconds(DLY);
    scl_high(); delayMicroseconds(DLY);
    bool ack = !digitalRead(sda_pin_);
    scl_low(); delayMicroseconds(DLY);
    return ack;
  }

  uint8_t i2c_read_byte_(bool send_ack) {
    uint8_t b = 0;
    sda_high();
    for (int i = 7; i >= 0; i--) {
      scl_high(); delayMicroseconds(DLY);
      if (digitalRead(sda_pin_)) b |= (1 << i);
      scl_low(); delayMicroseconds(DLY);
    }
    if (send_ack) sda_low(); else sda_high();
    delayMicroseconds(DLY);
    scl_high(); delayMicroseconds(DLY);
    scl_low(); delayMicroseconds(DLY);
    sda_high();
    return b;
  }

  bool write_register_(uint8_t reg) {
    i2c_start_();
    if (!i2c_write_byte_((ADDR << 1) | 0)) { i2c_stop_(); return false; }
    if (!i2c_write_byte_(reg)) { i2c_stop_(); return false; }
    i2c_stop_();
    return true;
  }

  bool read_bytes_(uint8_t *data, uint8_t len) {
    i2c_start_();
    if (!i2c_write_byte_((ADDR << 1) | 1)) { i2c_stop_(); return false; }
    for (uint8_t i = 0; i < len; i++)
      data[i] = i2c_read_byte_(i < len - 1);
    i2c_stop_();
    return true;
  }

  bool read_register_(uint8_t reg, uint8_t *data, uint8_t len) {
    if (!write_register_(reg)) return false;
    delayMicroseconds(50);
    return read_bytes_(data, len);
  }
};

}  // namespace cht8305_bitbang
}  // namespace esphome

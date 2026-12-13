#pragma once

#include "broetje_protocol.h"
#include "esphome/core/defines.h"
#include "esphome/core/log.h"
#include <cinttypes>

#ifdef USE_SENSOR
#include "esphome/components/sensor/sensor.h"
#endif
#ifdef USE_BINARY_SENSOR
#include "esphome/components/binary_sensor/binary_sensor.h"
#endif
#ifdef USE_TEXT_SENSOR
#include "esphome/components/text_sensor/text_sensor.h"
#endif
#ifdef USE_NUMBER
#include "esphome/components/number/number.h"
#endif
#ifdef USE_SWITCH
#include "esphome/components/switch/switch.h"
#endif

namespace esphome::broetje {

static const char *const ENTITY_TAG = "broetje.entity";

enum class EntityKind : uint8_t {
  ENTITY_KIND_SENSOR = 0,
  ENTITY_KIND_BINARY_SENSOR = 1,
  ENTITY_KIND_TEXT_SENSOR = 2,
  ENTITY_KIND_NUMBER = 3,
  ENTITY_KIND_SWITCH = 4,
};

/// Base class for all BSB/Brötje entities managed by BroetjeComponent.
class BroetjeEntity {
 public:
  virtual ~BroetjeEntity() = default;
  virtual EntityKind kind() const = 0;
  virtual void handle_frame(const Frame &frame, uint32_t now) = 0;
  virtual bool is_writable() const { return false; }
  virtual bool build_write_frame(uint8_t /*src*/, uint8_t /*dst*/, Frame & /*out*/) { return false; }
  virtual void on_write_ack(uint32_t /*now*/) {}

  void set_field_id(uint32_t field_id) { this->field_id_ = field_id; }
  uint32_t get_field_id() const { return this->field_id_; }

  void set_value_type(ValueType type) { this->value_type_ = type; }
  ValueType get_value_type() const { return this->value_type_; }

  void set_update_interval(uint32_t interval_ms) { this->update_interval_ms_ = interval_ms; }
  uint32_t get_update_interval() const { return this->update_interval_ms_; }

  void set_retry_interval(uint32_t interval_ms) { this->retry_interval_ms_ = interval_ms; }
  void set_retry_count(uint8_t count) { this->retry_count_ = count; }
  void set_enable_byte(uint8_t enable_byte) { this->enable_byte_ = enable_byte; }

  bool is_ready_to_get(uint32_t now) {
    if (this->broadcast_ || this->update_interval_ms_ == 0) {
      return false;
    }
    if (this->sent_get_ >= this->retry_count_) {
      if (now >= this->next_update_ms_ + this->retry_interval_ms_) {
        ESP_LOGW(ENTITY_TAG, "Field 0x%08" PRIX32 ": retrying GET after backoff", this->field_id_);
        this->sent_get_ = 0;
        return true;
      }
      return false;
    }
    return now >= this->next_update_ms_;
  }

  bool is_ready_to_set(uint32_t now) {
    if (!this->dirty_) {
      return false;
    }
    if (this->sent_set_ >= this->retry_count_) {
      if (now >= this->next_set_ms_ + this->retry_interval_ms_) {
        ESP_LOGW(ENTITY_TAG, "Field 0x%08" PRIX32 ": retrying SET after backoff", this->field_id_);
        this->sent_set_ = 0;
        return true;
      }
      return false;
    }
    return true;
  }

  Frame create_get_frame(uint8_t src, uint8_t dst, uint32_t now) {
    this->sent_get_++;
    this->next_update_ms_ = now + this->update_interval_ms_;
    return Frame::make_get(src, dst, this->field_id_);
  }

  void mark_get_succeeded(uint32_t now) {
    this->sent_get_ = 0;
    this->next_update_ms_ = now + this->update_interval_ms_;
  }

  void schedule_readback(uint32_t now, uint32_t delay_ms) {
    this->sent_get_ = 0;
    this->next_update_ms_ = now + delay_ms;
  }

  bool is_broadcast() const { return this->broadcast_; }
  void set_broadcast(bool broadcast) { this->broadcast_ = broadcast; }

  bool is_dirty() const { return this->dirty_; }

 protected:
  uint32_t field_id_{0};
  ValueType value_type_{ValueType::VALUE_TYPE_SIGNED_TEMP};
  uint32_t update_interval_ms_{60000};
  uint32_t retry_interval_ms_{15000};
  uint32_t next_update_ms_{0};
  uint32_t next_set_ms_{0};
  uint8_t retry_count_{3};
  uint8_t sent_get_{0};
  uint8_t sent_set_{0};
  uint8_t enable_byte_{0x01};
  bool broadcast_{false};
  bool dirty_{false};
};

#ifdef USE_SENSOR
class BroetjeSensor final : public BroetjeEntity, public sensor::Sensor {
 public:
  EntityKind kind() const override { return EntityKind::ENTITY_KIND_SENSOR; }

  void set_factor(float factor) { this->factor_ = factor; }
  void set_divisor(float divisor) { this->divisor_ = divisor; }

  void handle_frame(const Frame &frame, uint32_t now) override {
    float val = 0.0f;
    if (!decode_float(this->value_type_, frame.payload, frame.payload_len, val)) {
      ESP_LOGW(ENTITY_TAG, "Sensor 0x%08" PRIX32 ": failed to decode payload (len=%u)", this->field_id_,
               frame.payload_len);
      return;
    }
    this->mark_get_succeeded(now);
    this->publish_state((val * this->factor_) / this->divisor_);
  }

 protected:
  float factor_{1.0f};
  float divisor_{1.0f};
};
#endif

#ifdef USE_BINARY_SENSOR
class BroetjeBinarySensor final : public BroetjeEntity, public binary_sensor::BinarySensor {
 public:
  EntityKind kind() const override { return EntityKind::ENTITY_KIND_BINARY_SENSOR; }

  void set_on_value(int32_t on_value) { this->on_value_ = on_value; }
  void set_off_value(int32_t off_value) { this->off_value_ = off_value; }

  void handle_frame(const Frame &frame, uint32_t now) override {
    float val = 0.0f;
    if (!decode_float(this->value_type_, frame.payload, frame.payload_len, val)) {
      ESP_LOGW(ENTITY_TAG, "BinarySensor 0x%08" PRIX32 ": failed to decode payload (len=%u)", this->field_id_,
               frame.payload_len);
      return;
    }
    this->mark_get_succeeded(now);
    const auto int_val = static_cast<int32_t>(std::lroundf(val));
    if (int_val == this->on_value_) {
      this->publish_state(true);
    } else if (int_val == this->off_value_) {
      this->publish_state(false);
    }
  }

 protected:
  int32_t on_value_{1};
  int32_t off_value_{0};
};
#endif

#ifdef USE_TEXT_SENSOR
class BroetjeTextSensor final : public BroetjeEntity, public text_sensor::TextSensor {
 public:
  EntityKind kind() const override { return EntityKind::ENTITY_KIND_TEXT_SENSOR; }

  void handle_frame(const Frame &frame, uint32_t now) override {
    char buf[64]{};
    if (!decode_text(this->value_type_, frame.payload, frame.payload_len, buf, sizeof(buf))) {
      ESP_LOGW(ENTITY_TAG, "TextSensor 0x%08" PRIX32 ": failed to decode payload (len=%u)", this->field_id_,
               frame.payload_len);
      return;
    }
    this->mark_get_succeeded(now);
    this->publish_state(buf);
  }
};
#endif

#ifdef USE_NUMBER
class BroetjeNumber final : public BroetjeEntity, public number::Number {
 public:
  EntityKind kind() const override { return EntityKind::ENTITY_KIND_NUMBER; }
  bool is_writable() const override { return true; }

  void set_factor(float factor) { this->factor_ = factor; }
  void set_divisor(float divisor) { this->divisor_ = divisor; }

  void handle_frame(const Frame &frame, uint32_t now) override {
    float val = 0.0f;
    if (!decode_float(this->value_type_, frame.payload, frame.payload_len, val)) {
      ESP_LOGW(ENTITY_TAG, "Number 0x%08" PRIX32 ": failed to decode payload (len=%u)", this->field_id_,
               frame.payload_len);
      return;
    }
    this->mark_get_succeeded(now);
    this->publish_state((val * this->factor_) / this->divisor_);
  }

  bool build_write_frame(uint8_t src, uint8_t dst, Frame &out) override {
    uint8_t payload[8]{};
    uint8_t len = 0;
    const float raw_val = (this->pending_value_ * this->divisor_) / this->factor_;
    if (!encode_float(this->value_type_, raw_val, this->enable_byte_, payload, len)) {
      return false;
    }
    this->sent_set_++;
    out = this->broadcast_ ? Frame::make_info(src, dst, this->field_id_, payload, len)
                           : Frame::make_set(src, dst, this->field_id_, payload, len);
    return true;
  }

  void on_write_ack(uint32_t now) override {
    this->dirty_ = false;
    this->sent_set_ = 0;
    if (this->broadcast_) {
      this->publish_state(this->pending_value_);
    } else {
      this->schedule_readback(now, 1000);
    }
  }

  void set_next_set_time(uint32_t now) { this->next_set_ms_ = now; }

 protected:
  void control(float value) override {
    this->pending_value_ = value;
    this->dirty_ = true;
    this->sent_set_ = 0;
  }

  float factor_{1.0f};
  float divisor_{1.0f};
  float pending_value_{0.0f};
};
#endif

#ifdef USE_SWITCH
class BroetjeSwitch final : public BroetjeEntity, public switch_::Switch {
 public:
  EntityKind kind() const override { return EntityKind::ENTITY_KIND_SWITCH; }
  bool is_writable() const override { return true; }

  void set_on_value(int32_t on_value) { this->on_value_ = on_value; }
  void set_off_value(int32_t off_value) { this->off_value_ = off_value; }

  void handle_frame(const Frame &frame, uint32_t now) override {
    float val = 0.0f;
    if (!decode_float(this->value_type_, frame.payload, frame.payload_len, val)) {
      ESP_LOGW(ENTITY_TAG, "Switch 0x%08" PRIX32 ": failed to decode payload (len=%u)", this->field_id_,
               frame.payload_len);
      return;
    }
    this->mark_get_succeeded(now);
    const auto int_val = static_cast<int32_t>(std::lroundf(val));
    if (int_val == this->on_value_) {
      this->publish_state(true);
    } else if (int_val == this->off_value_) {
      this->publish_state(false);
    }
  }

  bool build_write_frame(uint8_t src, uint8_t dst, Frame &out) override {
    uint8_t payload[8]{};
    uint8_t len = 0;
    const float raw_val = static_cast<float>(this->pending_state_ ? this->on_value_ : this->off_value_);
    if (!encode_float(this->value_type_, raw_val, this->enable_byte_, payload, len)) {
      return false;
    }
    this->sent_set_++;
    out = this->broadcast_ ? Frame::make_info(src, dst, this->field_id_, payload, len)
                           : Frame::make_set(src, dst, this->field_id_, payload, len);
    return true;
  }

  void on_write_ack(uint32_t now) override {
    this->dirty_ = false;
    this->sent_set_ = 0;
    if (this->broadcast_) {
      this->publish_state(this->pending_state_);
    } else {
      this->schedule_readback(now, 1000);
    }
  }

 protected:
  void write_state(bool state) override {
    this->pending_state_ = state;
    this->dirty_ = true;
    this->sent_set_ = 0;
  }

  int32_t on_value_{1};
  int32_t off_value_{0};
  bool pending_state_{false};
};
#endif

}  // namespace esphome::broetje

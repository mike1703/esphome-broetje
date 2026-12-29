#pragma once

#include "broetje_entity.h"
#include "broetje_protocol.h"
#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#include "esphome/core/helpers.h"
#ifdef USE_SENSOR
#include "esphome/components/sensor/sensor.h"
#endif

namespace esphome::broetje {

static constexpr size_t BROETJE_MAX_ENTITIES = 64;
static constexpr size_t BROETJE_MAX_PENDING_TX = 8;
static constexpr uint32_t BROETJE_FRAME_RX_TIMEOUT_MS = 200;

class BroetjeComponent final : public Component, public uart::UARTDevice {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;

  void set_source_address(uint8_t addr) { this->source_address_ = addr; }
  void set_destination_address(uint8_t addr) { this->destination_address_ = addr; }
  void set_query_interval(uint32_t interval_ms) { this->query_interval_ms_ = interval_ms; }
  void set_bus_idle_time(uint32_t idle_ms) { this->bus_idle_ms_ = idle_ms; }
  void set_retry_interval(uint32_t interval_ms) { this->retry_interval_ms_ = interval_ms; }
  void set_retry_count(uint8_t count) { this->retry_count_ = count; }
  void set_invert_bus(bool invert) { this->invert_bus_ = invert; }

#ifdef USE_SENSOR
  SUB_SENSOR(crc_errors)
  SUB_SENSOR(length_errors)
#endif

  uint32_t get_retry_interval() const { return this->retry_interval_ms_; }
  uint8_t get_retry_count() const { return this->retry_count_; }

  void register_entity(BroetjeEntity *entity) { this->entities_.push_back(entity); }

  template<typename F> void add_on_frame_callback(F &&callback) {
    this->frame_callbacks_.add(std::forward<F>(callback));
  }

  /// Send an immediate GET request for a field ID.
  void send_get(uint32_t field_id);

  /// Send a SET request for a Schedule field from "HH:MM-HH:MM,..." or "off".
  bool send_set_schedule(uint32_t field_id, const char *schedule_str);

  /// Send a SET request for a Time field from "YYYY-MM-DDTHH:MM:SS".
  bool send_set_time(uint32_t field_id, const char *time_str);

  /// Send a raw BSB frame (GET, SET, or INFO).
  void send_raw(PacketType type, uint32_t field_id, const uint8_t *data, size_t len);

 protected:
  bool is_bus_idle_(uint32_t now);
  void enqueue_or_send_(const Frame &frame);
  void handle_parse_error_();
  void handle_rx_frame_(const Frame &frame, uint32_t now);
  void write_frame_(const Frame &frame, uint32_t now);

  FrameParser parser_{};
  StaticVector<BroetjeEntity *, BROETJE_MAX_ENTITIES> entities_;
  Frame pending_tx_[BROETJE_MAX_PENDING_TX]{};
  uint8_t tx_head_{0};
  uint8_t tx_count_{0};
  LazyCallbackManager<void(const Frame &)> frame_callbacks_{};

  uint32_t query_interval_ms_{250};
  uint32_t bus_idle_ms_{100};
  uint32_t retry_interval_ms_{15000};
  uint32_t last_tx_ms_{0};
  uint32_t last_rx_ms_{0};
  uint8_t retry_count_{3};
  uint8_t source_address_{0x42};
  uint8_t destination_address_{0x00};
  bool invert_bus_{true};
  size_t poll_cursor_{0};
};

}  // namespace esphome::broetje

#include "broetje.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include <cinttypes>

namespace esphome::broetje {

static const char *const TAG = "broetje";

void BroetjeComponent::setup() {
  ESP_LOGCONFIG(TAG, "Setting up Brötje BSB bus...");
  // Lower UART HW RX FIFO full threshold to 1 byte (~2.3 ms at 4800 baud) so incoming
  // 11-27 byte BSB frames trigger the RX ISR immediately instead of hiding in the HW FIFO
  // and causing half-duplex TX collisions.
  this->set_rx_full_threshold(1);
  this->set_rx_timeout(2);
#ifdef USE_SENSOR
  if (this->crc_errors_sensor_ != nullptr) {
    this->crc_errors_sensor_->publish_state(0);
  }
  if (this->length_errors_sensor_ != nullptr) {
    this->length_errors_sensor_->publish_state(0);
  }
#endif
}

void BroetjeComponent::dump_config() {
  ESP_LOGCONFIG(TAG,
                "Brötje BSB:\n"
                "  Source address: 0x%02X\n"
                "  Destination address: 0x%02X\n"
                "  Query interval: %" PRIu32 " ms\n"
                "  Bus idle time: %" PRIu32 " ms\n"
                "  Retry interval: %" PRIu32 " ms\n"
                "  Retry count: %u\n"
                "  Invert bus: %s\n"
                "  Registered entities: %zu",
                this->source_address_, this->destination_address_, this->query_interval_ms_, this->bus_idle_ms_,
                this->retry_interval_ms_, this->retry_count_, YESNO(this->invert_bus_), this->entities_.size());

  for (BroetjeEntity *entity : this->entities_) {
    ESP_LOGCONFIG(TAG, "  Entity field=0x%08" PRIX32 " kind=%u type=%u interval=%" PRIu32 " ms", entity->get_field_id(),
                  static_cast<unsigned>(entity->kind()), static_cast<unsigned>(entity->get_value_type()),
                  entity->get_update_interval());
  }
}

bool BroetjeComponent::is_bus_idle_(uint32_t now) {
  if (this->parser_.in_frame() || this->available() > 0) {
    return false;
  }
  return (now - this->last_rx_ms_) >= this->bus_idle_ms_;
}

void BroetjeComponent::enqueue_or_send_(const Frame &frame) {
  const uint32_t now = App.get_loop_component_start_time();
  if (this->tx_count_ == 0 && this->is_bus_idle_(now)) {
    this->write_frame_(frame, now);
    return;
  }
  if (this->tx_count_ < BROETJE_MAX_PENDING_TX) {
    const uint8_t tail = static_cast<uint8_t>((this->tx_head_ + this->tx_count_) % BROETJE_MAX_PENDING_TX);
    this->pending_tx_[tail] = frame;
    this->tx_count_++;
  } else {
    ESP_LOGW(TAG, "Pending TX queue full; dropping frame for field 0x%08" PRIX32, frame.field_id);
  }
}

void BroetjeComponent::loop() {
  const uint32_t now = App.get_loop_component_start_time();

  while (this->available()) {
    uint8_t byte = 0;
    if (!this->read_byte(&byte)) {
      break;
    }
    this->last_rx_ms_ = now;
    if (this->parser_.feed(byte, this->invert_bus_)) {
      this->handle_rx_frame_(this->parser_.frame(), now);
    } else if (this->parser_.last_error() != ParseError::PARSE_ERROR_NONE) {
      this->handle_parse_error_();
    }
  }

  // Recover from a stalled/corrupted partial RX frame so it cannot block TX forever
  if (this->parser_.in_frame() && (now - this->last_rx_ms_) > BROETJE_FRAME_RX_TIMEOUT_MS) {
    ESP_LOGV(TAG, "Resetting stalled partial RX frame");
    this->parser_.reset();
  }

  if (!this->is_bus_idle_(now)) {
    return;
  }

  // Priority 0: deferred action frames (send_get / set_schedule / set_time / send_raw)
  if (this->tx_count_ > 0) {
    const Frame frame = this->pending_tx_[this->tx_head_];
    this->tx_head_ = static_cast<uint8_t>((this->tx_head_ + 1) % BROETJE_MAX_PENDING_TX);
    this->tx_count_--;
    this->write_frame_(frame, now);
    return;
  }

  if (this->entities_.empty() || (now - this->last_tx_ms_) < this->query_interval_ms_) {
    return;
  }

  // Priority 1: pending SET/INFO writes from writable entities
  for (BroetjeEntity *entity : this->entities_) {
    if (entity->is_writable() && entity->is_ready_to_set(now)) {
      Frame frame;
      if (entity->build_write_frame(this->source_address_, this->destination_address_, frame)) {
        this->write_frame_(frame, now);
        if (entity->is_broadcast()) {
          entity->on_write_ack(now);
        }
        return;
      }
    }
  }

  // Priority 2: round-robin periodic GET polling so one noisy field never starves others
  const size_t count = this->entities_.size();
  for (size_t i = 0; i < count; i++) {
    const size_t idx = (this->poll_cursor_ + i) % count;
    BroetjeEntity *entity = this->entities_[idx];
    if (entity->is_ready_to_get(now)) {
      const Frame frame = entity->create_get_frame(this->source_address_, this->destination_address_, now);
      this->write_frame_(frame, now);
      this->poll_cursor_ = (idx + 1) % count;
      return;
    }
  }
}

void BroetjeComponent::handle_parse_error_() {
  const ParseError err = this->parser_.last_error();
  const uint8_t *bytes = this->parser_.last_error_bytes();
  const uint8_t len = this->parser_.last_error_len();

  // Format bad frame bytes into a stack buffer (no heap allocation)
  char hex[MAX_FRAME_LENGTH * 3 + 1]{};
  size_t pos = 0;
  for (uint8_t i = 0; i < len && pos + 3 < sizeof(hex); i++) {
    int written = snprintf(hex + pos, sizeof(hex) - pos, i == 0 ? "%02X" : " %02X", bytes[i]);
    if (written > 0) {
      pos += static_cast<size_t>(written);
    }
  }

  if (err == ParseError::PARSE_ERROR_CRC) {
    ESP_LOGW(TAG, "BSB CRC error (total=%" PRIu32 ", len=%u): [%s]", this->parser_.crc_errors(), len, hex);
#ifdef USE_SENSOR
    if (this->crc_errors_sensor_ != nullptr) {
      this->crc_errors_sensor_->publish_state(this->parser_.crc_errors());
    }
#endif
  } else if (err == ParseError::PARSE_ERROR_LENGTH) {
    ESP_LOGW(TAG, "BSB invalid length (total=%" PRIu32 ", len=%u): [%s]", this->parser_.length_errors(), len, hex);
#ifdef USE_SENSOR
    if (this->length_errors_sensor_ != nullptr) {
      this->length_errors_sensor_->publish_state(this->parser_.length_errors());
    }
#endif
  }
  this->parser_.clear_last_error();
}

void BroetjeComponent::handle_rx_frame_(const Frame &frame, uint32_t now) {
  char dbg[160]{};
  frame.format_debug(dbg, sizeof(dbg));
  ESP_LOGD(TAG, "RX: %s", dbg);

  this->status_clear_warning();
  this->frame_callbacks_.call(frame);

  if (frame.packet_type == PacketType::PACKET_TYPE_RET || frame.packet_type == PacketType::PACKET_TYPE_INFO) {
    for (BroetjeEntity *entity : this->entities_) {
      if (entity->get_field_id() == frame.field_id) {
        entity->handle_frame(frame, now);
      }
    }
  } else if (frame.packet_type == PacketType::PACKET_TYPE_ACK) {
    for (BroetjeEntity *entity : this->entities_) {
      if (entity->is_writable() && entity->is_dirty() && entity->get_field_id() == frame.field_id) {
        entity->on_write_ack(now);
      }
    }
  } else if (frame.packet_type == PacketType::PACKET_TYPE_NACK || frame.packet_type == PacketType::PACKET_TYPE_ERROR) {
    ESP_LOGW(TAG, "Received %s for field 0x%08" PRIX32, packet_type_to_str(frame.packet_type), frame.field_id);
  }
}

void BroetjeComponent::write_frame_(const Frame &frame, uint32_t now) {
  uint8_t tx_buf[MAX_FRAME_LENGTH]{};
  const size_t len = frame.serialize(tx_buf, sizeof(tx_buf), this->invert_bus_);
  if (len == 0) {
    ESP_LOGE(TAG, "Failed to serialize frame for field 0x%08" PRIX32, frame.field_id);
    return;
  }

  char dbg[160]{};
  frame.format_debug(dbg, sizeof(dbg));
  ESP_LOGD(TAG, "TX: %s", dbg);

  this->write_array(tx_buf, len);
  this->flush();
  this->last_tx_ms_ = now;
  this->last_rx_ms_ = now;
}

void BroetjeComponent::send_get(uint32_t field_id) {
  const Frame frame = Frame::make_get(this->source_address_, this->destination_address_, field_id);
  this->enqueue_or_send_(frame);
}

bool BroetjeComponent::send_set_schedule(uint32_t field_id, const char *schedule_str) {
  uint8_t payload[24]{};
  uint8_t len = 0;
  if (!encode_schedule_str(schedule_str, payload, len)) {
    ESP_LOGW(TAG, "Invalid schedule string for 0x%08" PRIX32 ": '%s'", field_id,
             schedule_str != nullptr ? schedule_str : "");
    return false;
  }
  const Frame frame = Frame::make_set(this->source_address_, this->destination_address_, field_id, payload, len);
  this->enqueue_or_send_(frame);
  return true;
}

bool BroetjeComponent::send_set_time(uint32_t field_id, const char *time_str) {
  uint8_t payload[12]{};
  uint8_t len = 0;
  if (!encode_time_str(time_str, payload, len)) {
    ESP_LOGW(TAG, "Invalid time string for 0x%08" PRIX32 ": '%s'", field_id, time_str != nullptr ? time_str : "");
    return false;
  }
  const Frame frame = Frame::make_set(this->source_address_, this->destination_address_, field_id, payload, len);
  this->enqueue_or_send_(frame);
  return true;
}

void BroetjeComponent::send_raw(PacketType type, uint32_t field_id, const uint8_t *data, size_t len) {
  Frame frame;
  frame.source_address = this->source_address_;
  frame.destination_address = this->destination_address_;
  frame.packet_type = type;
  frame.field_id = field_id;
  frame.payload_len = static_cast<uint8_t>(std::min(len, static_cast<size_t>(MAX_PAYLOAD_SIZE)));
  if (frame.payload_len > 0 && data != nullptr) {
    std::memcpy(frame.payload, data, frame.payload_len);
  }
  this->enqueue_or_send_(frame);
}

}  // namespace esphome::broetje

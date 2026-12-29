#pragma once

#include <algorithm>
#include <cinttypes>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace esphome::broetje {

static constexpr uint8_t SYNC_BYTE = 0xDC;
static constexpr uint8_t MIN_FRAME_LENGTH = 11;
static constexpr uint8_t MAX_FRAME_LENGTH = 69;
static constexpr uint8_t MAX_PAYLOAD_SIZE = MAX_FRAME_LENGTH - MIN_FRAME_LENGTH;
static constexpr uint8_t MAX_SCHEDULE_SLOTS = 4;

enum class PacketType : uint8_t {
  PACKET_TYPE_UNKNOWN_0 = 0,
  PACKET_TYPE_UNKNOWN_1 = 1,
  PACKET_TYPE_INFO = 2,
  PACKET_TYPE_SET = 3,
  PACKET_TYPE_ACK = 4,
  PACKET_TYPE_NACK = 5,
  PACKET_TYPE_GET = 6,
  PACKET_TYPE_RET = 7,
  PACKET_TYPE_ERROR = 8,
};

enum class ValueType : uint8_t {
  VALUE_TYPE_BOOL_SETTING = 0,
  VALUE_TYPE_SIGNED_TEMP = 1,
  VALUE_TYPE_NUMBER = 2,
  VALUE_TYPE_BAR = 3,
  VALUE_TYPE_SLOPE = 4,
  VALUE_TYPE_TIME = 5,
  VALUE_TYPE_SCHEDULE = 6,
  VALUE_TYPE_UINT8 = 7,
  VALUE_TYPE_INT8 = 8,
  VALUE_TYPE_INT16 = 9,
  VALUE_TYPE_INT32 = 10,
  VALUE_TYPE_TEXT = 11,
};

/// Swap the upper two bytes of a canonical field_id for GET (6) and SET (3) frames.
inline uint32_t swap_field_id_for_wire(uint32_t field_id, PacketType type) {
  if (type == PacketType::PACKET_TYPE_SET || type == PacketType::PACKET_TYPE_GET) {
    return (field_id & 0x0000FFFFU) | ((field_id >> 8) & 0x00FF0000U) | ((field_id << 8) & 0xFF000000U);
  }
  return field_id;
}

/// Compute CRC-16/XMODEM (poly 0x1021, init 0x0000) over a byte buffer.
inline uint16_t crc16_xmodem(const uint8_t *data, size_t len) {
  uint16_t crc = 0;
  for (size_t i = 0; i < len; i++) {
    crc ^= static_cast<uint16_t>(data[i]) << 8;
    for (uint8_t bit = 0; bit < 8; bit++) {
      if ((crc & 0x8000U) != 0) {
        crc = static_cast<uint16_t>((crc << 1) ^ 0x1021U);
      } else {
        crc = static_cast<uint16_t>(crc << 1);
      }
    }
  }
  return crc;
}

inline const char *packet_type_to_str(PacketType type) {
  switch (type) {
    case PacketType::PACKET_TYPE_INFO:
      return "INF";
    case PacketType::PACKET_TYPE_SET:
      return "SET";
    case PacketType::PACKET_TYPE_ACK:
      return "ACK";
    case PacketType::PACKET_TYPE_NACK:
      return "NACK";
    case PacketType::PACKET_TYPE_GET:
      return "GET";
    case PacketType::PACKET_TYPE_RET:
      return "RET";
    case PacketType::PACKET_TYPE_ERROR:
      return "ERR";
    default:
      return "UNK";
  }
}

/// Decoded BSB/Brötje protocol frame with fixed-size storage (no heap allocation).
struct Frame {
  uint8_t source_address{0};
  uint8_t destination_address{0};
  PacketType packet_type{PacketType::PACKET_TYPE_GET};
  uint32_t field_id{0};
  uint8_t payload[MAX_PAYLOAD_SIZE]{};
  uint8_t payload_len{0};

  static Frame make_get(uint8_t src, uint8_t dst, uint32_t field_id) {
    Frame f;
    f.source_address = src;
    f.destination_address = dst;
    f.packet_type = PacketType::PACKET_TYPE_GET;
    f.field_id = field_id;
    f.payload_len = 0;
    return f;
  }

  static Frame make_set(uint8_t src, uint8_t dst, uint32_t field_id, const uint8_t *data, uint8_t len) {
    Frame f;
    f.source_address = src;
    f.destination_address = dst;
    f.packet_type = PacketType::PACKET_TYPE_SET;
    f.field_id = field_id;
    f.payload_len = std::min(len, MAX_PAYLOAD_SIZE);
    if (f.payload_len > 0 && data != nullptr) {
      std::memcpy(f.payload, data, f.payload_len);
    }
    return f;
  }

  static Frame make_info(uint8_t src, uint8_t dst, uint32_t field_id, const uint8_t *data, uint8_t len) {
    Frame f = make_set(src, dst, field_id, data, len);
    f.packet_type = PacketType::PACKET_TYPE_INFO;
    return f;
  }

  /// Serialize frame into out_buf (optionally inverted for wire transmission).
  /// Returns total frame length in bytes, or 0 if out_buf is too small or payload_len is invalid.
  size_t serialize(uint8_t *out_buf, size_t max_len, bool invert = false) const {
    if (this->payload_len > MAX_PAYLOAD_SIZE) {
      return 0;
    }
    const size_t total_len = static_cast<size_t>(MIN_FRAME_LENGTH) + this->payload_len;
    if (out_buf == nullptr || max_len < total_len) {
      return 0;
    }

    const uint32_t wire_field = swap_field_id_for_wire(this->field_id, this->packet_type);
    out_buf[0] = SYNC_BYTE;
    out_buf[1] = static_cast<uint8_t>(this->source_address ^ 0x80U);
    out_buf[2] = this->destination_address;
    out_buf[3] = static_cast<uint8_t>(total_len);
    out_buf[4] = static_cast<uint8_t>(this->packet_type);
    out_buf[5] = static_cast<uint8_t>((wire_field >> 24) & 0xFFU);
    out_buf[6] = static_cast<uint8_t>((wire_field >> 16) & 0xFFU);
    out_buf[7] = static_cast<uint8_t>((wire_field >> 8) & 0xFFU);
    out_buf[8] = static_cast<uint8_t>(wire_field & 0xFFU);

    if (this->payload_len > 0) {
      std::memcpy(out_buf + 9, this->payload, this->payload_len);
    }

    const uint16_t crc = crc16_xmodem(out_buf, total_len - 2);
    out_buf[total_len - 2] = static_cast<uint8_t>((crc >> 8) & 0xFFU);
    out_buf[total_len - 1] = static_cast<uint8_t>(crc & 0xFFU);

    if (invert) {
      for (size_t i = 0; i < total_len; i++) {
        out_buf[i] ^= 0xFFU;
      }
    }
    return total_len;
  }

  /// Format human-readable representation into caller-provided buffer (no heap allocation).
  void format_debug(char *buf, size_t len) const {
    if (buf == nullptr || len == 0) {
      return;
    }
    int pos = snprintf(buf, len, "%s 0x%02X->0x%02X field=0x%08" PRIX32, packet_type_to_str(this->packet_type),
                       this->source_address, this->destination_address, this->field_id);
    if (pos < 0 || static_cast<size_t>(pos) >= len) {
      return;
    }
    if (this->payload_len > 0) {
      int added = snprintf(buf + pos, len - static_cast<size_t>(pos), " data=[");
      if (added > 0) {
        pos += added;
      }
      for (uint8_t i = 0; i < this->payload_len && static_cast<size_t>(pos) < len; i++) {
        added = snprintf(buf + pos, len - static_cast<size_t>(pos), i == 0 ? "%02X" : " %02X", this->payload[i]);
        if (added > 0) {
          pos += added;
        }
      }
      if (static_cast<size_t>(pos) < len) {
        snprintf(buf + pos, len - static_cast<size_t>(pos), "]");
      }
    }
  }
};

enum class ParseError : uint8_t {
  PARSE_ERROR_NONE = 0,
  PARSE_ERROR_CRC = 1,
  PARSE_ERROR_LENGTH = 2,
};

/// Streaming byte-by-byte BSB frame parser with CRC-16/XMODEM verification.
class FrameParser {
 public:
  /// Feed one byte from UART. If inverted is true, byte is XORed with 0xFF first.
  /// Returns true when a complete, CRC-valid frame has been parsed into frame().
  bool feed(uint8_t raw_byte, bool inverted = true) {
    const uint8_t b = inverted ? static_cast<uint8_t>(raw_byte ^ 0xFFU) : raw_byte;
    this->last_error_ = ParseError::PARSE_ERROR_NONE;
    this->last_error_len_ = 0;

    switch (this->state_) {
      case State::WAIT_SOF:
        if (b == SYNC_BYTE) {
          this->buf_[0] = b;
          this->pos_ = 1;
          this->state_ = State::READ_SRC;
        }
        return false;

      case State::READ_SRC:
        if ((b & 0x80U) == 0) {
          this->reset();
          return false;
        }
        this->buf_[this->pos_++] = b;
        this->frame_.source_address = static_cast<uint8_t>(b ^ 0x80U);
        this->state_ = State::READ_DST;
        return false;

      case State::READ_DST:
        this->buf_[this->pos_++] = b;
        this->frame_.destination_address = b;
        this->state_ = State::READ_LEN;
        return false;

      case State::READ_LEN:
        if (b < MIN_FRAME_LENGTH || b > MAX_FRAME_LENGTH) {
          this->buf_[this->pos_++] = b;
          this->length_errors_++;
          this->last_error_ = ParseError::PARSE_ERROR_LENGTH;
          this->last_error_len_ = this->pos_;
          this->reset();
          // Re-evaluate in case this byte is a new SYNC_BYTE (buf_[0] is already SYNC_BYTE)
          if (b == SYNC_BYTE) {
            this->pos_ = 1;
            this->state_ = State::READ_SRC;
          }
          return false;
        }
        this->buf_[this->pos_++] = b;
        this->expected_len_ = b;
        this->frame_.payload_len = static_cast<uint8_t>(b - MIN_FRAME_LENGTH);
        this->state_ = State::READ_REST;
        return false;

      case State::READ_REST:
        this->buf_[this->pos_++] = b;
        if (this->pos_ < this->expected_len_) {
          return false;
        }

        // Complete frame received; verify CRC-16/XMODEM
        {
          const uint16_t rx_crc =
              static_cast<uint16_t>((static_cast<uint16_t>(this->buf_[this->expected_len_ - 2]) << 8) |
                                    this->buf_[this->expected_len_ - 1]);
          const uint16_t calc_crc = crc16_xmodem(this->buf_, this->expected_len_ - 2);
          if (rx_crc != calc_crc) {
            this->crc_errors_++;
            this->last_error_ = ParseError::PARSE_ERROR_CRC;
            this->last_error_len_ = this->expected_len_;
            this->reset();
            return false;
          }

          this->frame_.packet_type = static_cast<PacketType>(this->buf_[4]);
          const uint32_t raw_field =
              (static_cast<uint32_t>(this->buf_[5]) << 24) | (static_cast<uint32_t>(this->buf_[6]) << 16) |
              (static_cast<uint32_t>(this->buf_[7]) << 8) | static_cast<uint32_t>(this->buf_[8]);
          this->frame_.field_id = swap_field_id_for_wire(raw_field, this->frame_.packet_type);
          if (this->frame_.payload_len > 0) {
            std::memcpy(this->frame_.payload, this->buf_ + 9, this->frame_.payload_len);
          }
          this->reset();
          return true;
        }
    }
    this->reset();
    return false;
  }

  void reset() {
    this->state_ = State::WAIT_SOF;
    this->pos_ = 0;
    this->expected_len_ = 0;
  }

  bool in_frame() const { return this->state_ != State::WAIT_SOF; }
  const Frame &frame() const { return this->frame_; }
  uint32_t crc_errors() const { return this->crc_errors_; }
  uint32_t length_errors() const { return this->length_errors_; }
  ParseError last_error() const { return this->last_error_; }
  const uint8_t *last_error_bytes() const { return this->buf_; }
  uint8_t last_error_len() const { return this->last_error_len_; }
  void clear_last_error() {
    this->last_error_ = ParseError::PARSE_ERROR_NONE;
    this->last_error_len_ = 0;
  }

 private:
  enum class State : uint8_t {
    WAIT_SOF,
    READ_SRC,
    READ_DST,
    READ_LEN,
    READ_REST,
  };

  State state_{State::WAIT_SOF};
  uint8_t buf_[MAX_FRAME_LENGTH]{};
  uint8_t pos_{0};
  uint8_t expected_len_{0};
  Frame frame_{};
  uint32_t crc_errors_{0};
  uint32_t length_errors_{0};
  ParseError last_error_{ParseError::PARSE_ERROR_NONE};
  uint8_t last_error_len_{0};
};

// --- Payload Codecs ---

/// Decode a numeric or boolean payload into a float. Returns false if payload length does not match.
inline bool decode_float(ValueType type, const uint8_t *payload, uint8_t len, float &out) {
  if (payload == nullptr) {
    return false;
  }
  switch (type) {
    case ValueType::VALUE_TYPE_BOOL_SETTING:
      if (len != 2) {
        return false;
      }
      out = (payload[1] != 0) ? 1.0f : 0.0f;
      return true;

    case ValueType::VALUE_TYPE_UINT8:
      if (len != 2) {
        return false;
      }
      out = static_cast<float>(payload[1]);
      return true;

    case ValueType::VALUE_TYPE_INT8:
      if (len != 2) {
        return false;
      }
      out = static_cast<float>(static_cast<int8_t>(payload[1]));
      return true;

    case ValueType::VALUE_TYPE_INT16:
    case ValueType::VALUE_TYPE_NUMBER:
      if (len != 3) {
        return false;
      }
      out = static_cast<float>(static_cast<int16_t>((static_cast<uint16_t>(payload[1]) << 8) | payload[2]));
      return true;

    case ValueType::VALUE_TYPE_SIGNED_TEMP:
      if (len != 3) {
        return false;
      }
      out = static_cast<float>(static_cast<int16_t>((static_cast<uint16_t>(payload[1]) << 8) | payload[2])) / 64.0f;
      return true;

    case ValueType::VALUE_TYPE_BAR:
      if (len != 3) {
        return false;
      }
      out = static_cast<float>(static_cast<int16_t>((static_cast<uint16_t>(payload[1]) << 8) | payload[2])) / 10.0f;
      return true;

    case ValueType::VALUE_TYPE_SLOPE:
      if (len != 3) {
        return false;
      }
      out = static_cast<float>(static_cast<int16_t>((static_cast<uint16_t>(payload[1]) << 8) | payload[2])) / 50.0f;
      return true;

    case ValueType::VALUE_TYPE_INT32:
      if (len != 5) {
        return false;
      }
      out = static_cast<float>(static_cast<int32_t>(
          (static_cast<uint32_t>(payload[1]) << 24) | (static_cast<uint32_t>(payload[2]) << 16) |
          (static_cast<uint32_t>(payload[3]) << 8) | static_cast<uint32_t>(payload[4])));
      return true;

    default:
      return false;
  }
}

/// Encode a float/bool value into a BSB payload. out must have at least 5 bytes.
inline bool encode_float(ValueType type, float value, uint8_t enable_byte, uint8_t *out, uint8_t &out_len) {
  if (out == nullptr) {
    return false;
  }
  const uint8_t flag = (enable_byte == 0x06 && value == 0.0f) ? 0x05 : enable_byte;

  switch (type) {
    case ValueType::VALUE_TYPE_BOOL_SETTING:
      out[0] = flag;
      out[1] = (value != 0.0f) ? 1 : 0;
      out_len = 2;
      return true;

    case ValueType::VALUE_TYPE_UINT8:
      out[0] = flag;
      out[1] = static_cast<uint8_t>(std::lroundf(value));
      out_len = 2;
      return true;

    case ValueType::VALUE_TYPE_INT8:
      out[0] = flag;
      out[1] = static_cast<uint8_t>(static_cast<int8_t>(std::lroundf(value)));
      out_len = 2;
      return true;

    case ValueType::VALUE_TYPE_INT16:
    case ValueType::VALUE_TYPE_NUMBER: {
      const auto raw = static_cast<int16_t>(std::lroundf(value));
      out[0] = flag;
      out[1] = static_cast<uint8_t>((static_cast<uint16_t>(raw) >> 8) & 0xFFU);
      out[2] = static_cast<uint8_t>(static_cast<uint16_t>(raw) & 0xFFU);
      out_len = 3;
      return true;
    }

    case ValueType::VALUE_TYPE_SIGNED_TEMP: {
      const auto raw = static_cast<int16_t>(std::lroundf(value * 64.0f));
      out[0] = flag;
      out[1] = static_cast<uint8_t>((static_cast<uint16_t>(raw) >> 8) & 0xFFU);
      out[2] = static_cast<uint8_t>(static_cast<uint16_t>(raw) & 0xFFU);
      out_len = 3;
      return true;
    }

    case ValueType::VALUE_TYPE_BAR: {
      const auto raw = static_cast<int16_t>(std::lroundf(value * 10.0f));
      out[0] = flag;
      out[1] = static_cast<uint8_t>((static_cast<uint16_t>(raw) >> 8) & 0xFFU);
      out[2] = static_cast<uint8_t>(static_cast<uint16_t>(raw) & 0xFFU);
      out_len = 3;
      return true;
    }

    case ValueType::VALUE_TYPE_SLOPE: {
      const auto raw = static_cast<int16_t>(std::lroundf(value * 50.0f));
      out[0] = flag;
      out[1] = static_cast<uint8_t>((static_cast<uint16_t>(raw) >> 8) & 0xFFU);
      out[2] = static_cast<uint8_t>(static_cast<uint16_t>(raw) & 0xFFU);
      out_len = 3;
      return true;
    }

    case ValueType::VALUE_TYPE_INT32: {
      const auto raw = static_cast<int32_t>(std::lroundf(value));
      const auto u = static_cast<uint32_t>(raw);
      out[0] = flag;
      out[1] = static_cast<uint8_t>((u >> 24) & 0xFFU);
      out[2] = static_cast<uint8_t>((u >> 16) & 0xFFU);
      out[3] = static_cast<uint8_t>((u >> 8) & 0xFFU);
      out[4] = static_cast<uint8_t>(u & 0xFFU);
      out_len = 5;
      return true;
    }

    default:
      return false;
  }
}

/// Decode a 9-byte BSB Time payload into "YYYY-MM-DDTHH:MM:SS".
inline bool decode_time(const uint8_t *payload, uint8_t len, char *buf, size_t buf_len) {
  if (payload == nullptr || buf == nullptr || buf_len < 20 || len < 9) {
    return false;
  }
  const int year = 1900 + static_cast<int>(payload[1]);
  const uint8_t month = payload[2];
  const uint8_t day = payload[3];
  const uint8_t hour = payload[5];
  const uint8_t minute = payload[6];
  const uint8_t second = payload[7];
  if (month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 || second > 59) {
    return false;
  }
  snprintf(buf, buf_len, "%04d-%02u-%02uT%02u:%02u:%02u", year, month, day, hour, minute, second);
  return true;
}

/// Compute ISO day of week (1 = Monday .. 7 = Sunday) using Zeller's congruence.
inline uint8_t iso_day_of_week(uint16_t year, uint8_t month, uint8_t day) {
  int m = month;
  int y = year;
  if (m < 3) {
    m += 12;
    y--;
  }
  return static_cast<uint8_t>((((13 * m + 3) / 5 + day + y + y / 4 - y / 100 + y / 400) % 7) + 1);
}

/// Encode date/time into a 9-byte BSB Time payload for SET frames.
inline bool encode_time(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second,
                        uint8_t *out, uint8_t &out_len) {
  if (out == nullptr || year < 1900 || month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 ||
      second > 59) {
    return false;
  }
  out[0] = 0x01;  // BSB SET enable_byte for VT_DATETIME (0x01 = enable, 0x00 = disable)
  out[1] = static_cast<uint8_t>(year - 1900);
  out[2] = month;
  out[3] = day;
  out[4] = iso_day_of_week(year, month, day);
  out[5] = hour;
  out[6] = minute;
  out[7] = second;
  out[8] = 0x00;  // date_flag: 0x00 = full date+time (VT_DATETIME)
  out_len = 9;
  return true;
}

/// Parse "YYYY-MM-DDTHH:MM:SS" (or "YYYY-MM-DD HH:MM:SS") into a 9-byte BSB Time payload.
inline bool encode_time_str(const char *str, uint8_t *out, uint8_t &out_len) {
  if (str == nullptr) {
    return false;
  }
  unsigned int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
  if (sscanf(str, "%4u-%2u-%2uT%2u:%2u:%2u", &year, &month, &day, &hour, &minute, &second) != 6 &&
      sscanf(str, "%4u-%2u-%2u %2u:%2u:%2u", &year, &month, &day, &hour, &minute, &second) != 6) {
    return false;
  }
  return encode_time(static_cast<uint16_t>(year), static_cast<uint8_t>(month), static_cast<uint8_t>(day),
                     static_cast<uint8_t>(hour), static_cast<uint8_t>(minute), static_cast<uint8_t>(second), out,
                     out_len);
}

/// Decode a BSB Schedule payload into "HH:MM-HH:MM,HH:MM-HH:MM" (or "off" if empty).
inline bool decode_schedule(const uint8_t *payload, uint8_t len, char *buf, size_t buf_len) {
  if (payload == nullptr || buf == nullptr || buf_len < 4 || (len % 4) != 0) {
    return false;
  }
  size_t pos = 0;
  uint8_t slots = 0;
  const uint8_t num_entries = len / 4;
  for (uint8_t i = 0; i < num_entries; i++) {
    const uint8_t offset = static_cast<uint8_t>(i * 4);
    if ((payload[offset] & 0x80U) != 0) {
      break;
    }
    if (slots >= MAX_SCHEDULE_SLOTS) {
      return false;
    }
    const uint8_t sh = payload[offset];
    const uint8_t sm = payload[offset + 1];
    const uint8_t eh = payload[offset + 2];
    const uint8_t em = payload[offset + 3];
    if (sh > 24 || sm > 59 || eh > 24 || em > 59) {
      return false;
    }
    const int added = snprintf(buf + pos, buf_len - pos, slots == 0 ? "%02u:%02u-%02u:%02u" : ",%02u:%02u-%02u:%02u",
                               sh, sm, eh, em);
    if (added < 0 || static_cast<size_t>(added) >= buf_len - pos) {
      return false;
    }
    pos += static_cast<size_t>(added);
    slots++;
  }
  if (slots == 0) {
    snprintf(buf, buf_len, "off");
  }
  return true;
}

/// Parse "06:50-07:10,18:30-18:50" (or "off" / "") into a BSB Schedule payload (up to 4 slots + 4-byte terminator).
/// out must have at least 20 bytes ((MAX_SCHEDULE_SLOTS + 1) * 4).
inline bool encode_schedule_str(const char *str, uint8_t *out, uint8_t &out_len) {
  if (str == nullptr || out == nullptr) {
    return false;
  }
  uint8_t pos = 0;
  if (str[0] != '\0' && std::strcmp(str, "off") != 0 && std::strcmp(str, "OFF") != 0) {
    const char *p = str;
    uint8_t slots = 0;
    while (*p != '\0') {
      if (slots >= MAX_SCHEDULE_SLOTS) {
        return false;
      }
      unsigned int sh = 0, sm = 0, eh = 0, em = 0;
      int consumed = 0;
      if (sscanf(p, " %2u:%2u-%2u:%2u %n", &sh, &sm, &eh, &em, &consumed) != 4 || consumed <= 0) {
        return false;
      }
      if (sh > 24 || sm > 59 || eh > 24 || em > 59) {
        return false;
      }
      out[pos++] = static_cast<uint8_t>(sh);
      out[pos++] = static_cast<uint8_t>(sm);
      out[pos++] = static_cast<uint8_t>(eh);
      out[pos++] = static_cast<uint8_t>(em);
      slots++;
      p += consumed;
      if (*p == ',') {
        p++;
      } else if (*p != '\0') {
        return false;
      }
    }
  }
  // Schedule terminator: 24 ^ 0x80, 0, 24, 0
  out[pos++] = static_cast<uint8_t>(24U ^ 0x80U);
  out[pos++] = 0x00;
  out[pos++] = 24;
  out[pos++] = 0x00;
  out_len = pos;
  return true;
}

/// Decode any ValueType payload into a human-readable string in buf.
inline bool decode_text(ValueType type, const uint8_t *payload, uint8_t len, char *buf, size_t buf_len) {
  if (payload == nullptr || buf == nullptr || buf_len == 0) {
    return false;
  }
  switch (type) {
    case ValueType::VALUE_TYPE_TIME:
      return decode_time(payload, len, buf, buf_len);
    case ValueType::VALUE_TYPE_SCHEDULE:
      return decode_schedule(payload, len, buf, buf_len);
    case ValueType::VALUE_TYPE_TEXT: {
      if (len <= 1) {
        buf[0] = '\0';
        return true;
      }
      const size_t copy_len = std::min(static_cast<size_t>(len - 1), buf_len - 1);
      std::memcpy(buf, payload + 1, copy_len);
      buf[copy_len] = '\0';
      return true;
    }
    default: {
      float val = 0.0f;
      if (!decode_float(type, payload, len, val)) {
        return false;
      }
      if (type == ValueType::VALUE_TYPE_BOOL_SETTING) {
        snprintf(buf, buf_len, "%s", val != 0.0f ? "ON" : "OFF");
      } else if (type == ValueType::VALUE_TYPE_NUMBER || type == ValueType::VALUE_TYPE_INT8 ||
                 type == ValueType::VALUE_TYPE_UINT8 || type == ValueType::VALUE_TYPE_INT16 ||
                 type == ValueType::VALUE_TYPE_INT32) {
        snprintf(buf, buf_len, "%.0f", val);
      } else {
        snprintf(buf, buf_len, "%.2f", val);
      }
      return true;
    }
  }
}

}  // namespace esphome::broetje

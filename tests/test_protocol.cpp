#include "broetje_protocol.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace esphome::broetje;

static void test_parse_get_message() {
  const uint8_t data[] = {220, 194, 0, 11, 6, 61, 5, 25, 240, 36, 62};
  FrameParser parser;
  assert(!parser.in_frame());
  bool got_frame = false;
  for (size_t i = 0; i < sizeof(data); i++) {
    got_frame = parser.feed(data[i], false);
    if (i + 1 < sizeof(data)) {
      assert(parser.in_frame());
    }
  }
  assert(got_frame);
  assert(!parser.in_frame());
  const Frame &f = parser.frame();
  assert(f.destination_address == 0);
  assert(f.source_address == 66);
  assert(f.packet_type == PacketType::PACKET_TYPE_GET);
  assert(f.field_id == 0x053D19F0U);
  assert(f.payload_len == 0);

  // Round-trip serialize
  uint8_t out[MAX_FRAME_LENGTH]{};
  size_t len = f.serialize(out, sizeof(out), false);
  assert(len == sizeof(data));
  assert(std::memcmp(out, data, sizeof(data)) == 0);
}

static void test_parse_ret_message() {
  const uint8_t data[] = {220, 128, 66, 14, 7, 5, 61, 25, 240, 0, 0, 15, 29, 116};
  FrameParser parser;
  assert(!parser.in_frame());
  bool got_frame = false;
  for (size_t i = 0; i < sizeof(data); i++) {
    got_frame = parser.feed(data[i], false);
    if (i + 1 < sizeof(data)) {
      assert(parser.in_frame());
    }
  }
  assert(got_frame);
  assert(!parser.in_frame());
  const Frame &f = parser.frame();
  assert(f.destination_address == 66);
  assert(f.source_address == 0);
  assert(f.packet_type == PacketType::PACKET_TYPE_RET);
  assert(f.field_id == 0x053D19F0U);
  assert(f.payload_len == 3);
  assert(f.payload[0] == 0 && f.payload[1] == 0 && f.payload[2] == 15);

  float bar = 0.0f;
  assert(decode_float(ValueType::VALUE_TYPE_BAR, f.payload, f.payload_len, bar));
  assert(std::fabs(bar - 1.5f) < 0.001f);
}

static void test_inverted_wire_and_garbage() {
  const Frame orig = Frame::make_get(0x42, 0x00, 0x053D19F0U);
  uint8_t wire[MAX_FRAME_LENGTH]{};
  const size_t len = orig.serialize(wire, sizeof(wire), true);
  assert(len == 11);

  FrameParser parser;
  // Leading garbage bytes (inverted)
  assert(!parser.feed(0xFF, true));
  assert(!parser.feed(0x00, true));

  bool got = false;
  for (size_t i = 0; i < len; i++) {
    got = parser.feed(wire[i], true);
  }
  assert(got);
  assert(parser.frame().source_address == 0x42);
  assert(parser.frame().destination_address == 0x00);
  assert(parser.frame().field_id == 0x053D19F0U);
}

static void test_crc_and_length_errors() {
  const uint8_t bad_crc[] = {220, 128, 0, 14, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  FrameParser parser;
  for (uint8_t b : bad_crc) {
    assert(!parser.feed(b, false));
  }
  assert(parser.crc_errors() == 1);
  assert(parser.last_error() == ParseError::PARSE_ERROR_CRC);
  assert(parser.last_error_len() == sizeof(bad_crc));
  assert(std::memcmp(parser.last_error_bytes(), bad_crc, sizeof(bad_crc)) == 0);
  parser.clear_last_error();
  assert(parser.last_error() == ParseError::PARSE_ERROR_NONE);

  const uint8_t bad_len[] = {220, 128, 0, 5};
  for (uint8_t b : bad_len) {
    assert(!parser.feed(b, false));
  }
  assert(parser.length_errors() == 1);
  assert(parser.last_error() == ParseError::PARSE_ERROR_LENGTH);
  assert(parser.last_error_len() == sizeof(bad_len));
  assert(std::memcmp(parser.last_error_bytes(), bad_len, sizeof(bad_len)) == 0);
}

static void test_codecs() {
  uint8_t buf[24]{};
  uint8_t len = 0;
  float val = 0.0f;

  // SignedTemp (positive & negative)
  assert(encode_float(ValueType::VALUE_TYPE_SIGNED_TEMP, -13.125f, 0x01, buf, len));
  assert(len == 3);
  assert(decode_float(ValueType::VALUE_TYPE_SIGNED_TEMP, buf, len, val));
  assert(std::fabs(val - (-13.125f)) < 0.02f);

  // Slope
  assert(encode_float(ValueType::VALUE_TYPE_SLOPE, 0.70f, 0x01, buf, len));
  assert(len == 3);
  assert(decode_float(ValueType::VALUE_TYPE_SLOPE, buf, len, val));
  assert(std::fabs(val - 0.70f) < 0.01f);

  // BoolSetting
  assert(encode_float(ValueType::VALUE_TYPE_BOOL_SETTING, 1.0f, 0x01, buf, len));
  assert(len == 2 && buf[0] == 0x01 && buf[1] == 0x01);
  assert(decode_float(ValueType::VALUE_TYPE_BOOL_SETTING, buf, len, val));
  assert(val == 1.0f);

  // Time: verify SET enable_byte (0x01), ISO weekday (1=Mon..7=Sun), and round-trip decode
  assert(encode_time_str("2025-01-02T12:34:56", buf, len));  // Thursday
  assert(len == 9);
  assert(buf[0] == 0x01);  // SET enable_byte
  assert(buf[1] == 125 && buf[2] == 1 && buf[3] == 2);
  assert(buf[4] == 4);  // Thursday = 4
  assert(buf[5] == 12 && buf[6] == 34 && buf[7] == 56 && buf[8] == 0x00);
  char text[64]{};
  assert(decode_time(buf, len, text, sizeof(text)));
  assert(std::strcmp(text, "2025-01-02T12:34:56") == 0);

  // Additional weekday edge cases (Monday, Saturday, Sunday, leap day)
  assert(iso_day_of_week(2024, 11, 11) == 1);  // Monday
  assert(iso_day_of_week(2023, 11, 11) == 6);  // Saturday
  assert(iso_day_of_week(2026, 12, 27) == 7);  // Sunday
  assert(iso_day_of_week(2024, 2, 29) == 4);   // Leap day Thursday
  assert(iso_day_of_week(2026, 12, 29) == 2);  // Tuesday

  // Schedule
  assert(encode_schedule_str("06:50-07:10,18:30-18:50", buf, len));
  assert(len == 12);
  assert(decode_schedule(buf, len, text, sizeof(text)));
  assert(std::strcmp(text, "06:50-07:10,18:30-18:50") == 0);

  // Empty schedule ("off")
  assert(encode_schedule_str("off", buf, len));
  assert(len == 4);
  assert(decode_schedule(buf, len, text, sizeof(text)));
  assert(std::strcmp(text, "off") == 0);
}

int main() {
  test_parse_get_message();
  test_parse_ret_message();
  test_inverted_wire_and_garbage();
  test_crc_and_length_errors();
  test_codecs();
  printf("All broetje protocol unit tests passed.\n");
  return 0;
}

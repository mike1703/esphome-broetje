#pragma once

#include "broetje.h"
#include "esphome/core/automation.h"
#include <vector>

namespace esphome::broetje {

template<typename... Ts> class SendGetAction final : public Action<Ts...> {
 public:
  explicit SendGetAction(BroetjeComponent *parent) : parent_(parent) {}
  TEMPLATABLE_VALUE(uint32_t, field_id)

  void play(const Ts &...x) override { this->parent_->send_get(this->field_id_.value(x...)); }

 protected:
  BroetjeComponent *parent_;
};

template<typename... Ts> class SetScheduleAction final : public Action<Ts...> {
 public:
  explicit SetScheduleAction(BroetjeComponent *parent) : parent_(parent) {}
  TEMPLATABLE_VALUE(uint32_t, field_id)
  TEMPLATABLE_VALUE(std::string, schedule)

  void play(const Ts &...x) override {
    this->parent_->send_set_schedule(this->field_id_.value(x...), this->schedule_.value(x...).c_str());
  }

 protected:
  BroetjeComponent *parent_;
};

template<typename... Ts> class SetTimeAction final : public Action<Ts...> {
 public:
  explicit SetTimeAction(BroetjeComponent *parent) : parent_(parent) {}
  TEMPLATABLE_VALUE(uint32_t, field_id)
  TEMPLATABLE_VALUE(std::string, time)

  void play(const Ts &...x) override {
    this->parent_->send_set_time(this->field_id_.value(x...), this->time_.value(x...).c_str());
  }

 protected:
  BroetjeComponent *parent_;
};

template<typename... Ts> class SendRawAction final : public Action<Ts...> {
 public:
  explicit SendRawAction(BroetjeComponent *parent) : parent_(parent) {}
  TEMPLATABLE_VALUE(PacketType, packet_type)
  TEMPLATABLE_VALUE(uint32_t, field_id)
  TEMPLATABLE_VALUE(std::vector<uint8_t>, data)

  void play(const Ts &...x) override {
    auto bytes = this->data_.value(x...);
    this->parent_->send_raw(this->packet_type_.value(x...), this->field_id_.value(x...), bytes.data(), bytes.size());
  }

 protected:
  BroetjeComponent *parent_;
};

}  // namespace esphome::broetje

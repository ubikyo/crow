#include "crow_light.h"

#include <cstring>

#include "esphome/components/api/api_server.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/core/progmem.h"
#include "esphome/core/string_ref.h"

namespace esphome::crow_light {

static const char *const TAG = "crow.light";

// Design system
static const uint32_t COLOR_ON = 0xEAB308;
static const uint32_t COLOR_OFF = 0x424752;
static const uint32_t COLOR_UNAVAILABLE = 0x20242C;
static const uint32_t PENDING_TIMEOUT_MS = 5000;

// ---------------------------------------------------------------------------
// LightEntity

void LightEntity::subscribe() {
  api::global_api_server->subscribe_home_assistant_state(this->entity_id_, nullptr,
                                                         [this](StringRef state) { this->on_state_(state.c_str()); });
}

void LightEntity::on_state_(const char *state) {
  ESP_LOGD(TAG, "'%s': state '%s'", this->entity_id_, state);
  if (strcmp(state, "on") == 0) {
    this->set_state_(State::ON);
  } else if (strcmp(state, "off") == 0) {
    this->set_state_(State::OFF);
  } else if (strcmp(state, "unavailable") == 0) {
    this->set_state_(State::UNAVAILABLE);
  } else {
    this->set_state_(State::UNKNOWN);
  }
}

void LightEntity::set_state_(State state) {
  // Any state report from Home Assistant ends a pending command.
  const bool changed = state != this->state_ || this->pending_;
  this->state_ = state;
  this->pending_ = false;
  if (changed)
    this->crow_->item_changed(this->item_);
}

void LightEntity::on_connection(bool connected) {
  // Home Assistant re-sends every subscribed state when it reconnects.
  if (!connected)
    this->set_state_(State::UNKNOWN);
}

uint32_t LightEntity::color(uint32_t base) const {
  switch (this->state_) {
    case State::ON:
      return COLOR_ON;
    case State::OFF:
      return COLOR_OFF;
    default:
      return COLOR_UNAVAILABLE;
  }
}

const char *LightEntity::state_text() const {
  if (this->pending_)
    return "Envoi…";
  switch (this->state_) {
    case State::ON:
      return "Allumé";
    case State::OFF:
      return "Éteint";
    default:
      return "Indisponible";
  }
}

void LightEntity::select() {
  if (this->pending_)
    return;  // wait for the confirmation of the previous command
  if (!this->crow_->is_ha_connected() || (this->state_ != State::ON && this->state_ != State::OFF)) {
    ESP_LOGW(TAG, "'%s': state unknown, command disabled", this->entity_id_);
    return;
  }
  this->send_(this->state_ == State::OFF);
}

void LightEntity::send_(bool on) {
  static const char SERVICE_ON[] PROGMEM = "homeassistant.turn_on";
  static const char SERVICE_OFF[] PROGMEM = "homeassistant.turn_off";
  static const char ENTITY_ID_KEY[] PROGMEM = "entity_id";

  api::HomeassistantActionRequest request;
  request.service = on ? ProgmemStringRef::from_lit(SERVICE_ON) : ProgmemStringRef::from_lit(SERVICE_OFF);
  request.data.init(1);
  auto &entity = request.data.emplace_back();
  entity.key = ProgmemStringRef::from_lit(ENTITY_ID_KEY);
  entity.value = ProgmemStringRef(StringRef(this->entity_id_));
  api::global_api_server->send_homeassistant_action(request);

  ESP_LOGI(TAG, "'%s': turn %s requested", this->entity_id_, on ? "on" : "off");
  this->pending_ = true;
  this->pending_since_ = millis();
  this->crow_->item_changed(this->item_);
}

void LightEntity::check_pending(uint32_t now) {
  if (!this->pending_ || now - this->pending_since_ < PENDING_TIMEOUT_MS)
    return;
  // No state change from Home Assistant: show the last confirmed state again.
  ESP_LOGW(TAG, "'%s': command not confirmed by Home Assistant", this->entity_id_);
  this->pending_ = false;
  this->crow_->item_changed(this->item_);
}

// ---------------------------------------------------------------------------
// CrowLight

void CrowLight::set_category(const char *title, const char *header, const char *icon, uint32_t color) {
  this->title_ = title;
  this->header_ = header;
  this->icon_ = icon;
  this->color_ = color;
}

void CrowLight::add_room(const char *title, const char *header, const char *icon) {
  this->rooms_.push_back(Room{title, header, icon});
}

void CrowLight::add_light(uint8_t room, const char *title, const char *icon, const char *entity_id) {
  this->lights_.push_back(Light{room, title, icon, std::make_unique<LightEntity>(this->crow_, entity_id)});
}

void CrowLight::setup() {
  const uint16_t category =
      this->crow_->add_item(0, this->title_, this->header_, this->icon_, this->color_, crow::ORDER_LIGHT);
  std::vector<uint16_t> room_items;
  room_items.reserve(this->rooms_.size());
  for (const auto &room : this->rooms_)
    room_items.push_back(this->crow_->add_item(category, room.title, room.header, room.icon, this->color_));

  for (auto &light : this->lights_) {
    const uint16_t item =
        this->crow_->add_item(room_items[light.room], light.title, light.title, light.icon, COLOR_UNAVAILABLE);
    light.entity->set_item(item);
    this->crow_->set_delegate(item, light.entity.get());
    light.entity->subscribe();
  }
}

void CrowLight::loop() {
  const uint32_t now = millis();
  for (auto &light : this->lights_)
    light.entity->check_pending(now);
}

void CrowLight::dump_config() {
  ESP_LOGCONFIG(TAG, "Crow light:");
  ESP_LOGCONFIG(TAG, "  Rooms: %u", static_cast<unsigned>(this->rooms_.size()));
  for (const auto &light : this->lights_)
    ESP_LOGCONFIG(TAG, "  - %s / %s (%s)", this->rooms_[light.room].title, light.title, light.entity->entity_id());
}

}  // namespace esphome::crow_light

#include "crow_light.h"

#include <cstdio>
#include <cstdlib>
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
// Brightness slider: no request per detent
static const uint8_t BRIGHTNESS_STEP = 5;
static const uint32_t SEND_IDLE_MS = 350;      // send once the knob rests
static const uint32_t SEND_INTERVAL_MS = 800;  // or periodically while turning
static const uint32_t HOLD_LOCAL_MS = 1500;    // keep the local value shown after the last change

static const char SERVICE_TURN_ON[] PROGMEM = "homeassistant.turn_on";
static const char SERVICE_TURN_OFF[] PROGMEM = "homeassistant.turn_off";
static const char SERVICE_LIGHT_ON[] PROGMEM = "light.turn_on";
static const char KEY_ENTITY_ID[] PROGMEM = "entity_id";
static const char KEY_BRIGHTNESS_PCT[] PROGMEM = "brightness_pct";

// ---------------------------------------------------------------------------
// Home Assistant state

void LightEntity::subscribe() {
  api::global_api_server->subscribe_home_assistant_state(this->entity_id_, nullptr,
                                                         [this](StringRef state) { this->on_state_(state.c_str()); });
  if (this->dimmable_) {
    api::global_api_server->subscribe_home_assistant_state(
        this->entity_id_, "brightness", [this](StringRef value) { this->on_brightness_(value.c_str()); });
  }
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

void LightEntity::on_brightness_(const char *value) {
  // 0..255, "None" while the light is off
  char *end = nullptr;
  const long raw = strtol(value, &end, 10);
  if (end == value || raw <= 0)
    return;
  const long clamped = raw > 255 ? 255 : raw;
  const auto percent = static_cast<uint8_t>((clamped * 100 + 127) / 255);
  ESP_LOGD(TAG, "'%s': brightness %u %%", this->entity_id_, percent);
  const uint8_t shown = percent < 1 ? 1 : percent;
  if (shown == this->brightness_)
    return;
  this->brightness_ = shown;
  if (!this->adjusting_)
    this->changed_();
}

void LightEntity::set_state_(State state) {
  // Any state report from Home Assistant ends a pending command.
  const bool changed = state != this->state_ || this->pending_;
  this->state_ = state;
  this->pending_ = false;
  if (changed)
    this->changed_();
}

void LightEntity::on_connection(bool connected) {
  // Home Assistant re-sends every subscribed state when it reconnects.
  if (!connected) {
    this->dirty_ = false;
    this->adjusting_ = false;
    this->set_state_(State::UNKNOWN);
  }
}

bool LightEntity::available_() const {
  return this->crow_->is_ha_connected() && (this->state_ == State::ON || this->state_ == State::OFF);
}

// ---------------------------------------------------------------------------
// Rendering

uint32_t LightEntity::color(uint32_t base) const {
  switch (this->state_) {
    case State::ON:
      return COLOR_ON;
    case State::OFF:
      return this->adjusting_ && this->local_ > 0 ? COLOR_ON : COLOR_OFF;
    default:
      return COLOR_UNAVAILABLE;
  }
}

crow::ItemState LightEntity::state() const {
  if (this->state_ != State::ON && this->state_ != State::OFF)
    return crow::ItemState::label("Indisponible");
  return crow::ItemState::toggle(this->state_ == State::ON, this->pending_);
}

uint8_t LightEntity::shown_brightness_() const {
  if (this->adjusting_)
    return this->local_;
  return this->state_ == State::ON ? this->brightness_ : 0;
}

crow::ControlView LightEntity::control_view() const {
  crow::ControlView view;
  view.color = COLOR_ON;
  if (!this->available_()) {
    view.value = 0;
    view.text = "-";
    return view;
  }
  const uint8_t value = this->shown_brightness_();
  view.value = value;
  if (value == 0) {
    view.text = "Éteint";
  } else {
    snprintf(this->text_, sizeof(this->text_), "%u %%", value);
    view.text = this->text_;
  }
  return view;
}

// ---------------------------------------------------------------------------
// Commands

void LightEntity::select() { this->toggle_(); }

void LightEntity::toggle_() {
  if (this->pending_)
    return;  // wait for the confirmation of the previous command
  if (!this->available_()) {
    ESP_LOGW(TAG, "'%s': state unknown, command disabled", this->entity_id_);
    return;
  }
  this->dirty_ = false;
  this->adjusting_ = false;
  this->send_switch_(this->state_ == State::OFF);
}

void LightEntity::control_enter() {
  this->in_control_ = true;
  this->adjusting_ = false;
  this->dirty_ = false;
}

void LightEntity::control_rotate(int8_t direction) {
  if (!this->available_())
    return;
  const int current = this->shown_brightness_();
  int next = current + direction * BRIGHTNESS_STEP;
  next = next < 0 ? 0 : (next > 100 ? 100 : next);
  if (next == current)
    return;
  this->local_ = static_cast<uint8_t>(next);
  this->adjusting_ = true;
  this->dirty_ = true;
  this->last_rotate_ = millis();
  this->changed_();
}

void LightEntity::control_press() { this->toggle_(); }

void LightEntity::control_exit() {
  if (this->dirty_)
    this->send_brightness_(this->local_);
  this->in_control_ = false;
  this->adjusting_ = false;
}

void LightEntity::loop(uint32_t now) {
  if (this->dirty_ && (now - this->last_rotate_ >= SEND_IDLE_MS || now - this->last_send_ >= SEND_INTERVAL_MS))
    this->send_brightness_(this->local_);

  if (this->adjusting_ && !this->dirty_ && now - this->last_rotate_ >= HOLD_LOCAL_MS) {
    // Back to the value confirmed by Home Assistant.
    this->adjusting_ = false;
    this->changed_();
  }

  if (this->pending_ && now - this->pending_since_ >= PENDING_TIMEOUT_MS) {
    ESP_LOGW(TAG, "'%s': command not confirmed by Home Assistant", this->entity_id_);
    this->pending_ = false;
    this->changed_();
  }
}

void LightEntity::send_switch_(bool on) {
  api::HomeassistantActionRequest request;
  request.service = on ? ProgmemStringRef::from_lit(SERVICE_TURN_ON) : ProgmemStringRef::from_lit(SERVICE_TURN_OFF);
  request.data.init(1);
  auto &entity = request.data.emplace_back();
  entity.key = ProgmemStringRef::from_lit(KEY_ENTITY_ID);
  entity.value = ProgmemStringRef(StringRef(this->entity_id_));
  api::global_api_server->send_homeassistant_action(request);

  ESP_LOGI(TAG, "'%s': turn %s requested", this->entity_id_, on ? "on" : "off");
  this->pending_ = true;
  this->pending_since_ = millis();
  this->changed_();
}

void LightEntity::send_brightness_(uint8_t percent) {
  this->dirty_ = false;
  this->last_send_ = millis();
  if (!this->available_())
    return;
  if (percent == 0) {
    this->send_switch_(false);
    return;
  }
  char value[4];
  snprintf(value, sizeof(value), "%u", percent);

  api::HomeassistantActionRequest request;
  request.service = ProgmemStringRef::from_lit(SERVICE_LIGHT_ON);
  request.data.init(2);
  auto &entity = request.data.emplace_back();
  entity.key = ProgmemStringRef::from_lit(KEY_ENTITY_ID);
  entity.value = ProgmemStringRef(StringRef(this->entity_id_));
  auto &brightness = request.data.emplace_back();
  brightness.key = ProgmemStringRef::from_lit(KEY_BRIGHTNESS_PCT);
  brightness.value = ProgmemStringRef(StringRef(value));
  api::global_api_server->send_homeassistant_action(request);  // encoded synchronously

  ESP_LOGI(TAG, "'%s': brightness %u %% requested", this->entity_id_, percent);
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

void CrowLight::add_light(uint8_t room, const char *title, const char *header, const char *icon, const char *entity_id,
                          bool dimmable) {
  this->lights_.push_back(Light{room, title, header, icon, std::make_unique<LightEntity>(this->crow_, entity_id, dimmable)});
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
        this->crow_->add_item(room_items[light.room], light.title, light.header, light.icon, COLOR_UNAVAILABLE);
    light.entity->set_item(item);
    this->crow_->set_delegate(item, light.entity.get());
    light.entity->subscribe();
  }
}

void CrowLight::loop() {
  const uint32_t now = millis();
  for (auto &light : this->lights_)
    light.entity->loop(now);
}

void CrowLight::dump_config() {
  ESP_LOGCONFIG(TAG, "Crow light:");
  ESP_LOGCONFIG(TAG, "  Rooms: %u", static_cast<unsigned>(this->rooms_.size()));
  for (const auto &light : this->lights_)
    ESP_LOGCONFIG(TAG, "  - %s / %s (%s%s)", this->rooms_[light.room].title, light.title, light.entity->entity_id(),
                  light.entity->is_dimmable() ? ", dimmable" : "");
}

}  // namespace esphome::crow_light

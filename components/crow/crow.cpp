#include "crow.h"

#include <cstdio>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

#ifdef USE_API
#include "esphome/components/api/api_server.h"
#endif

namespace esphome::crow {

static const char *const TAG = "crow";
static const char *const VERSION = "0.3.0-dev";

// Design system
static const uint32_t COLOR_DOT_INACTIVE = 0x424752;
static const uint32_t COLOR_TEXT_SECONDARY = 0x9CA3AF;
static const int32_t DOT_SIZE = 10;
static const int32_t DOT_SIZE_ACTIVE = 16;
static const int32_t DOT_PITCH = 28;  // distance between dot centres
static const lv_opa_t DISC_GRADIENT_DARKEN = 70;  // bottom of the icon disc
static const uint32_t COLOR_TOGGLE_ON = 0x1F8A4C;
static const uint32_t COLOR_TOGGLE_OFF = 0x424752;
static const uint32_t COLOR_TOGGLE_TEXT_OFF = 0xD1D5DB;

CrowComponent::CrowComponent() {
  // Node 0: implicit root, its children are the home categories.
  this->items_.push_back(MenuItem{"", "", "", 0});
  this->path_.push_back(0);
}

void CrowComponent::set_view(lv_obj_t **header, lv_obj_t **disc, lv_obj_t **icon, lv_obj_t **title,
                             lv_obj_t **pager) {
  this->header_ref_ = header;
  this->disc_ref_ = disc;
  this->icon_ref_ = icon;
  this->title_ref_ = title;
  this->pager_ref_ = pager;
}

uint16_t CrowComponent::add_item(uint16_t parent, const char *title, const char *header, const char *icon,
                                 uint32_t color, uint8_t order) {
  if (parent >= this->items_.size()) {
    ESP_LOGE(TAG, "Invalid parent %u for '%s'", parent, title);
    return 0;
  }
  const auto index = static_cast<uint16_t>(this->items_.size());
  this->items_.push_back(MenuItem{title, header, icon, color, order});
  // Keep siblings sorted by order, insertion order among equals.
  auto &children = this->items_[parent].children;
  auto pos = children.end();
  while (pos != children.begin() && this->items_[*(pos - 1)].order > order)
    --pos;
  children.insert(pos, index);
  if (this->ready_ && parent == this->current_node_())
    this->render_level_();
  return index;
}

void CrowComponent::set_delegate(uint16_t index, ItemDelegate *delegate) {
  if (index > 0 && index < this->items_.size())
    this->items_[index].delegate = delegate;
}

void CrowComponent::item_changed(uint16_t index) {
  if (!this->ready_)
    return;
  if (this->control_ != 0) {
    if (this->control_ == index)
      this->render_control_();
    return;
  }
  const MenuItem &node = this->items_[this->current_node_()];
  if (!node.children.empty() && node.children[node.selected] == index)
    this->render_selection_();
}

void CrowComponent::setup() {
  ESP_LOGI(TAG, "Initializing Crow %s", VERSION);

  this->header_ = *this->header_ref_;
  this->disc_ = *this->disc_ref_;
  this->icon_ = *this->icon_ref_;
  this->title_ = *this->title_ref_;
  this->pager_ = *this->pager_ref_;
  this->state_ = deref_(this->state_ref_);
  this->toggle_ = deref_(this->toggle_ref_);
  this->toggle_text_ = deref_(this->toggle_text_ref_);
  this->toggle_knob_ = deref_(this->toggle_knob_ref_);
  this->arc_ = deref_(this->arc_ref_);
  if (this->header_ == nullptr || this->disc_ == nullptr || this->icon_ == nullptr || this->title_ == nullptr ||
      this->pager_ == nullptr) {
    ESP_LOGE(TAG, "LVGL view widgets are not available");
    this->mark_failed();
    return;
  }

  // Physical clockwise rotation must always mean NEXT.
  const Input cw = this->reverse_rotation_ ? Input::PREVIOUS : Input::NEXT;
  const Input ccw = this->reverse_rotation_ ? Input::NEXT : Input::PREVIOUS;
  this->encoder_->add_on_clockwise_callback([this, cw]() { this->on_rotation_(cw); });
  this->encoder_->add_on_anticlockwise_callback([this, ccw]() { this->on_rotation_(ccw); });
  this->button_->add_on_state_callback([this](bool state) { this->on_button_(state); });

  this->create_pager_();
  this->last_activity_ = millis();
  this->ready_ = true;
  this->render_level_();
}

void CrowComponent::loop() {
  if (!this->ready_)
    return;
  const uint32_t now = millis();

  // Long press: fires once while the button is still held.
  if (this->pressed_ && !this->long_fired_ && !this->swallow_release_ &&
      now - this->press_start_ >= this->long_press_ms_) {
    this->long_fired_ = true;
    this->handle_input(Input::BACK);
  }

  this->check_inactivity_(now);
  this->check_connection_();
}

void CrowComponent::check_connection_() {
#ifdef USE_API
  // Home Assistant subscribes to states; a log viewer does not.
  const bool connected = api::global_api_server != nullptr && api::global_api_server->is_connected(true);
#else
  const bool connected = false;
#endif
  if (connected == this->connected_)
    return;
  this->connected_ = connected;
  ESP_LOGI(TAG, "Home Assistant %s", connected ? "connected" : "disconnected");
  for (auto &item : this->items_) {
    if (item.delegate != nullptr)
      item.delegate->on_connection(connected);
  }
  if (this->control_ != 0) {
    this->render_control_();
  } else {
    this->render_selection_();
  }
}

void CrowComponent::dump_config() {
  ESP_LOGCONFIG(TAG, "Crow:");
  ESP_LOGCONFIG(TAG, "  Version: %s", VERSION);
  ESP_LOGCONFIG(TAG, "  Hardware: CrowPanel 2.1 (480 x 480)");
  ESP_LOGCONFIG(TAG, "  Menu items: %u", static_cast<unsigned>(this->items_.size() - 1));
  ESP_LOGCONFIG(TAG, "  Reverse rotation: %s", YESNO(this->reverse_rotation_));
  ESP_LOGCONFIG(TAG, "  Long press: %u ms", static_cast<unsigned>(this->long_press_ms_));
  ESP_LOGCONFIG(TAG, "  Menu timeout: %u ms", static_cast<unsigned>(this->menu_timeout_ms_));
  ESP_LOGCONFIG(TAG, "  Screen timeout: %u ms%s", static_cast<unsigned>(this->screen_timeout_ms_),
                this->backlight_ == nullptr ? " (no backlight configured)" : "");
}

// ---------------------------------------------------------------------------
// Inputs

bool CrowComponent::consume_wake_() {
  this->last_activity_ = millis();
  if (!this->screen_off_)
    return false;
  this->set_screen_(true);
  return true;  // the input that woke the screen does nothing else
}

void CrowComponent::on_rotation_(Input input) {
  if (this->consume_wake_())
    return;
  this->handle_input(input);
}

void CrowComponent::on_button_(bool pressed) {
  if (pressed) {
    this->pressed_ = true;
    this->long_fired_ = false;
    this->press_start_ = millis();
    this->swallow_release_ = this->consume_wake_();
    return;
  }
  if (!this->pressed_)
    return;
  this->pressed_ = false;
  this->last_activity_ = millis();
  if (this->swallow_release_) {
    this->swallow_release_ = false;
    return;
  }
  if (!this->long_fired_)
    this->handle_input(Input::SELECT);
}

void CrowComponent::handle_input(Input input) {
  if (!this->ready_)
    return;
  if (this->control_ != 0) {
    ItemDelegate *delegate = this->items_[this->control_].delegate;
    switch (input) {
      case Input::NEXT:
        delegate->control_rotate(1);
        break;
      case Input::PREVIOUS:
        delegate->control_rotate(-1);
        break;
      case Input::SELECT:
        delegate->control_press();
        break;
      case Input::BACK:
        this->exit_control_();
        break;
    }
    return;
  }
  MenuItem &node = this->items_[this->current_node_()];
  const auto count = static_cast<int>(node.children.size());

  switch (input) {
    case Input::NEXT:
    case Input::PREVIOUS: {
      if (count < 2)
        return;
      const int step = input == Input::NEXT ? 1 : count - 1;
      node.selected = static_cast<uint16_t>((node.selected + step) % count);
      this->render_selection_();
      break;
    }
    case Input::SELECT: {
      if (count == 0)
        return;
      const uint16_t child = node.children[node.selected];
      if (this->items_[child].children.empty()) {
        // Leaf: the module behind the entry performs the action.
        ItemDelegate *delegate = this->items_[child].delegate;
        if (delegate != nullptr && delegate->has_control()) {
          this->enter_control_(child);
        } else if (delegate != nullptr) {
          delegate->select();
        } else {
          ESP_LOGI(TAG, "Selected '%s' (no action)", this->items_[child].title);
        }
        return;
      }
      this->path_.push_back(child);
      this->render_level_();
      break;
    }
    case Input::BACK:
      if (this->path_.size() <= 1)
        return;
      this->path_.pop_back();
      this->render_level_();
      break;
  }
}

void CrowComponent::go_home() {
  if (this->control_ != 0) {
    this->items_[this->control_].delegate->control_exit();
    this->control_ = 0;
  }
  if (this->path_.size() <= 1) {
    if (this->ready_)
      this->render_level_();
    return;
  }
  this->path_.resize(1);
  if (this->ready_)
    this->render_level_();
}

void CrowComponent::wake() { this->consume_wake_(); }

void CrowComponent::check_inactivity_(uint32_t now) {
  if (this->pressed_)
    return;
  const uint32_t idle = now - this->last_activity_;
  if (this->menu_timeout_ms_ > 0 && idle >= this->menu_timeout_ms_ && (this->path_.size() > 1 || this->control_ != 0)) {
    ESP_LOGD(TAG, "Menu timeout: back to home");
    this->go_home();
  }
  if (this->screen_timeout_ms_ > 0 && idle >= this->screen_timeout_ms_ && !this->screen_off_ &&
      this->backlight_ != nullptr) {
    ESP_LOGD(TAG, "Screen timeout: backlight off");
    this->set_screen_(false);
  }
}

void CrowComponent::set_screen_(bool on) {
  this->screen_off_ = !on;
  if (this->backlight_ == nullptr)
    return;
  auto call = on ? this->backlight_->turn_on() : this->backlight_->turn_off();
  call.set_transition_length(0);
  call.perform();
}

// ---------------------------------------------------------------------------
// Rendering: only the widgets whose content changes are touched.

void CrowComponent::create_pager_() {
  for (auto &dot : this->dots_) {
    dot = lv_obj_create(this->pager_);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, DOT_SIZE, DOT_SIZE);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(dot, lv_color_hex(COLOR_DOT_INACTIVE), LV_PART_MAIN);
    lv_obj_set_clickable(dot, false);
    lv_obj_set_hidden(dot, true);
  }
  // Counter for long lists ("3 / 12"), same font as the header.
  this->counter_ = lv_label_create(this->pager_);
  lv_obj_set_style_text_font(this->counter_, lv_obj_get_style_text_font(this->header_, LV_PART_MAIN), LV_PART_MAIN);
  lv_obj_set_style_text_color(this->counter_, lv_color_hex(COLOR_TEXT_SECONDARY), LV_PART_MAIN);
  lv_obj_align(this->counter_, LV_ALIGN_CENTER, 0, 0);
  lv_obj_set_hidden(this->counter_, true);
}

void CrowComponent::enter_control_(uint16_t item) {
  this->control_ = item;
  this->items_[item].delegate->control_enter();
  lv_obj_set_hidden(this->pager_, true);
  if (this->arc_ != nullptr)
    lv_obj_set_hidden(this->arc_, false);
  this->render_control_();
}

void CrowComponent::exit_control_() {
  if (this->control_ == 0)
    return;
  this->items_[this->control_].delegate->control_exit();
  this->control_ = 0;
  this->render_level_();
}

void CrowComponent::render_control_() {
  const MenuItem &item = this->items_[this->control_];
  const ControlView view = item.delegate->control_view();
  const lv_color_t color = lv_color_hex(item.delegate->color(item.color));

  lv_label_set_text_static(this->header_, item.header);
  lv_obj_set_hidden(this->header_, false);
  lv_label_set_text(this->title_, view.text);
  lv_label_set_text_static(this->icon_, item.icon);
  lv_obj_set_style_bg_color(this->disc_, color, LV_PART_MAIN);
  lv_obj_set_style_bg_grad_color(this->disc_, lv_color_darken(color, DISC_GRADIENT_DARKEN), LV_PART_MAIN);
  if (this->arc_ != nullptr) {
    lv_arc_set_value(this->arc_, view.value);
    lv_obj_set_style_arc_color(this->arc_, lv_color_hex(view.color), LV_PART_INDICATOR);
  }
  this->render_state_(item);
}

void CrowComponent::render_state_(const MenuItem &item) {
  const ItemState state = item.delegate != nullptr ? item.delegate->state() : ItemState::none();
  if (this->state_ != nullptr) {
    if (state.kind == ItemState::Kind::TEXT)
      lv_label_set_text_static(this->state_, state.text);
    lv_obj_set_hidden(this->state_, state.kind != ItemState::Kind::TEXT);
  }
  if (this->toggle_ == nullptr)
    return;
  if (state.kind != ItemState::Kind::TOGGLE) {
    lv_obj_set_hidden(this->toggle_, true);
    return;
  }
  lv_obj_set_style_bg_color(this->toggle_, lv_color_hex(state.on ? COLOR_TOGGLE_ON : COLOR_TOGGLE_OFF), LV_PART_MAIN);
  lv_obj_set_style_opa(this->toggle_, state.busy ? LV_OPA_50 : LV_OPA_COVER, LV_PART_MAIN);
  if (this->toggle_knob_ != nullptr)
    lv_obj_align(this->toggle_knob_, state.on ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, state.on ? -6 : 6, 0);
  if (this->toggle_text_ != nullptr) {
    lv_label_set_text_static(this->toggle_text_, state.on ? "ON" : "OFF");
    lv_obj_set_style_text_color(this->toggle_text_, lv_color_hex(state.on ? 0xFFFFFF : COLOR_TOGGLE_TEXT_OFF),
                                LV_PART_MAIN);
    lv_obj_align(this->toggle_text_, state.on ? LV_ALIGN_LEFT_MID : LV_ALIGN_RIGHT_MID, state.on ? 20 : -16, 0);
  }
  lv_obj_set_hidden(this->toggle_, false);
}

void CrowComponent::render_level_() {
  const MenuItem &node = this->items_[this->current_node_()];
  const auto count = static_cast<int>(node.children.size());

  lv_obj_set_hidden(this->pager_, false);
  if (this->arc_ != nullptr)
    lv_obj_set_hidden(this->arc_, true);

  // Header: hidden on the home screen, parent name on sub-levels.
  if (this->path_.size() > 1) {
    lv_label_set_text_static(this->header_, node.header);
    lv_obj_set_hidden(this->header_, false);
  } else {
    lv_obj_set_hidden(this->header_, true);
  }

  const bool use_dots = count > 1 && count <= MAX_DOTS;
  for (int i = 0; i < MAX_DOTS; i++) {
    lv_obj_t *dot = this->dots_[i];
    if (use_dots && i < count) {
      // Centre-aligned: resizing the active dot keeps it in place.
      lv_obj_align(dot, LV_ALIGN_CENTER, (2 * i - (count - 1)) * DOT_PITCH / 2, 0);
      lv_obj_set_size(dot, DOT_SIZE, DOT_SIZE);
      lv_obj_set_style_bg_color(dot, lv_color_hex(COLOR_DOT_INACTIVE), LV_PART_MAIN);
      lv_obj_set_hidden(dot, false);
    } else {
      lv_obj_set_hidden(dot, true);
    }
  }
  this->active_dot_ = -1;
  if (count > MAX_DOTS) {
    lv_obj_set_hidden(this->counter_, false);
  } else {
    lv_obj_set_hidden(this->counter_, true);
  }

  if (count == 0) {
    lv_label_set_text_static(this->title_, "Aucun élément");
    lv_label_set_text_static(this->icon_, "");
    lv_obj_set_hidden(this->disc_, true);
    if (this->state_ != nullptr)
      lv_obj_set_hidden(this->state_, true);
    if (this->toggle_ != nullptr)
      lv_obj_set_hidden(this->toggle_, true);
    return;
  }
  lv_obj_set_hidden(this->disc_, false);
  this->render_selection_();
}

void CrowComponent::render_selection_() {
  const MenuItem &node = this->items_[this->current_node_()];
  const auto count = static_cast<int>(node.children.size());
  if (count == 0)
    return;
  const int index = node.selected < count ? node.selected : 0;
  const MenuItem &item = this->items_[node.children[index]];
  const lv_color_t color = lv_color_hex(item.delegate ? item.delegate->color(item.color) : item.color);

  lv_label_set_text_static(this->title_, item.title);
  lv_label_set_text_static(this->icon_, item.icon);
  this->render_state_(item);
  lv_obj_set_style_bg_color(this->disc_, color, LV_PART_MAIN);
  lv_obj_set_style_bg_grad_color(this->disc_, lv_color_darken(color, DISC_GRADIENT_DARKEN), LV_PART_MAIN);

  if (count > 1 && count <= MAX_DOTS) {
    if (this->active_dot_ >= 0 && this->active_dot_ != index) {
      lv_obj_set_size(this->dots_[this->active_dot_], DOT_SIZE, DOT_SIZE);
      lv_obj_set_style_bg_color(this->dots_[this->active_dot_], lv_color_hex(COLOR_DOT_INACTIVE), LV_PART_MAIN);
    }
    lv_obj_set_size(this->dots_[index], DOT_SIZE_ACTIVE, DOT_SIZE_ACTIVE);
    lv_obj_set_style_bg_color(this->dots_[index], color, LV_PART_MAIN);
    this->active_dot_ = static_cast<int16_t>(index);
  } else if (count > MAX_DOTS) {
    char text[24];
    snprintf(text, sizeof(text), "%d / %d", index + 1, count);
    lv_label_set_text(this->counter_, text);
  }
}

}  // namespace esphome::crow

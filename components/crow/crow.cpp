#include "crow.h"

#include <cstring>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

#ifdef USE_API
#include "esphome/components/api/api_server.h"
#endif

namespace esphome::crow {

static const char *const TAG = "crow";
static const char *const VERSION = "0.4.0-dev";

// Colours and sizes are set in the UI package (packages/ui/startup.yaml).

CrowComponent::CrowComponent() {
  // Node 0: implicit root, its children are the rooms.
  this->items_.push_back(MenuItem{"", "", 0});
  this->path_.push_back(0);
}

uint16_t CrowComponent::add_item(uint16_t parent, const char *title, const char *icon, uint32_t color,
                                 uint8_t order) {
  if (parent >= this->items_.size()) {
    ESP_LOGE(TAG, "Invalid parent %u for '%s'", parent, title);
    return 0;
  }
  const auto index = static_cast<uint16_t>(this->items_.size());
  this->items_.push_back(MenuItem{title, icon, color, order});
  // Keep siblings sorted by order, insertion order among equals.
  auto &children = this->items_[parent].children;
  auto pos = children.end();
  while (pos != children.begin() && this->items_[*(pos - 1)].order > order)
    --pos;
  children.insert(pos, index);
  if (this->ready_ && parent == this->current_node_())
    this->render_();
  return index;
}

uint16_t CrowComponent::find_or_add_item(uint16_t parent, const char *title, const char *icon, uint32_t color,
                                         uint8_t order) {
  if (parent < this->items_.size()) {
    for (uint16_t child : this->items_[parent].children) {
      if (strcmp(this->items_[child].title, title) == 0)
        return child;
    }
  }
  return this->add_item(parent, title, icon, color, order);
}

void CrowComponent::set_delegate(uint16_t index, ItemDelegate *delegate) {
  if (index > 0 && index < this->items_.size())
    this->items_[index].delegate = delegate;
}

uint16_t CrowComponent::selected_item_() const {
  const MenuItem &node = this->items_[this->current_node_()];
  if (node.children.empty())
    return 0;
  return node.children[node.selected < node.children.size() ? node.selected : 0];
}

void CrowComponent::item_changed(uint16_t index) {
  if (this->ready_ && index != 0 && index == this->selected_item_())
    this->render_device_(this->items_[index]);
}

void CrowComponent::setup() {
  ESP_LOGI(TAG, "Initializing Crow %s", VERSION);

  const ViewRefs &r = this->refs_;
  lv_obj_t **refs[] = {r.pill, r.icon, r.icon_prev, r.icon_next, r.title, r.value, r.name, r.note, r.arc};
  for (lv_obj_t **ref : refs) {
    if (ref == nullptr || *ref == nullptr) {
      ESP_LOGE(TAG, "LVGL view widgets are not available");
      this->mark_failed();
      return;
    }
  }
  this->pill_ = *r.pill;
  this->icon_ = *r.icon;
  this->icon_prev_ = *r.icon_prev;
  this->icon_next_ = *r.icon_next;
  this->title_ = *r.title;
  this->value_ = *r.value;
  this->name_ = *r.name;
  this->note_ = *r.note;
  this->arc_ = *r.arc;

  // Physical clockwise rotation must always mean NEXT.
  const Input cw = this->reverse_rotation_ ? Input::PREVIOUS : Input::NEXT;
  const Input ccw = this->reverse_rotation_ ? Input::NEXT : Input::PREVIOUS;
  this->encoder_->add_on_clockwise_callback([this, cw]() { this->on_rotation_(cw); });
  this->encoder_->add_on_anticlockwise_callback([this, ccw]() { this->on_rotation_(ccw); });
  this->button_->add_on_state_callback([this](bool state) { this->on_button_(state); });

  this->last_activity_ = millis();
  this->ready_ = true;
  this->render_();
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
  this->render_();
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
      this->render_();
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
      this->render_();
      break;
    }
    case Input::BACK:
      if (this->path_.size() <= 1)
        return;
      this->path_.pop_back();
      this->render_();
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
      this->render_();
    return;
  }
  this->path_.resize(1);
  if (this->ready_)
    this->render_();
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

void CrowComponent::enter_control_(uint16_t item) {
  this->control_ = item;
  this->items_[item].delegate->control_enter();
  this->render_();
}

void CrowComponent::exit_control_() {
  if (this->control_ == 0)
    return;
  this->items_[this->control_].delegate->control_exit();
  this->control_ = 0;
  this->render_();
}

void CrowComponent::show_carousel_(bool show) {
  lv_obj_set_hidden(this->icon_, !show);
  lv_obj_set_hidden(this->title_, !show);
  if (!show) {
    lv_obj_set_hidden(this->pill_, true);
    lv_obj_set_hidden(this->icon_prev_, true);
    lv_obj_set_hidden(this->icon_next_, true);
  }
}

void CrowComponent::show_device_(bool show) {
  lv_obj_set_hidden(this->value_, !show);
  lv_obj_set_hidden(this->name_, !show);
  if (!show) {
    lv_obj_set_hidden(this->note_, true);
    lv_obj_set_hidden(this->arc_, true);
  }
}

void CrowComponent::render_() {
  if (!this->ready_)
    return;
  const MenuItem &node = this->items_[this->current_node_()];
  const auto count = static_cast<int>(node.children.size());
  if (count == 0) {
    this->show_device_(false);
    this->show_carousel_(true);
    lv_label_set_text_static(this->icon_, "");
    lv_label_set_text_static(this->title_, "Aucun élément");
    return;
  }
  const int index = node.selected < count ? node.selected : 0;
  const MenuItem &item = this->items_[node.children[index]];
  if (item.delegate != nullptr) {
    this->show_carousel_(false);
    this->show_device_(true);
    this->render_device_(item);
  } else {
    this->show_device_(false);
    this->show_carousel_(true);
    this->render_carousel_(node, index);
  }
}

void CrowComponent::render_carousel_(const MenuItem &node, int index) {
  const auto count = static_cast<int>(node.children.size());
  const MenuItem &item = this->items_[node.children[index]];

  // Pill: the room (or parent) name; nothing on the rooms level.
  const bool pill = this->path_.size() > 1;
  if (pill)
    lv_label_set_text_static(this->pill_, node.title);
  lv_obj_set_hidden(this->pill_, !pill);

  lv_label_set_text_static(this->icon_, item.icon);
  lv_obj_set_style_text_color(this->icon_, lv_color_hex(item.color), LV_PART_MAIN);
  lv_label_set_text_static(this->title_, item.title);

  // Neighbours, one on each side; with two entries only the other one, on its side.
  const bool has_prev = count > 2 || (count == 2 && index == 1);
  const bool has_next = count > 2 || (count == 2 && index == 0);
  if (has_prev)
    lv_label_set_text_static(this->icon_prev_, this->items_[node.children[(index + count - 1) % count]].icon);
  if (has_next)
    lv_label_set_text_static(this->icon_next_, this->items_[node.children[(index + 1) % count]].icon);
  lv_obj_set_hidden(this->icon_prev_, !has_prev);
  lv_obj_set_hidden(this->icon_next_, !has_next);
}

void CrowComponent::render_device_(const MenuItem &item) {
  const DeviceView view = item.delegate->view();
  lv_label_set_text(this->value_, view.value);
  lv_obj_set_style_text_color(this->value_, lv_color_hex(view.value_color), LV_PART_MAIN);
  lv_obj_set_style_text_opa(this->value_, view.busy ? LV_OPA_50 : LV_OPA_COVER, LV_PART_MAIN);
  lv_label_set_text_static(this->name_, item.title);

  if (view.note != nullptr)
    lv_label_set_text_static(this->note_, view.note);
  lv_obj_set_hidden(this->note_, view.note == nullptr);

  if (view.level >= 0) {
    lv_arc_set_value(this->arc_, view.level);
    // Adjust mode: a "hole" knob at the end of the bar.
    const bool adjusting = this->control_ != 0 && this->items_[this->control_].delegate == item.delegate;
    lv_obj_set_style_bg_opa(this->arc_, adjusting ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_KNOB);
  }
  lv_obj_set_hidden(this->arc_, view.level < 0);
}

}  // namespace esphome::crow

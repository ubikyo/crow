#pragma once

#include <cstdint>
#include <vector>

#include <lvgl.h>

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/light/light_state.h"
#include "esphome/components/rotary_encoder/rotary_encoder.h"
#include "esphome/core/component.h"
#include "esphome/core/defines.h"

namespace esphome::crow {

/// Navigation inputs, decoupled from the physical controls.
enum class Input : uint8_t { NEXT, PREVIOUS, SELECT, BACK };

/// Order of the home categories (lower first). Static YAML items use ORDER_DEFAULT.
static constexpr uint8_t ORDER_LIGHT = 10;
static constexpr uint8_t ORDER_CLIMATE = 20;
static constexpr uint8_t ORDER_ALARM = 30;
static constexpr uint8_t ORDER_DEFAULT = 100;

/**
 * Dynamic content and action of a menu entry, implemented by the modules
 * (crow_light, ...). Call CrowComponent::item_changed() when content changes.
 */
class ItemDelegate {
 public:
  virtual ~ItemDelegate() = default;
  /// Disc colour, given the configured one.
  virtual uint32_t color(uint32_t base) const { return base; }
  /// State line under the title; nullptr hides it. Must stay valid (static text).
  virtual const char *state_text() const { return nullptr; }
  /// Short press on this entry (only for entries without children).
  virtual void select() {}
  /// Home Assistant connection (API client with state subscription) changed.
  virtual void on_connection(bool connected) {}
};

/// One entry of the menu tree. Strings are static literals from codegen.
struct MenuItem {
  const char *title;
  const char *header;  // upper-case title, shown above the children
  const char *icon;    // UTF-8 MDI glyph
  uint32_t color;
  uint8_t order{ORDER_DEFAULT};
  uint16_t selected{0};  // remembered selection among the children
  ItemDelegate *delegate{nullptr};
  std::vector<uint16_t> children;
};

/**
 * Generic navigation engine: menu tree, navigation stack, short / long press,
 * inactivity handling and rendering into one reusable LVGL screen.
 */
class CrowComponent : public Component {
 public:
  CrowComponent();

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::LATE; }

  // --- YAML wiring (codegen) ---
  void set_encoder(rotary_encoder::RotaryEncoderSensor *encoder) { this->encoder_ = encoder; }
  void set_button(binary_sensor::BinarySensor *button) { this->button_ = button; }
  void set_backlight(light::LightState *backlight) { this->backlight_ = backlight; }
  void set_reverse_rotation(bool reverse) { this->reverse_rotation_ = reverse; }
  void set_long_press(uint32_t ms) { this->long_press_ms_ = ms; }
  void set_menu_timeout(uint32_t ms) { this->menu_timeout_ms_ = ms; }
  void set_screen_timeout(uint32_t ms) { this->screen_timeout_ms_ = ms; }
  void set_view(lv_obj_t **header, lv_obj_t **disc, lv_obj_t **icon, lv_obj_t **title, lv_obj_t **pager);
  void set_state_widget(lv_obj_t **state) { this->state_ref_ = state; }

  // --- Menu model (codegen and modules) ---
  /// Adds an entry under `parent` (0 = home), sorted by `order`; returns its index.
  uint16_t add_item(uint16_t parent, const char *title, const char *header, const char *icon, uint32_t color,
                    uint8_t order = ORDER_DEFAULT);
  void set_delegate(uint16_t index, ItemDelegate *delegate);
  /// Re-renders the entry if it is on screen.
  void item_changed(uint16_t index);

  // --- Public API (usable from lambdas) ---
  void handle_input(Input input);
  void go_home();
  void wake();
  bool is_screen_on() const { return !this->screen_off_; }
  bool is_ha_connected() const { return this->connected_; }

 protected:
  static constexpr uint8_t MAX_DOTS = 9;

  uint16_t current_node_() const { return this->path_.back(); }
  void on_button_(bool pressed);
  void on_rotation_(Input input);
  bool consume_wake_();
  void check_inactivity_(uint32_t now);
  void check_connection_();
  void set_screen_(bool on);

  void create_pager_();
  void render_level_();
  void render_selection_();

  // Hardware
  rotary_encoder::RotaryEncoderSensor *encoder_{nullptr};
  binary_sensor::BinarySensor *button_{nullptr};
  light::LightState *backlight_{nullptr};

  // Settings
  bool reverse_rotation_{false};
  uint32_t long_press_ms_{600};
  uint32_t menu_timeout_ms_{30000};
  uint32_t screen_timeout_ms_{60000};

  // View (addresses of the LVGL widget globals, read in setup)
  lv_obj_t **header_ref_{nullptr};
  lv_obj_t **disc_ref_{nullptr};
  lv_obj_t **icon_ref_{nullptr};
  lv_obj_t **title_ref_{nullptr};
  lv_obj_t **pager_ref_{nullptr};
  lv_obj_t **state_ref_{nullptr};
  lv_obj_t *header_{nullptr};
  lv_obj_t *disc_{nullptr};
  lv_obj_t *icon_{nullptr};
  lv_obj_t *title_{nullptr};
  lv_obj_t *pager_{nullptr};
  lv_obj_t *state_{nullptr};
  lv_obj_t *dots_[MAX_DOTS]{};
  lv_obj_t *counter_{nullptr};
  int16_t active_dot_{-1};

  // Model and state
  std::vector<MenuItem> items_;
  std::vector<uint16_t> path_;  // navigation stack of node indices, root first
  bool ready_{false};
  bool screen_off_{false};
  bool connected_{false};
  uint32_t last_activity_{0};

  // Button
  bool pressed_{false};
  bool long_fired_{false};
  bool swallow_release_{false};  // press used to wake the screen
  uint32_t press_start_{0};
};

}  // namespace esphome::crow

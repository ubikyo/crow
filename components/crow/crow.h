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

/// Order of the device types inside a room (lower first). Static YAML items use ORDER_DEFAULT.
static constexpr uint8_t ORDER_LIGHT = 10;
static constexpr uint8_t ORDER_CLIMATE = 20;
static constexpr uint8_t ORDER_ALARM = 30;
static constexpr uint8_t ORDER_DEFAULT = 100;

/// Icon colour of the rooms (same default as the static YAML items).
static constexpr uint32_t COLOR_ROOM = 0x03A9F4;

/// Content of the device screen: big value, device name below, optional gauge.
struct DeviceView {
  const char *value{""};       // big text (ON, OFF, 29%...), copied by the engine
  uint32_t value_color{0xFFFFFF};
  int16_t level{-1};           // 0..100 shows the gauge, -1 hides it
  const char *note{nullptr};   // small static text under the name (Indisponible...)
  bool busy{false};            // command waiting for confirmation (dimmed)
};

/**
 * A device entry, implemented by the modules (crow_light, ...). Entries with a
 * delegate are shown on the device screen; the others in the carousel.
 * Call CrowComponent::item_changed() when the content changes.
 */
class ItemDelegate {
 public:
  virtual ~ItemDelegate() = default;
  virtual DeviceView view() const = 0;
  /// Short press on the device, when it has no adjust mode.
  virtual void select() {}
  /// Home Assistant connection (API client with state subscription) changed.
  virtual void on_connection(bool connected) {}

  // Adjust mode: short press on the device opens it; rotation and short press
  // are routed to the delegate, long press (or timeout) closes it.
  virtual bool has_control() const { return false; }
  virtual void control_enter() {}
  virtual void control_rotate(int8_t direction) {}
  virtual void control_press() {}
  virtual void control_exit() {}
};

/// One entry of the menu tree (room > device type > device). Strings are static literals.
struct MenuItem {
  const char *title;
  const char *icon;  // UTF-8 MDI glyph
  uint32_t color;
  uint8_t order{ORDER_DEFAULT};
  uint16_t selected{0};  // remembered selection among the children
  ItemDelegate *delegate{nullptr};
  std::vector<uint16_t> children;
};

/// LVGL widgets of the reusable screen (addresses of the LVGL globals).
struct ViewRefs {
  lv_obj_t **pill;
  lv_obj_t **icon;
  lv_obj_t **icon_prev;
  lv_obj_t **icon_next;
  lv_obj_t **title;
  lv_obj_t **value;
  lv_obj_t **name;
  lv_obj_t **note;
  lv_obj_t **arc;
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
  void set_view(const ViewRefs &refs) { this->refs_ = refs; }

  // --- Menu model (codegen and modules) ---
  /// Adds an entry under `parent` (0 = rooms), sorted by `order`; returns its index.
  uint16_t add_item(uint16_t parent, const char *title, const char *icon, uint32_t color,
                    uint8_t order = ORDER_DEFAULT);
  /// Returns the entry of `parent` with this title, or adds it (rooms shared by modules).
  uint16_t find_or_add_item(uint16_t parent, const char *title, const char *icon, uint32_t color,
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
  uint16_t current_node_() const { return this->path_.back(); }
  uint16_t selected_item_() const;
  void on_button_(bool pressed);
  void on_rotation_(Input input);
  bool consume_wake_();
  void check_inactivity_(uint32_t now);
  void check_connection_();
  void set_screen_(bool on);

  void render_();
  void render_carousel_(const MenuItem &node, int index);
  void render_device_(const MenuItem &item);
  void show_carousel_(bool show);
  void show_device_(bool show);
  void enter_control_(uint16_t item);
  void exit_control_();

  // Hardware
  rotary_encoder::RotaryEncoderSensor *encoder_{nullptr};
  binary_sensor::BinarySensor *button_{nullptr};
  light::LightState *backlight_{nullptr};

  // Settings
  bool reverse_rotation_{false};
  uint32_t long_press_ms_{600};
  uint32_t menu_timeout_ms_{30000};
  uint32_t screen_timeout_ms_{60000};

  // View (widget globals are read in setup, once LVGL has built the screen)
  ViewRefs refs_{};
  lv_obj_t *pill_{nullptr};
  lv_obj_t *icon_{nullptr};
  lv_obj_t *icon_prev_{nullptr};
  lv_obj_t *icon_next_{nullptr};
  lv_obj_t *title_{nullptr};
  lv_obj_t *value_{nullptr};
  lv_obj_t *name_{nullptr};
  lv_obj_t *note_{nullptr};
  lv_obj_t *arc_{nullptr};

  // Model and state
  std::vector<MenuItem> items_;
  std::vector<uint16_t> path_;  // navigation stack of node indices, root first
  uint16_t control_{0};         // device in adjust mode, 0 = none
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

#pragma once

#include <memory>
#include <vector>

#include "esphome/components/crow/crow.h"
#include "esphome/core/component.h"

namespace esphome::crow_light {

/// One Home Assistant light (or switch / input_boolean) in the menu.
class LightEntity : public crow::ItemDelegate {
 public:
  LightEntity(crow::CrowComponent *crow, const char *entity_id, bool dimmable)
      : crow_(crow), entity_id_(entity_id), dimmable_(dimmable) {}

  void subscribe();
  void loop(uint32_t now);
  void set_item(uint16_t item) { this->item_ = item; }
  const char *entity_id() const { return this->entity_id_; }
  bool is_dimmable() const { return this->dimmable_; }

  // crow::ItemDelegate
  uint32_t color(uint32_t base) const override;
  crow::ItemState state() const override;
  void select() override;
  void on_connection(bool connected) override;
  bool has_control() const override { return this->dimmable_; }
  void control_enter() override;
  void control_rotate(int8_t direction) override;
  void control_press() override;
  void control_exit() override;
  crow::ControlView control_view() const override;

 protected:
  enum class State : uint8_t { UNKNOWN, UNAVAILABLE, OFF, ON };

  bool available_() const;
  uint8_t shown_brightness_() const;
  void on_state_(const char *state);
  void on_brightness_(const char *value);
  void set_state_(State state);
  void toggle_();
  void send_switch_(bool on);
  void send_brightness_(uint8_t percent);
  void changed_() { this->crow_->item_changed(this->item_); }

  crow::CrowComponent *crow_;
  const char *entity_id_;
  bool dimmable_;
  uint16_t item_{0};

  // Confirmed by Home Assistant
  State state_{State::UNKNOWN};
  uint8_t brightness_{0};  // percent, last value reported while on

  // On/off command waiting for confirmation
  bool pending_{false};
  uint32_t pending_since_{0};

  // Brightness slider (control mode)
  bool in_control_{false};
  bool adjusting_{false};  // local value shown instead of the confirmed one
  bool dirty_{false};      // local value not sent yet
  uint8_t local_{0};
  uint32_t last_rotate_{0};
  uint32_t last_send_{0};
  mutable char text_[12]{};
};

/// "Éclairage" category: rooms > lights.
class CrowLight : public Component {
 public:
  explicit CrowLight(crow::CrowComponent *crow) : crow_(crow) {}

  void setup() override;
  void loop() override;
  void dump_config() override;
  // Before crow (LATE) so that the menu is complete at its first render.
  float get_setup_priority() const override { return setup_priority::AFTER_CONNECTION; }

  // Codegen
  void set_category(const char *title, const char *header, const char *icon, uint32_t color);
  void add_room(const char *title, const char *header, const char *icon);
  void add_light(uint8_t room, const char *title, const char *header, const char *icon, const char *entity_id,
                 bool dimmable);

 protected:
  struct Room {
    const char *title;
    const char *header;
    const char *icon;
  };
  struct Light {
    uint8_t room;
    const char *title;
    const char *header;
    const char *icon;
    std::unique_ptr<LightEntity> entity;
  };

  crow::CrowComponent *crow_;
  const char *title_{""};
  const char *header_{""};
  const char *icon_{""};
  uint32_t color_{0};
  std::vector<Room> rooms_;
  std::vector<Light> lights_;
};

}  // namespace esphome::crow_light

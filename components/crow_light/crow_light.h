#pragma once

#include <memory>
#include <vector>

#include "esphome/components/crow/crow.h"
#include "esphome/core/component.h"

namespace esphome::crow_light {

/// One Home Assistant light (or switch / input_boolean) in the menu.
class LightEntity : public crow::ItemDelegate {
 public:
  LightEntity(crow::CrowComponent *crow, const char *entity_id) : crow_(crow), entity_id_(entity_id) {}

  void subscribe();
  void check_pending(uint32_t now);
  void set_item(uint16_t item) { this->item_ = item; }
  const char *entity_id() const { return this->entity_id_; }

  // crow::ItemDelegate
  uint32_t color(uint32_t base) const override;
  const char *state_text() const override;
  void select() override;
  void on_connection(bool connected) override;

 protected:
  enum class State : uint8_t { UNKNOWN, UNAVAILABLE, OFF, ON };

  void on_state_(const char *state);
  void set_state_(State state);
  void send_(bool on);

  crow::CrowComponent *crow_;
  const char *entity_id_;
  uint16_t item_{0};
  State state_{State::UNKNOWN};
  bool pending_{false};
  uint32_t pending_since_{0};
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
  void add_light(uint8_t room, const char *title, const char *icon, const char *entity_id);

 protected:
  struct Room {
    const char *title;
    const char *header;
    const char *icon;
  };
  struct Light {
    uint8_t room;
    const char *title;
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

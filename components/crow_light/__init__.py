"""Crow - lighting module.

Adds an "Éclairage" device type to each configured room: room > Éclairage >
lights. Each light shows the state confirmed by Home Assistant (ON / OFF, or
the brightness); a short press sends homeassistant.turn_on / turn_off (requires "Allow the device to perform Home Assistant actions" in
the ESPHome integration options).
"""

import logging

import esphome.codegen as cg
from esphome.components import crow
import esphome.config_validation as cv
from esphome.const import CONF_ENTITY_ID, CONF_ID, CONF_NAME

CODEOWNERS = ["@ubikyo"]
DEPENDENCIES = ["crow", "api"]

CONF_CROWPANEL_ID = "crowpanel_id"
CONF_ROOMS = "rooms"
CONF_ENTITIES = "entities"
CONF_ICON = "icon"
CONF_COLOR = "color"
CONF_DIMMABLE = "dimmable"

SUPPORTED_DOMAINS = ("light", "switch", "input_boolean")

# Small texts rendered by the C++ module (must be compiled into the text fonts).
# The big values (ON, OFF, --, 0-100%) are in the glyphs of crow_font_value.
STATE_TEXTS = ["Indisponible"]

_LOGGER = logging.getLogger(__name__)

crow_light_ns = cg.esphome_ns.namespace("crow_light")
CrowLight = crow_light_ns.class_("CrowLight", cg.Component)


def light_entity_id(value):
    value = cv.entity_id(value)
    if value.split(".")[0] not in SUPPORTED_DOMAINS:
        raise cv.Invalid(f"Entity domain must be one of {', '.join(SUPPORTED_DOMAINS)}")
    return value


def _ignored_icon(value):
    _LOGGER.warning(
        "crow_light: the 'icon' of a light is no longer displayed (device screen "
        "without icon) and can be removed"
    )
    return crow.mdi_icon(value)


def _validate_dimmable(config):
    if config[CONF_DIMMABLE] and not config[CONF_ENTITY_ID].startswith("light."):
        raise cv.Invalid("'dimmable' requires a light.* entity", path=[CONF_DIMMABLE])
    return config


ENTITY_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.Required(CONF_NAME): cv.string_strict,
            cv.Required(CONF_ENTITY_ID): light_entity_id,
            cv.Optional(CONF_ICON): _ignored_icon,  # deprecated, not displayed
            # Short press opens the brightness adjust mode instead of toggling
            cv.Optional(CONF_DIMMABLE, default=False): cv.boolean,
        }
    ),
    _validate_dimmable,
)

ROOM_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_NAME): cv.string_strict,
        cv.Optional(CONF_ICON, default="mdi:home"): crow.mdi_icon,
        cv.Required(CONF_ENTITIES): cv.All(cv.ensure_list(ENTITY_SCHEMA), cv.Length(min=1)),
    }
)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(CrowLight),
        cv.GenerateID(CONF_CROWPANEL_ID): cv.use_id(crow.CrowComponent),
        cv.Optional(CONF_NAME, default="Éclairage"): cv.string_strict,
        cv.Optional(CONF_ICON, default="mdi:lightbulb"): crow.mdi_icon,
        cv.Optional(CONF_COLOR, default=0xFFA500): cv.hex_int_range(min=0, max=0xFFFFFF),
        cv.Required(CONF_ROOMS): cv.All(cv.ensure_list(ROOM_SCHEMA), cv.Length(min=1)),
    }
).extend(cv.COMPONENT_SCHEMA)


def _final_validate(config):
    icons = [config[CONF_ICON]]
    texts = [config[CONF_NAME], *STATE_TEXTS]
    for room in config[CONF_ROOMS]:
        icons.append(room[CONF_ICON])
        texts.append(room[CONF_NAME])
        for entity in room[CONF_ENTITIES]:
            texts.append(entity[CONF_NAME])
    crow.check_glyphs(icons, texts, path=[CONF_ROOMS])
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    # Same defines as the native homeassistant.* platforms
    cg.add_define("USE_API_HOMEASSISTANT_STATES")
    cg.add_define("USE_API_HOMEASSISTANT_SERVICES")

    parent = await cg.get_variable(config[CONF_CROWPANEL_ID])
    var = cg.new_Pvariable(config[CONF_ID], parent)
    await cg.register_component(var, config)

    name = config[CONF_NAME]
    cg.add(var.set_category(name, config[CONF_ICON], config[CONF_COLOR]))
    for room_index, room in enumerate(config[CONF_ROOMS]):
        cg.add(var.add_room(room[CONF_NAME], room[CONF_ICON]))
        for entity in room[CONF_ENTITIES]:
            cg.add(
                var.add_light(
                    room_index,
                    entity[CONF_NAME],
                    entity[CONF_ENTITY_ID],
                    entity[CONF_DIMMABLE],
                )
            )

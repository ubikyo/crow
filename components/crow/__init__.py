"""Crow - rotary Home Assistant remote for the CrowPanel 2.1".

YAML <-> C++ contract
---------------------
* ``encoder`` / ``button`` / ``backlight``: native ESPHome drivers declared in
  the hardware package; the C++ engine subscribes to their callbacks.
* ``view``: LVGL widgets declared in the UI package; the engine only updates
  their content (text, colours, visibility).
* ``items``: static menu tree (categories > sub-levels). Future modules
  (crow_light, crow_climate, crow_alarm) will add their own entries.
"""

from functools import lru_cache
from pathlib import Path

import esphome.codegen as cg
from esphome.components import binary_sensor, light
from esphome.components.lvgl.types import lv_obj_t
from esphome.components.rotary_encoder import sensor as rotary_encoder
import esphome.config_validation as cv
from esphome.const import CONF_ID
import esphome.final_validate as fv

CODEOWNERS = ["@ubikyo"]
DEPENDENCIES = ["esp32", "lvgl", "light"]

CONF_ENCODER = "encoder"
CONF_BUTTON = "button"
CONF_BACKLIGHT = "backlight"
CONF_LONG_PRESS = "long_press"
CONF_REVERSE_ROTATION = "reverse_rotation"
CONF_MENU_TIMEOUT = "menu_timeout"
CONF_SCREEN_TIMEOUT = "screen_timeout"
CONF_VIEW = "view"
CONF_HEADER = "header"
CONF_DISC = "disc"
CONF_ICON = "icon"
CONF_TITLE = "title"
CONF_PAGER = "pager"
CONF_STATE = "state"
CONF_TOGGLE = "toggle"
CONF_TOGGLE_TEXT = "toggle_text"
CONF_TOGGLE_KNOB = "toggle_knob"
CONF_ARC = "arc"
CONF_ICON_FONT = "icon_font"
CONF_TEXT_FONTS = "text_fonts"
CONF_ITEMS = "items"
CONF_COLOR = "color"

DOMAIN = "crow"
DEFAULT_COLOR = 0x03A9F4  # Home Assistant blue

crow_ns = cg.esphome_ns.namespace("crow")
CrowComponent = crow_ns.class_("CrowComponent", cg.Component)

MDI_MAP_FILE = Path(__file__).parent / "mdi_7_4_47.txt"


@lru_cache(maxsize=1)
def _mdi_map() -> dict[str, int]:
    icons = {}
    for line in MDI_MAP_FILE.read_text(encoding="utf-8").splitlines():
        if line and not line.startswith("#"):
            name, code = line.split()
            icons[name] = int(code, 16)
    return icons


def mdi_icon(value):
    """Validate ``mdi:<name>`` against MDI 7.4.47 metadata; returns the glyph."""
    value = cv.string_strict(value)
    if not value.startswith("mdi:"):
        raise cv.Invalid("Icon must be written 'mdi:<name>', e.g. 'mdi:lightbulb'")
    name = value[4:]
    code = _mdi_map().get(name)
    if code is None:
        raise cv.Invalid(f"Unknown Material Design Icons 7.4.47 icon '{name}'")
    return chr(code)


def _item_schema(value):
    return ITEM_SCHEMA(value)


ITEM_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_TITLE): cv.string_strict,
        cv.Required(CONF_ICON): mdi_icon,
        cv.Optional(CONF_COLOR): cv.hex_int_range(min=0, max=0xFFFFFF),
        cv.Optional(CONF_ITEMS): cv.ensure_list(_item_schema),
    }
)

VIEW_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_HEADER): cv.use_id(lv_obj_t),
        cv.Required(CONF_DISC): cv.use_id(lv_obj_t),
        cv.Required(CONF_ICON): cv.use_id(lv_obj_t),
        cv.Required(CONF_TITLE): cv.use_id(lv_obj_t),
        cv.Required(CONF_PAGER): cv.use_id(lv_obj_t),
        cv.Optional(CONF_STATE): cv.use_id(lv_obj_t),
        cv.Inclusive(CONF_TOGGLE, "toggle"): cv.use_id(lv_obj_t),
        cv.Inclusive(CONF_TOGGLE_TEXT, "toggle"): cv.use_id(lv_obj_t),
        cv.Inclusive(CONF_TOGGLE_KNOB, "toggle"): cv.use_id(lv_obj_t),
        cv.Optional(CONF_ARC): cv.use_id(lv_obj_t),
        # Used only at validation time, to check that every glyph is compiled
        cv.Optional(CONF_ICON_FONT): cv.string_strict,
        cv.Optional(CONF_TEXT_FONTS, default=[]): cv.ensure_list(cv.string_strict),
    }
)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(CrowComponent),
        cv.Required(CONF_ENCODER): cv.use_id(rotary_encoder.RotaryEncoderSensor),
        cv.Required(CONF_BUTTON): cv.use_id(binary_sensor.BinarySensor),
        cv.Optional(CONF_BACKLIGHT): cv.use_id(light.LightState),
        cv.Optional(CONF_REVERSE_ROTATION, default=False): cv.boolean,
        cv.Optional(
            CONF_LONG_PRESS, default="600ms"
        ): cv.positive_time_period_milliseconds,
        cv.Optional(
            CONF_MENU_TIMEOUT, default="30s"
        ): cv.positive_time_period_milliseconds,
        cv.Optional(
            CONF_SCREEN_TIMEOUT, default="60s"
        ): cv.positive_time_period_milliseconds,
        cv.Required(CONF_VIEW): VIEW_SCHEMA,
        cv.Optional(CONF_ITEMS, default=[]): cv.ensure_list(ITEM_SCHEMA),
    }
).extend(cv.COMPONENT_SCHEMA)


def _walk(items):
    for item in items:
        yield item
        yield from _walk(item.get(CONF_ITEMS, []))


def _font_chars(full_config, font_id: str) -> set[str] | None:
    for font in full_config.get("font", []):
        if str(font.get(CONF_ID)) == font_id:
            chars = set()
            for entry in font.get("glyphs", []):
                chars.update(entry)
            for extra in font.get("extras", []):
                for entry in extra.get("glyphs", []):
                    chars.update(entry)
            if font.get("glyphsets"):
                return None  # glyph sets: cannot check here
            return chars
    raise cv.Invalid(f"Font '{font_id}' not found")


def check_glyphs(icons, texts, path=None):
    """Fail when icons or texts are not compiled into the fonts of the crow view.

    Used by crow and by the modules (crow_light...) in their final validation.
    """
    full_config = fv.full_config.get()
    crow_config = full_config.get(DOMAIN)
    if crow_config is None:
        raise cv.Invalid("The 'crow' component must be configured")
    view = crow_config[CONF_VIEW]

    if icon_font := view.get(CONF_ICON_FONT):
        chars = _font_chars(full_config, icon_font)
        if chars is not None and (missing := sorted(set(icons) - chars)):
            codes = ", ".join(f'"\\U{ord(c):08X}"' for c in missing)
            raise cv.Invalid(
                f"Icons not compiled in font '{icon_font}': add {codes} to its glyphs",
                path=path,
            )

    text = set("0123456789/ ")
    for value in texts:
        text.update(value)
        text.update(value.upper())
    for font_id in view[CONF_TEXT_FONTS]:
        chars = _font_chars(full_config, font_id)
        if chars is not None and (missing := sorted(text - chars)):
            raise cv.Invalid(
                f"Characters not compiled in font '{font_id}': {''.join(missing)!r}",
                path=path,
            )


def _final_validate(config):
    items = list(_walk(config[CONF_ITEMS]))
    check_glyphs(
        [i[CONF_ICON] for i in items],
        [i[CONF_TITLE] for i in items] + ["Aucun élément", "ON", "OFF"],
        path=[CONF_ITEMS],
    )
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


async def _widget_ref(widget_id):
    # LVGL widgets are `lv_obj_t *` globals created during setup; pass their
    # address so the engine reads them once LVGL has built the screen.
    var = await cg.get_variable(widget_id)
    return cg.RawExpression(f"&{var}")


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    cg.add(var.set_encoder(await cg.get_variable(config[CONF_ENCODER])))
    cg.add(var.set_button(await cg.get_variable(config[CONF_BUTTON])))
    if backlight := config.get(CONF_BACKLIGHT):
        cg.add(var.set_backlight(await cg.get_variable(backlight)))

    cg.add(var.set_reverse_rotation(config[CONF_REVERSE_ROTATION]))
    cg.add(var.set_long_press(config[CONF_LONG_PRESS].total_milliseconds))
    cg.add(var.set_menu_timeout(config[CONF_MENU_TIMEOUT].total_milliseconds))
    cg.add(var.set_screen_timeout(config[CONF_SCREEN_TIMEOUT].total_milliseconds))

    view = config[CONF_VIEW]
    cg.add(
        var.set_view(
            await _widget_ref(view[CONF_HEADER]),
            await _widget_ref(view[CONF_DISC]),
            await _widget_ref(view[CONF_ICON]),
            await _widget_ref(view[CONF_TITLE]),
            await _widget_ref(view[CONF_PAGER]),
        )
    )
    if state := view.get(CONF_STATE):
        cg.add(var.set_state_widget(await _widget_ref(state)))
    if CONF_TOGGLE in view:
        cg.add(
            var.set_toggle_widgets(
                await _widget_ref(view[CONF_TOGGLE]),
                await _widget_ref(view[CONF_TOGGLE_TEXT]),
                await _widget_ref(view[CONF_TOGGLE_KNOB]),
            )
        )
    if arc := view.get(CONF_ARC):
        cg.add(var.set_arc_widget(await _widget_ref(arc)))

    # Flatten the tree: node 0 is the implicit root (home screen).
    next_index = 1

    def add_items(items, parent, inherited_color):
        nonlocal next_index
        for item in items:
            index = next_index
            next_index += 1
            color = item.get(CONF_COLOR, inherited_color)
            cg.add(
                var.add_item(
                    parent,
                    item[CONF_TITLE],
                    item[CONF_TITLE].upper(),
                    item[CONF_ICON],
                    color,
                )
            )
            add_items(item.get(CONF_ITEMS, []), index, color)

    add_items(config[CONF_ITEMS], 0, DEFAULT_COLOR)

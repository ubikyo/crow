import esphome.codegen as cg
import esphome.config_validation as cv

from esphome.const import CONF_ID

CODEOWNERS = ["@ubikyo"]
DEPENDENCIES = ["esp32"]

crow_ns = cg.esphome_ns.namespace("crow")

CrowComponent = crow_ns.class_(
    "CrowComponent",
    cg.Component
)

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(CrowComponent),
}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
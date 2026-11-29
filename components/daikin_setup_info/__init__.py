"""A minimal native captive portal with build-time HA key and version."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.core import CORE
from esphome.const import CONF_ID
from .page import build_page

DEPENDENCIES = ["esp32", "captive_portal", "api"]
ns = cg.esphome_ns.namespace("daikin_setup_info")
SetupInfo = ns.class_("SetupInfo", cg.Component)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(SetupInfo),
    cv.GenerateID("page_id"): cv.declare_id(cg.uint8),
}).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    key = CORE.config["api"].get("encryption", {}).get("key")
    if not key:
        raise cv.Invalid("daikin_setup_info requires an explicit api.encryption.key")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    page, script_hash = build_page(key, CORE.config["esphome"]["project"]["version"])
    data = cg.progmem_array(config["page_id"], list(page))
    cg.add(var.set_page(data, len(page)))
    cg.add(var.set_script_hash(script_hash))

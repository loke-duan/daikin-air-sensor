import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.const import CONF_ID
DEPENDENCIES = ['wifi', 'esp32']
ns = cg.esphome_ns.namespace('daikin_wifi_reset')
WiFiReset = ns.class_('WiFiReset', cg.Component)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(WiFiReset),
    cv.Optional('button_pressed_level'): cv.boolean,
}).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    if 'button_pressed_level' in config:
        cg.add(var.set_button_pressed_level(config['button_pressed_level']))

def _validate_ap_only(config):
    wifi = fv.full_config.get()['wifi']
    if wifi.get('networks') or wifi.get('ssid'):
        raise cv.Invalid('daikin_wifi_reset requires AP-only YAML; saved STA is loaded from its native preference')
    return config

FINAL_VALIDATE_SCHEMA = _validate_ap_only

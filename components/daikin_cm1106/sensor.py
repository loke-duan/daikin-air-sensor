import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor, uart
from esphome.const import CONF_ID, CONF_CO2, DEVICE_CLASS_CARBON_DIOXIDE, STATE_CLASS_MEASUREMENT, UNIT_PARTS_PER_MILLION, ENTITY_CATEGORY_DIAGNOSTIC

DEPENDENCIES = ["uart"]
AUTO_LOAD = ["daikin_air_core"]
ns = cg.esphome_ns.namespace("daikin_cm1106")
DaikinCM1106 = ns.class_("DaikinCM1106", cg.PollingComponent, uart.UARTDevice)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(DaikinCM1106),
    cv.Required("protocol"): cv.one_of("legacy_reserved", "status_flags", lower=True),
    cv.Required(CONF_CO2): sensor.sensor_schema(unit_of_measurement=UNIT_PARTS_PER_MILLION, accuracy_decimals=0, device_class=DEVICE_CLASS_CARBON_DIOXIDE, state_class=STATE_CLASS_MEASUREMENT),
    cv.Optional("status_byte"): sensor.sensor_schema(accuracy_decimals=0, entity_category=ENTITY_CATEGORY_DIAGNOSTIC),
    cv.Optional("warmup_time", default="180s"): cv.positive_time_period_milliseconds,
    cv.Optional("response_timeout", default="500ms"): cv.positive_time_period_milliseconds,
    cv.Optional("stale_after", default="30s"): cv.positive_time_period_milliseconds,
}).extend(cv.polling_component_schema("5s")).extend(uart.UART_DEVICE_SCHEMA)

def _validate_timing(config):
    for key in ("warmup_time", "stale_after", "update_interval", "response_timeout"):
        value = config[key].total_milliseconds
        if value <= 0 or value >= 0x80000000:
            raise cv.Invalid(f"{key} must be between 1ms and 2^31-1ms")
    interval = config["update_interval"].total_milliseconds
    if interval < 1000:
        raise cv.Invalid("update_interval is too short for this sensor")
    if config["stale_after"].total_milliseconds <= interval:
        raise cv.Invalid("stale_after must exceed update_interval")
    if config["response_timeout"].total_milliseconds >= interval:
        raise cv.Invalid("response_timeout must be shorter than update_interval")
    return config

CONFIG_SCHEMA = cv.All(CONFIG_SCHEMA, _validate_timing)

FINAL_VALIDATE_SCHEMA = uart.final_validate_device_schema("daikin_cm1106", baud_rate=9600, data_bits=8, parity="NONE", stop_bits=1, require_tx=True, require_rx=True)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    cg.add(var.set_legacy(config["protocol"] == "legacy_reserved"))
    for key in ("warmup_time", "response_timeout", "stale_after"):
        cg.add(getattr(var, "set_" + key)(config[key].total_milliseconds))
    cg.add(var.set_co2_sensor(await sensor.new_sensor(config[CONF_CO2])))
    if "status_byte" in config:
        cg.add(var.set_status_sensor(await sensor.new_sensor(config["status_byte"])))

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor, i2c, sensor, text_sensor, time as time_
from esphome.const import CONF_ID, ENTITY_CATEGORY_DIAGNOSTIC

DEPENDENCIES = ["i2c", "time"]
AUTO_LOAD = ["sensirion_common", "binary_sensor", "text_sensor"]
ns = cg.esphome_ns.namespace("daikin_sgp30")
DaikinSGP30 = ns.class_("DaikinSGP30", cg.PollingComponent, i2c.I2CDevice)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(DaikinSGP30),
    cv.Required("time_id"): cv.use_id(time_.RealTimeClock),
    cv.Required("temperature_source"): cv.use_id(sensor.Sensor),
    cv.Required("humidity_source"): cv.use_id(sensor.Sensor),
    cv.Required("tvoc"): sensor.sensor_schema(unit_of_measurement="ppb", accuracy_decimals=0,
        device_class="volatile_organic_compounds_parts", state_class="measurement"),
    cv.Required("baseline_status"): text_sensor.text_sensor_schema(entity_category=ENTITY_CATEGORY_DIAGNOSTIC),
    cv.Required("baseline_ready"): binary_sensor.binary_sensor_schema(entity_category=ENTITY_CATEGORY_DIAGNOSTIC),
    cv.Required("baseline_age"): sensor.sensor_schema(unit_of_measurement="h", accuracy_decimals=1,
        device_class="duration", entity_category=ENTITY_CATEGORY_DIAGNOSTIC),
}).extend(cv.polling_component_schema("1s")).extend(i2c.i2c_device_schema(0x58))

def _validate_interval(config):
    if config["update_interval"].total_milliseconds != 1000:
        raise cv.Invalid("SGP30 dynamic baseline requires update_interval: 1s")
    return config

CONFIG_SCHEMA = cv.All(CONFIG_SCHEMA, _validate_interval)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await i2c.register_i2c_device(var, config)
    cg.add(var.set_clock(await cg.get_variable(config["time_id"])))
    for key in ("temperature_source", "humidity_source"):
        cg.add(getattr(var, "set_" + key)(await cg.get_variable(config[key])))
    for key in ("tvoc", "baseline_age"):
        cg.add(getattr(var, "set_" + key)(await sensor.new_sensor(config[key])))
    cg.add(var.set_baseline_status(await text_sensor.new_text_sensor(config["baseline_status"])))
    cg.add(var.set_baseline_ready(await binary_sensor.new_binary_sensor(config["baseline_ready"])))

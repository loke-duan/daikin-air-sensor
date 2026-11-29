import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import i2c, sensor
from esphome.const import CONF_ID, CONF_TYPE, CONF_PM_2_5, CONF_PM_10_0, DEVICE_CLASS_PM25, DEVICE_CLASS_PM10, STATE_CLASS_MEASUREMENT, UNIT_MICROGRAMS_PER_CUBIC_METER

DEPENDENCIES = ["i2c"]
AUTO_LOAD = ["daikin_air_core"]
ns = cg.esphome_ns.namespace("daikin_pm")
DaikinPM = ns.class_("DaikinPM", cg.PollingComponent, i2c.I2CDevice)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(DaikinPM),
    cv.Required(CONF_TYPE): cv.one_of("PM2005", "PM2105", upper=True),
    cv.Required(CONF_PM_2_5): sensor.sensor_schema(unit_of_measurement=UNIT_MICROGRAMS_PER_CUBIC_METER, accuracy_decimals=0, device_class=DEVICE_CLASS_PM25, state_class=STATE_CLASS_MEASUREMENT),
    cv.Required(CONF_PM_10_0): sensor.sensor_schema(unit_of_measurement=UNIT_MICROGRAMS_PER_CUBIC_METER, accuracy_decimals=0, device_class=DEVICE_CLASS_PM10, state_class=STATE_CLASS_MEASUREMENT),
    cv.Optional("warmup_time", default="36s"): cv.positive_time_period_milliseconds,
    cv.Optional("stale_after", default="120s"): cv.positive_time_period_milliseconds,
}).extend(cv.polling_component_schema("1s")).extend(i2c.i2c_device_schema(0x28))

def _validate_timing(config):
    for key in ("warmup_time", "stale_after", "update_interval"):
        value = config[key].total_milliseconds
        if value <= 0 or value >= 0x80000000:
            raise cv.Invalid(f"{key} must be between 1ms and 2^31-1ms")
    interval = config["update_interval"].total_milliseconds
    if interval < 50:
        raise cv.Invalid("update_interval is too short for this sensor")
    if config["stale_after"].total_milliseconds <= interval:
        raise cv.Invalid("stale_after must exceed update_interval")
    if interval > 1000:
        raise cv.Invalid("PM update_interval must be at most 1s to observe measurement states")
    return config

CONFIG_SCHEMA = cv.All(CONFIG_SCHEMA, _validate_timing)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await i2c.register_i2c_device(var, config)
    cg.add(var.set_leading_byte(config[CONF_TYPE] == "PM2005"))
    cg.add(var.set_warmup_time(config["warmup_time"].total_milliseconds))
    cg.add(var.set_stale_after(config["stale_after"].total_milliseconds))
    cg.add(var.set_pm25_sensor(await sensor.new_sensor(config[CONF_PM_2_5])))
    cg.add(var.set_pm10_sensor(await sensor.new_sensor(config[CONF_PM_10_0])))

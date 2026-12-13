import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import (
    CONF_ACCURACY_DECIMALS,
    CONF_DEVICE_CLASS,
    CONF_STATE_CLASS,
    CONF_UNIT_OF_MEASUREMENT,
    CONF_UPDATE_INTERVAL,
    DEVICE_CLASS_PRESSURE,
    DEVICE_CLASS_TEMPERATURE,
    STATE_CLASS_MEASUREMENT,
    UNIT_CELSIUS,
)

from . import BroetjeComponent
from .fields import (
    CONF_BROETJE_ID,
    CONF_DIVISOR,
    CONF_FACTOR,
    CONF_FIELD,
    CONF_FIELD_ID,
    VALUE_TYPES,
    broetje_ns,
    common_entity_schema,
    resolve_field_and_type,
    validate_field_selection,
)

ALLOWED_TYPES = ("SIGNED_TEMP", "NUMBER", "BAR", "SLOPE", "BOOL_SETTING", "UINT8", "INT8", "INT16", "INT32")

_SENSOR_DEFAULTS = {
    "SIGNED_TEMP": {
        CONF_UNIT_OF_MEASUREMENT: UNIT_CELSIUS,
        CONF_DEVICE_CLASS: DEVICE_CLASS_TEMPERATURE,
        CONF_STATE_CLASS: sensor.STATE_CLASSES[STATE_CLASS_MEASUREMENT],
        CONF_ACCURACY_DECIMALS: 1,
    },
    "BAR": {
        CONF_UNIT_OF_MEASUREMENT: "bar",
        CONF_DEVICE_CLASS: DEVICE_CLASS_PRESSURE,
        CONF_STATE_CLASS: sensor.STATE_CLASSES[STATE_CLASS_MEASUREMENT],
        CONF_ACCURACY_DECIMALS: 1,
    },
    "SLOPE": {
        CONF_STATE_CLASS: sensor.STATE_CLASSES[STATE_CLASS_MEASUREMENT],
        CONF_ACCURACY_DECIMALS: 2,
    },
    "NUMBER": {
        CONF_STATE_CLASS: sensor.STATE_CLASSES[STATE_CLASS_MEASUREMENT],
        CONF_ACCURACY_DECIMALS: 0,
    },
}

BroetjeSensor = broetje_ns.class_("BroetjeSensor", sensor.Sensor)

CONFIG_SCHEMA = cv.All(
    sensor.sensor_schema(BroetjeSensor)
    .extend(common_entity_schema(ALLOWED_TYPES))
    .extend(
        {
            cv.GenerateID(CONF_BROETJE_ID): cv.use_id(BroetjeComponent),
            cv.Optional(CONF_UPDATE_INTERVAL, default="60s"): cv.update_interval,
            cv.Optional(CONF_FACTOR, default=1.0): cv.float_,
            cv.Optional(CONF_DIVISOR, default=1.0): cv.positive_float,
        }
    ),
    cv.has_exactly_one_key(CONF_FIELD, CONF_FIELD_ID),
    validate_field_selection(ALLOWED_TYPES),
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_BROETJE_ID])
    field_id, vtype = resolve_field_and_type(config, ALLOWED_TYPES)

    merged = dict(config)
    for k, v in _SENSOR_DEFAULTS.get(vtype, {}).items():
        merged.setdefault(k, v)

    var = await sensor.new_sensor(merged)
    cg.add(var.set_field_id(field_id))
    cg.add(var.set_value_type(VALUE_TYPES[vtype]))
    cg.add(var.set_update_interval(config[CONF_UPDATE_INTERVAL]))
    cg.add(var.set_factor(config[CONF_FACTOR]))
    cg.add(var.set_divisor(config[CONF_DIVISOR]))
    cg.add(var.set_retry_interval(hub.get_retry_interval()))
    cg.add(var.set_retry_count(hub.get_retry_count()))
    cg.add(hub.register_entity(var))

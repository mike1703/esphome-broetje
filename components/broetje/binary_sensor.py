import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor
from esphome.const import CONF_UPDATE_INTERVAL

from . import BroetjeComponent, register_entity
from .fields import (
    CONF_BROETJE_ID,
    CONF_FIELD,
    CONF_FIELD_ID,
    CONF_OFF_VALUE,
    CONF_ON_VALUE,
    VALUE_TYPES,
    broetje_ns,
    common_entity_schema,
    resolve_field_and_type,
    validate_field_selection,
)

ALLOWED_TYPES = ("BOOL_SETTING", "UINT8", "INT8", "INT16", "INT32")

BroetjeBinarySensor = broetje_ns.class_("BroetjeBinarySensor", binary_sensor.BinarySensor)

CONFIG_SCHEMA = cv.All(
    binary_sensor.binary_sensor_schema(BroetjeBinarySensor)
    .extend(common_entity_schema(ALLOWED_TYPES, default_type="BOOL_SETTING"))
    .extend(
        {
            cv.GenerateID(CONF_BROETJE_ID): cv.use_id(BroetjeComponent),
            cv.Optional(CONF_UPDATE_INTERVAL, default="60s"): cv.update_interval,
            cv.Optional(CONF_ON_VALUE, default=1): cv.int_,
            cv.Optional(CONF_OFF_VALUE, default=0): cv.int_,
        }
    ),
    cv.has_exactly_one_key(CONF_FIELD, CONF_FIELD_ID),
    validate_field_selection(ALLOWED_TYPES),
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_BROETJE_ID])
    field_id, vtype = resolve_field_and_type(config, ALLOWED_TYPES)

    var = await binary_sensor.new_binary_sensor(config)
    cg.add(var.set_field_id(field_id))
    cg.add(var.set_value_type(VALUE_TYPES[vtype]))
    cg.add(var.set_update_interval(config[CONF_UPDATE_INTERVAL]))
    cg.add(var.set_on_value(config[CONF_ON_VALUE]))
    cg.add(var.set_off_value(config[CONF_OFF_VALUE]))
    cg.add(var.set_retry_interval(hub.get_retry_interval()))
    cg.add(var.set_retry_count(hub.get_retry_count()))
    cg.add(register_entity(hub, var))

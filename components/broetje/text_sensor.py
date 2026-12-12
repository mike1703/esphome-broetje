import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import text_sensor
from esphome.const import CONF_UPDATE_INTERVAL

from . import BroetjeComponent, register_entity
from .fields import (
    CONF_BROETJE_ID,
    CONF_FIELD,
    CONF_FIELD_ID,
    VALUE_TYPES,
    broetje_ns,
    common_entity_schema,
    resolve_field_and_type,
    validate_field_selection,
)

ALLOWED_TYPES = tuple(VALUE_TYPES.keys())

BroetjeTextSensor = broetje_ns.class_("BroetjeTextSensor", text_sensor.TextSensor)

CONFIG_SCHEMA = cv.All(
    text_sensor.text_sensor_schema(BroetjeTextSensor)
    .extend(common_entity_schema(ALLOWED_TYPES, default_type="TEXT"))
    .extend(
        {
            cv.GenerateID(CONF_BROETJE_ID): cv.use_id(BroetjeComponent),
            cv.Optional(CONF_UPDATE_INTERVAL, default="60s"): cv.update_interval,
        }
    ),
    cv.has_exactly_one_key(CONF_FIELD, CONF_FIELD_ID),
    validate_field_selection(ALLOWED_TYPES),
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_BROETJE_ID])
    field_id, vtype = resolve_field_and_type(config, ALLOWED_TYPES)

    var = await text_sensor.new_text_sensor(config)
    cg.add(var.set_field_id(field_id))
    cg.add(var.set_value_type(VALUE_TYPES[vtype]))
    cg.add(var.set_update_interval(config[CONF_UPDATE_INTERVAL]))
    cg.add(var.set_retry_interval(hub.get_retry_interval()))
    cg.add(var.set_retry_count(hub.get_retry_count()))
    cg.add(register_entity(hub, var))

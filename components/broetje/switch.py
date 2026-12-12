import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import switch
from esphome.const import CONF_UPDATE_INTERVAL

from . import BroetjeComponent, register_entity
from .fields import (
    CONF_BROADCAST,
    CONF_BROETJE_ID,
    CONF_ENABLE_BYTE,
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

BroetjeSwitch = broetje_ns.class_("BroetjeSwitch", switch.Switch)

CONFIG_SCHEMA = cv.All(
    switch.switch_schema(BroetjeSwitch)
    .extend(common_entity_schema(ALLOWED_TYPES, default_type="BOOL_SETTING"))
    .extend(
        {
            cv.GenerateID(CONF_BROETJE_ID): cv.use_id(BroetjeComponent),
            cv.Optional(CONF_UPDATE_INTERVAL, default="60s"): cv.update_interval,
            cv.Optional(CONF_ON_VALUE, default=1): cv.int_,
            cv.Optional(CONF_OFF_VALUE, default=0): cv.int_,
            cv.Optional(CONF_ENABLE_BYTE, default=0x01): cv.hex_int_range(min=0x00, max=0xFF),
            cv.Optional(CONF_BROADCAST, default=False): cv.boolean,
        }
    ),
    cv.has_exactly_one_key(CONF_FIELD, CONF_FIELD_ID),
    validate_field_selection(ALLOWED_TYPES, require_writeable=True),
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_BROETJE_ID])
    field_id, vtype = resolve_field_and_type(config, ALLOWED_TYPES)

    var = await switch.new_switch(config)
    cg.add(var.set_field_id(field_id))
    cg.add(var.set_value_type(VALUE_TYPES[vtype]))
    cg.add(var.set_update_interval(config[CONF_UPDATE_INTERVAL]))
    cg.add(var.set_on_value(config[CONF_ON_VALUE]))
    cg.add(var.set_off_value(config[CONF_OFF_VALUE]))
    cg.add(var.set_enable_byte(config[CONF_ENABLE_BYTE]))
    cg.add(var.set_broadcast(config[CONF_BROADCAST]))
    cg.add(var.set_retry_interval(hub.get_retry_interval()))
    cg.add(var.set_retry_count(hub.get_retry_count()))
    cg.add(register_entity(hub, var))

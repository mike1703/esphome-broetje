import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import number
from esphome.const import (
    CONF_MAX_VALUE,
    CONF_MIN_VALUE,
    CONF_STEP,
    CONF_UNIT_OF_MEASUREMENT,
    CONF_UPDATE_INTERVAL,
    UNIT_CELSIUS,
)

from . import BroetjeComponent, register_entity
from .fields import (
    CONF_BROADCAST,
    CONF_BROETJE_ID,
    CONF_DIVISOR,
    CONF_ENABLE_BYTE,
    CONF_FACTOR,
    CONF_FIELD,
    CONF_FIELD_ID,
    FIELDS,
    VALUE_TYPES,
    broetje_ns,
    common_entity_schema,
    resolve_field_and_type,
    validate_field_selection,
)

ALLOWED_TYPES = ("SIGNED_TEMP", "NUMBER", "BAR", "SLOPE", "UINT8", "INT8", "INT16", "INT32")

_NUMBER_DEFAULTS = {
    "SIGNED_TEMP": {CONF_UNIT_OF_MEASUREMENT: UNIT_CELSIUS},
    "BAR": {CONF_UNIT_OF_MEASUREMENT: "bar"},
}

BroetjeNumber = broetje_ns.class_("BroetjeNumber", number.Number)


def _validate_number_bounds(config: dict) -> dict:
    spec = FIELDS.get(config.get(CONF_FIELD, ""))
    for key, attr in ((CONF_MIN_VALUE, "min_value"), (CONF_MAX_VALUE, "max_value"), (CONF_STEP, "step")):
        if key not in config:
            default_val = getattr(spec, attr, None) if spec is not None else None
            if default_val is None:
                raise cv.Invalid(f"'{key}' is required for this field")
            config[key] = default_val
    return config


CONFIG_SCHEMA = cv.All(
    number.number_schema(BroetjeNumber)
    .extend(common_entity_schema(ALLOWED_TYPES))
    .extend(
        {
            cv.GenerateID(CONF_BROETJE_ID): cv.use_id(BroetjeComponent),
            cv.Optional(CONF_UPDATE_INTERVAL, default="60s"): cv.update_interval,
            cv.Optional(CONF_MIN_VALUE): cv.float_,
            cv.Optional(CONF_MAX_VALUE): cv.float_,
            cv.Optional(CONF_STEP): cv.positive_float,
            cv.Optional(CONF_FACTOR, default=1.0): cv.float_,
            cv.Optional(CONF_DIVISOR, default=1.0): cv.positive_float,
            cv.Optional(CONF_ENABLE_BYTE, default=0x01): cv.hex_int_range(min=0x00, max=0xFF),
            cv.Optional(CONF_BROADCAST, default=False): cv.boolean,
        }
    ),
    cv.has_exactly_one_key(CONF_FIELD, CONF_FIELD_ID),
    validate_field_selection(ALLOWED_TYPES, require_writeable=True),
    _validate_number_bounds,
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_BROETJE_ID])
    field_id, vtype = resolve_field_and_type(config, ALLOWED_TYPES)

    merged = dict(config)
    for k, v in _NUMBER_DEFAULTS.get(vtype, {}).items():
        merged.setdefault(k, v)

    var = await number.new_number(
        merged,
        min_value=config[CONF_MIN_VALUE],
        max_value=config[CONF_MAX_VALUE],
        step=config[CONF_STEP],
    )
    cg.add(var.set_field_id(field_id))
    cg.add(var.set_value_type(VALUE_TYPES[vtype]))
    cg.add(var.set_update_interval(config[CONF_UPDATE_INTERVAL]))
    cg.add(var.set_factor(config[CONF_FACTOR]))
    cg.add(var.set_divisor(config[CONF_DIVISOR]))
    cg.add(var.set_enable_byte(config[CONF_ENABLE_BYTE]))
    cg.add(var.set_broadcast(config[CONF_BROADCAST]))
    cg.add(var.set_retry_interval(hub.get_retry_interval()))
    cg.add(var.set_retry_count(hub.get_retry_count()))
    cg.add(register_entity(hub, var))

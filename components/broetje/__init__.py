import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import automation
from esphome.components import sensor as esphome_sensor, uart
from esphome.const import (
    CONF_DATA,
    CONF_ID,
    CONF_TIME,
    ENTITY_CATEGORY_DIAGNOSTIC,
    STATE_CLASS_TOTAL_INCREASING,
)

from .fields import (
    CONF_FIELD,
    CONF_FIELD_ID,
    FIELDS,
    PACKET_TYPES,
    PacketType,
    broetje_ns,
)

CODEOWNERS = ["@michael"]
DEPENDENCIES = ["uart"]
DOMAIN = "broetje"
MULTI_CONF = True

CONF_SOURCE_ADDRESS = "source_address"
CONF_DESTINATION_ADDRESS = "destination_address"
CONF_QUERY_INTERVAL = "query_interval"
CONF_BUS_IDLE_TIME = "bus_idle_time"
CONF_RETRY_INTERVAL = "retry_interval"
CONF_RETRY_COUNT = "retry_count"
CONF_INVERT_BUS = "invert_bus"
CONF_ON_FRAME = "on_frame"
CONF_CRC_ERRORS = "crc_errors"
CONF_LENGTH_ERRORS = "length_errors"
CONF_SCHEDULE = "schedule"
CONF_PACKET_TYPE = "packet_type"

BroetjeComponent = broetje_ns.class_("BroetjeComponent", cg.Component, uart.UARTDevice)
Frame = broetje_ns.struct("Frame")

SendGetAction = broetje_ns.class_("SendGetAction", automation.Action)
SetScheduleAction = broetje_ns.class_("SetScheduleAction", automation.Action)
SetTimeAction = broetje_ns.class_("SetTimeAction", automation.Action)
SendRawAction = broetje_ns.class_("SendRawAction", automation.Action)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(BroetjeComponent),
            cv.Optional(CONF_SOURCE_ADDRESS, default=0x42): cv.hex_int_range(min=0x00, max=0x7F),
            cv.Optional(CONF_DESTINATION_ADDRESS, default=0x00): cv.hex_int_range(min=0x00, max=0xFF),
            cv.Optional(CONF_QUERY_INTERVAL, default="250ms"): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_BUS_IDLE_TIME, default="100ms"): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_RETRY_INTERVAL, default="15s"): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_RETRY_COUNT, default=3): cv.int_range(min=1, max=20),
            cv.Optional(CONF_INVERT_BUS, default=True): cv.boolean,
            cv.Optional(CONF_ON_FRAME): automation.validate_automation({}),
            cv.Optional(CONF_CRC_ERRORS): esphome_sensor.sensor_schema(
                accuracy_decimals=0,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
                state_class=STATE_CLASS_TOTAL_INCREASING,
            ),
            cv.Optional(CONF_LENGTH_ERRORS): esphome_sensor.sensor_schema(
                accuracy_decimals=0,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
                state_class=STATE_CLASS_TOTAL_INCREASING,
            ),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(uart.UART_DEVICE_SCHEMA)
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)

    cg.add(var.set_source_address(config[CONF_SOURCE_ADDRESS]))
    cg.add(var.set_destination_address(config[CONF_DESTINATION_ADDRESS]))
    cg.add(var.set_query_interval(config[CONF_QUERY_INTERVAL]))
    cg.add(var.set_bus_idle_time(config[CONF_BUS_IDLE_TIME]))
    cg.add(var.set_retry_interval(config[CONF_RETRY_INTERVAL]))
    cg.add(var.set_retry_count(config[CONF_RETRY_COUNT]))
    cg.add(var.set_invert_bus(config[CONF_INVERT_BUS]))

    if (crc_err_conf := config.get(CONF_CRC_ERRORS)) is not None:
        sens = await esphome_sensor.new_sensor(crc_err_conf)
        cg.add(var.set_crc_errors_sensor(sens))
    if (len_err_conf := config.get(CONF_LENGTH_ERRORS)) is not None:
        sens = await esphome_sensor.new_sensor(len_err_conf)
        cg.add(var.set_length_errors_sensor(sens))

    for conf in config.get(CONF_ON_FRAME, []):
        await automation.build_callback_automation(
            var, "add_on_frame_callback", [(Frame.operator("const").operator("ref"), "x")], conf
        )


def _action_field_schema(extra: dict) -> cv.Schema:
    return cv.All(
        cv.Schema(
            {
                cv.GenerateID(): cv.use_id(BroetjeComponent),
                cv.Optional(CONF_FIELD): cv.one_of(*FIELDS.keys(), lower=True),
                cv.Optional(CONF_FIELD_ID): cv.templatable(cv.hex_int_range(min=0, max=0xFFFFFFFF)),
                **extra,
            }
        ),
        cv.has_exactly_one_key(CONF_FIELD, CONF_FIELD_ID),
    )


async def _resolve_action_field_id(var, config, template_arg, args):
    raw_field_id = (
        FIELDS[field_name].field_id
        if (field_name := config.get(CONF_FIELD)) is not None
        else config[CONF_FIELD_ID]
    )
    template_ = await cg.templatable(raw_field_id, args, cg.uint32)
    cg.add(var.set_field_id(template_))


@automation.register_action("broetje.send_get", SendGetAction, _action_field_schema({}), synchronous=True)
async def send_get_to_code(config, action_id, template_arg, args):
    parent = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, parent)
    await _resolve_action_field_id(var, config, template_arg, args)
    return var


@automation.register_action(
    "broetje.set_schedule",
    SetScheduleAction,
    _action_field_schema({cv.Required(CONF_SCHEDULE): cv.templatable(cv.string)}),
    synchronous=True,
)
async def set_schedule_to_code(config, action_id, template_arg, args):
    parent = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, parent)
    await _resolve_action_field_id(var, config, template_arg, args)
    sched = await cg.templatable(config[CONF_SCHEDULE], args, cg.std_string)
    cg.add(var.set_schedule(sched))
    return var


@automation.register_action(
    "broetje.set_time",
    SetTimeAction,
    _action_field_schema({cv.Required(CONF_TIME): cv.templatable(cv.string)}),
    synchronous=True,
)
async def set_time_to_code(config, action_id, template_arg, args):
    parent = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, parent)
    await _resolve_action_field_id(var, config, template_arg, args)
    t = await cg.templatable(config[CONF_TIME], args, cg.std_string)
    cg.add(var.set_time(t))
    return var


@automation.register_action(
    "broetje.send_raw",
    SendRawAction,
    _action_field_schema(
        {
            cv.Optional(CONF_PACKET_TYPE, default="GET"): cv.enum(PACKET_TYPES, upper=True),
            cv.Optional(CONF_DATA, default=[]): cv.templatable(cv.ensure_list(cv.hex_uint8_t)),
        }
    ),
    synchronous=True,
)
async def send_raw_to_code(config, action_id, template_arg, args):
    parent = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, parent)
    await _resolve_action_field_id(var, config, template_arg, args)
    pkt = await cg.templatable(config[CONF_PACKET_TYPE], args, PacketType)
    cg.add(var.set_packet_type(pkt))
    data = await cg.templatable(config[CONF_DATA], args, cg.std_vector.template(cg.uint8))
    cg.add(var.set_data(data))
    return var

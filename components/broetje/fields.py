from dataclasses import dataclass

import esphome.codegen as cg
import esphome.config_validation as cv

broetje_ns = cg.esphome_ns.namespace("broetje")
ValueType = broetje_ns.enum("ValueType", is_class=True)
PacketType = broetje_ns.enum("PacketType", is_class=True)

VALUE_TYPES = {
    "BOOL_SETTING": ValueType.VALUE_TYPE_BOOL_SETTING,
    "SIGNED_TEMP": ValueType.VALUE_TYPE_SIGNED_TEMP,
    "NUMBER": ValueType.VALUE_TYPE_NUMBER,
    "BAR": ValueType.VALUE_TYPE_BAR,
    "SLOPE": ValueType.VALUE_TYPE_SLOPE,
    "TIME": ValueType.VALUE_TYPE_TIME,
    "SCHEDULE": ValueType.VALUE_TYPE_SCHEDULE,
    "UINT8": ValueType.VALUE_TYPE_UINT8,
    "INT8": ValueType.VALUE_TYPE_INT8,
    "INT16": ValueType.VALUE_TYPE_INT16,
    "INT32": ValueType.VALUE_TYPE_INT32,
    "TEXT": ValueType.VALUE_TYPE_TEXT,
}

PACKET_TYPES = {
    "INFO": PacketType.PACKET_TYPE_INFO,
    "SET": PacketType.PACKET_TYPE_SET,
    "GET": PacketType.PACKET_TYPE_GET,
}


@dataclass(frozen=True)
class FieldSpec:
    field_id: int
    display_name: str
    prognr: int
    value_type: str
    writeable: bool = False
    min_value: float | None = None
    max_value: float | None = None
    step: float | None = None


FIELDS: dict[str, FieldSpec] = {
    # System, maintenance & diagnostics
    "standby_status": FieldSpec(
        0x053D0236, "Standby Status", 2206, "BOOL_SETTING", writeable=True
    ),
    "water_pressure": FieldSpec(0x053D19F0, "Wasserdruck", 8327, "BAR"),
    "current_time": FieldSpec(0x053D000B, "Uhrzeit / Datum", 0, "TIME", writeable=True),
    "chimney_sweeper_function": FieldSpec(
        0x0D3D092A, "Schornsteinfegerfunktion", 7130, "BOOL_SETTING", writeable=True
    ),
    # Temperatures (Diagnose Erzeuger / Verbraucher)
    "outside_temperature": FieldSpec(
        0x053D0521, "Aussentemperatur", 8700, "SIGNED_TEMP"
    ),
    "outside_temperature_minimum": FieldSpec(
        0x053D056F, "Aussentemperatur Minimum", 8701, "SIGNED_TEMP"
    ),
    "outside_temperature_maximum": FieldSpec(
        0x053D056E, "Aussentemperatur Maximum", 8702, "SIGNED_TEMP"
    ),
    "warm_water_temperature": FieldSpec(
        0x313D052F, "Trinkwassertemperatur", 8830, "SIGNED_TEMP"
    ),
    "boiler_temperature": FieldSpec(
        0x0D3D0519, "Kesseltemperatur", 8310, "SIGNED_TEMP"
    ),
    "boiler_return_temperature": FieldSpec(
        0x113D051A, "Kesselrücklauftemperatur", 8314, "SIGNED_TEMP"
    ),
    # Time programs (Zeitprogramme)
    "warm_water_schedule": FieldSpec(
        0x053D0AA0, "Zeitprogramm 4 / TWW", 560, "SCHEDULE", writeable=True
    ),
    "heating_circuit_1_schedule": FieldSpec(
        0x053D0A8C, "Zeitprogramm Heizkreis 1", 500, "SCHEDULE", writeable=True
    ),
    "heating_circuit_2_schedule": FieldSpec(
        0x063D0A8C, "Zeitprogramm Heizkreis 2", 520, "SCHEDULE", writeable=True
    ),
    # Heating circuit 1 (Prog.-Nr. 710..741)
    "heating_circuit_1_comfort_setpoint": FieldSpec(
        0x2D3D058E,
        "Heizkreis 1 Komfortsollwert",
        710,
        "SIGNED_TEMP",
        writeable=True,
        min_value=4.0,
        max_value=35.0,
        step=0.5,
    ),
    "heating_circuit_1_reduced_setpoint": FieldSpec(
        0x2D3D0590,
        "Heizkreis 1 Reduziertsollwert",
        712,
        "SIGNED_TEMP",
        writeable=True,
        min_value=4.0,
        max_value=35.0,
        step=0.5,
    ),
    "heating_circuit_1_frost_protection_setpoint": FieldSpec(
        0x2D3D0592,
        "Heizkreis 1 Frostschutzsollwert",
        714,
        "SIGNED_TEMP",
        writeable=True,
        min_value=4.0,
        max_value=35.0,
        step=0.5,
    ),
    "heating_circuit_1_curve_slope": FieldSpec(
        0x2D3D05F6,
        "Heizkreis 1 Kennlinie Steilheit",
        720,
        "SLOPE",
        writeable=True,
        min_value=0.1,
        max_value=4.0,
        step=0.02,
    ),
    "heating_circuit_1_curve_shift": FieldSpec(
        0x2D3D0610,
        "Heizkreis 1 Kennlinie Verschiebung",
        721,
        "SIGNED_TEMP",
        writeable=True,
        min_value=-4.5,
        max_value=4.5,
        step=0.5,
    ),
    "heating_circuit_1_summer_winter_threshold": FieldSpec(
        0x2D3D05FD,
        "Heizkreis 1 Sommer-/Winterheizgrenze",
        730,
        "SIGNED_TEMP",
        writeable=True,
        min_value=8.0,
        max_value=30.0,
        step=0.5,
    ),
    "heating_circuit_1_daily_heating_threshold": FieldSpec(
        0x2D3D0640,
        "Heizkreis 1 Tagesheizgrenze",
        732,
        "SIGNED_TEMP",
        writeable=True,
        min_value=-10.0,
        max_value=10.0,
        step=0.5,
    ),
    "heating_circuit_1_room_temperature_limit": FieldSpec(
        0x2D3D0614,
        "Heizkreis 1 Raumtemperaturbegrenzung",
        760,
        "SIGNED_TEMP",
        writeable=True,
        min_value=0.0,
        max_value=10.0,
        step=0.5,
    ),
    "heating_circuit_1_flow_temperature_min": FieldSpec(
        0x213D0663,
        "Heizkreis 1 Vorlaufsollwert Minimum",
        740,
        "SIGNED_TEMP",
        writeable=True,
        min_value=8.0,
        max_value=95.0,
        step=1.0,
    ),
    "heating_circuit_1_flow_temperature_max": FieldSpec(
        0x213D0662,
        "Heizkreis 1 Vorlaufsollwert Maximum",
        741,
        "SIGNED_TEMP",
        writeable=True,
        min_value=8.0,
        max_value=95.0,
        step=1.0,
    ),
    # Heating circuit 2 (Prog.-Nr. 1010..1041)
    "heating_circuit_2_comfort_setpoint": FieldSpec(
        0x2E3D058E,
        "Heizkreis 2 Komfortsollwert",
        1010,
        "SIGNED_TEMP",
        writeable=True,
        min_value=4.0,
        max_value=35.0,
        step=0.5,
    ),
    "heating_circuit_2_reduced_setpoint": FieldSpec(
        0x2E3D0590,
        "Heizkreis 2 Reduziertsollwert",
        1012,
        "SIGNED_TEMP",
        writeable=True,
        min_value=4.0,
        max_value=35.0,
        step=0.5,
    ),
    "heating_circuit_2_frost_protection_setpoint": FieldSpec(
        0x2E3D0592,
        "Heizkreis 2 Frostschutzsollwert",
        1014,
        "SIGNED_TEMP",
        writeable=True,
        min_value=4.0,
        max_value=35.0,
        step=0.5,
    ),
    "heating_circuit_2_curve_slope": FieldSpec(
        0x2E3D05F6,
        "Heizkreis 2 Kennlinie Steilheit",
        1020,
        "SLOPE",
        writeable=True,
        min_value=0.1,
        max_value=4.0,
        step=0.02,
    ),
    "heating_circuit_2_curve_shift": FieldSpec(
        0x2E3D0610,
        "Heizkreis 2 Kennlinie Verschiebung",
        1021,
        "SIGNED_TEMP",
        writeable=True,
        min_value=-4.5,
        max_value=4.5,
        step=0.5,
    ),
    "heating_circuit_2_summer_winter_threshold": FieldSpec(
        0x2E3D05FD,
        "Heizkreis 2 Sommer-/Winterheizgrenze",
        1030,
        "SIGNED_TEMP",
        writeable=True,
        min_value=8.0,
        max_value=30.0,
        step=0.5,
    ),
    "heating_circuit_2_flow_temperature_min": FieldSpec(
        0x223D0663,
        "Heizkreis 2 Vorlaufsollwert Minimum",
        1040,
        "SIGNED_TEMP",
        writeable=True,
        min_value=8.0,
        max_value=95.0,
        step=1.0,
    ),
    "heating_circuit_2_flow_temperature_max": FieldSpec(
        0x223D0662,
        "Heizkreis 2 Vorlaufsollwert Maximum",
        1041,
        "SIGNED_TEMP",
        writeable=True,
        min_value=8.0,
        max_value=95.0,
        step=1.0,
    ),
    # Error history (Fehlerhistorie)
    "history_1_date_time": FieldSpec(
        0x053D06D3, "Fehlerhistorie 1 Zeitstempel", 6800, "TIME"
    ),
    "history_1_error_code": FieldSpec(
        0x053D0814, "Fehlerhistorie 1 Fehlercode", 6801, "NUMBER"
    ),
    "history_2_date_time": FieldSpec(
        0x053D06D4, "Fehlerhistorie 2 Zeitstempel", 6802, "TIME"
    ),
    "history_2_error_code": FieldSpec(
        0x053D0815, "Fehlerhistorie 2 Fehlercode", 6803, "NUMBER"
    ),
    "history_3_date_time": FieldSpec(
        0x053D06D5, "Fehlerhistorie 3 Zeitstempel", 6804, "TIME"
    ),
    "history_3_error_code": FieldSpec(
        0x053D0816, "Fehlerhistorie 3 Fehlercode", 6805, "NUMBER"
    ),
    "history_4_date_time": FieldSpec(
        0x053D06D6, "Fehlerhistorie 4 Zeitstempel", 6806, "TIME"
    ),
    "history_4_error_code": FieldSpec(
        0x053D0817, "Fehlerhistorie 4 Fehlercode", 6807, "NUMBER"
    ),
    "history_5_date_time": FieldSpec(
        0x053D06D7, "Fehlerhistorie 5 Zeitstempel", 6808, "TIME"
    ),
    "history_5_error_code": FieldSpec(
        0x053D0818, "Fehlerhistorie 5 Fehlercode", 6809, "NUMBER"
    ),
}

CONF_BROETJE_ID = "broetje_id"
CONF_FIELD = "field"
CONF_FIELD_ID = "field_id"
CONF_TYPE = "type"
CONF_FACTOR = "factor"
CONF_DIVISOR = "divisor"
CONF_ENABLE_BYTE = "enable_byte"
CONF_BROADCAST = "broadcast"
CONF_ON_VALUE = "on_value"
CONF_OFF_VALUE = "off_value"


def resolve_field_and_type(
    config: dict, allowed_types: tuple[str, ...] | None = None
) -> tuple[int, str]:
    """Return (field_id, value_type_key) from either a named `field` or raw `field_id` + `type`."""
    if (field_name := config.get(CONF_FIELD)) is not None:
        spec = FIELDS[field_name]
        vtype = config.get(CONF_TYPE, spec.value_type)
        field_id = spec.field_id
    else:
        field_id = config[CONF_FIELD_ID]
        vtype = config[CONF_TYPE]

    if allowed_types is not None and vtype not in allowed_types:
        raise cv.Invalid(
            f"Value type '{vtype}' is not supported for this platform (allowed: {', '.join(allowed_types)})"
        )
    return field_id, vtype


def common_entity_schema(
    allowed_types: tuple[str, ...],
    default_type: str | None = None,
) -> cv.Schema:
    type_validator = cv.enum({k: VALUE_TYPES[k] for k in allowed_types}, upper=True)
    type_key = (
        cv.Optional(CONF_TYPE, default=default_type)
        if default_type is not None
        else cv.Optional(CONF_TYPE)
    )
    return cv.Schema(
        {
            cv.Optional(CONF_FIELD): cv.one_of(*FIELDS.keys(), lower=True),
            cv.Optional(CONF_FIELD_ID): cv.hex_int_range(min=0, max=0xFFFFFFFF),
            type_key: type_validator,
        }
    )


def validate_field_selection(
    allowed_types: tuple[str, ...], require_writeable: bool = False
):
    def _validator(config: dict) -> dict:
        if (field_name := config.get(CONF_FIELD)) is not None:
            spec = FIELDS[field_name]
            if require_writeable and not spec.writeable:
                raise cv.Invalid(
                    f"Field '{field_name}' is read-only and cannot be used with a writable entity"
                )
            vtype = config.get(CONF_TYPE, spec.value_type)
            if vtype not in allowed_types:
                raise cv.Invalid(
                    f"Field '{field_name}' has type '{vtype}' which is not supported here "
                    f"(allowed: {', '.join(allowed_types)})"
                )
        elif CONF_TYPE not in config:
            raise cv.Invalid(f"'{CONF_TYPE}' is required when using '{CONF_FIELD_ID}'")
        return config

    return _validator

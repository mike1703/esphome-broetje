# esphome-broetje

Clean, zero-heap ESPHome external component for **Brötje** heating systems over the **BSB (Boiler System Bus)**.

## Features

- **Named Brötje fields** from `broetje.config.csv` (e.g., `field: boiler_temperature`, `field: heating_circuit_1_set_point_comfort`) with automatic `field_id`, type, unit, device class, and decimal defaults.
- **Raw `field_id` fallback** for any custom or undocumented BSB parameter (`field_id: 0x...` + `type: ...`).
- **Full BSB codec support**: `BOOL_SETTING`, `SIGNED_TEMP` (`/ 64`), `BAR` (`/ 10`), `SLOPE` (`/ 50`), `NUMBER`, `TIME` (`YYYY-MM-DDTHH:MM:SS`), `SCHEDULE` (`HH:MM-HH:MM,...`), plus `UINT8`/`INT8`/`INT16`/`INT32`/`TEXT`.
- **Zero heap allocations** after `setup()`: fixed-size `Frame` buffers, `FrameParser` state machine with CRC-16/XMODEM verification, and `SLOT_LIST` entity registration.
- **Automations & Actions**: `on_frame` trigger, `broetje.send_get`, `broetje.set_schedule`, `broetje.set_time`, `broetje.send_raw`.

## Usage

```yaml
external_components:
  - source:
      type: local
      path: components

uart:
  tx_pin: GPIO17
  rx_pin: GPIO16
  baud_rate: 4800

broetje:
  id: broetje_bus
  source_address: 0x42
  destination_address: 0x00

sensor:
  - platform: broetje
    name: "Boiler Temperature"
    field: boiler_temperature
```

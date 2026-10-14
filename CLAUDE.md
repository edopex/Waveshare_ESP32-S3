# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

An [ESPHome](https://esphome.io) firmware configuration for a Waveshare 7" ESP32-S3 RGB touch display, built as a wall-mounted Home Assistant dashboard. There is no application source code — the entire "program" is a declarative YAML file compiled by the ESPHome build system into firmware for the ESP32-S3.

The active, in-use configuration is **`esp32s3-display.yaml`**. The other top-level YAML files (`back.yaml`, `back2 funcional.yaml`, `demo2.yaml`) are earlier/alternate snapshots kept for reference — do not edit them, and do not assume they reflect the current design. When asked to make changes, default to `esp32s3-display.yaml` unless told otherwise.

## Commands

ESPHome is not installed in this environment (no `esphome` binary on PATH). Development normally happens via the ESPHome CLI (pip package or Docker image) or the ESPHome Home Assistant add-on. If available, the standard workflow is:

```bash
esphome config esp32s3-display.yaml    # validate YAML without building (fastest sanity check)
esphome compile esp32s3-display.yaml   # compile firmware only
esphome run esp32s3-display.yaml       # compile + upload (OTA or serial) + stream logs
esphome upload esp32s3-display.yaml    # flash only
esphome logs esp32s3-display.yaml      # stream logs from the running device
esphome clean esp32s3-display.yaml     # wipe build cache in .esphome/ (use if a build behaves inconsistently)
```

There is no test suite. "Testing" a change means validating the YAML compiles and then observing behavior on the physical display/touchscreen (screen wake/sleep timing, button state syncing, sensor readouts).

### Secrets

`secrets.yaml` is gitignored and must exist locally with these keys referenced via `!secret` in `esp32s3-display.yaml`:

```
wifi_ssid, wifi_password, ip_address, gateway_address, subnet_address,
web_server_password, web_server_user, api_encryption_key2
```

## Architecture of `esp32s3-display.yaml`

The file is one long ESPHome config, organized top-to-bottom into sections separated by `####` banner comments. The pieces that matter most for making changes:

**Hardware layer**
- `esp32:` / `psram:` — ESP32-S3 board config using the esp-idf framework. The `sdkconfig_options` block under the comment "ESTABILIDAD WIFI CRÍTICA" tunes WiFi IRAM optimization and disables power-save/AMPDU to prevent WiFi disconnects on this board — don't remove these without a reason.
- `ch422g:` — the board's I/O-expander chip. It fans out to the display reset pin, touch reset pin, and the backlight switch (`lcdbacklight`), all referenced by `ch422g: ch422g_hub` + `number:` elsewhere in the file.
- `i2c:`, `display: (rpi_dpi_rgb)`, `touchscreen: (gt911)` — the 800x480 RGB parallel display and capacitive touch panel drivers, with pin assignments specific to this Waveshare board.

**Screen wake/sleep logic**
- Global `screen_timeout_ms` (default 20000ms) and the `number: screen_timeout_number` entity (editable slider on the "Ajustes" tab) control how long the screen stays awake.
- The `script: screen_timer` (mode: `restart`) is the core state machine: turns on `lcdbacklight`, hides the `blackout_screen` LVGL overlay object, waits `screen_timeout_ms`, then turns the backlight off and re-shows the overlay.
- `screen_timer` is triggered by `touchscreen.on_touch` and once on `esphome.on_boot`. Any new touch-triggered UI action should generally also call `script.execute: screen_timer` to reset the timeout.

**Home Assistant integration pattern**
Nearly every physical toggle button on the dashboard follows the same three-part wiring, tied together by `id:`s:
1. A `switch: platform: homeassistant` entry with an `entity_id:` pointing at the real HA entity, plus `on_turn_on`/`on_turn_off` lambdas that call `lv_obj_add_state`/`lv_obj_clear_state(..., LV_STATE_CHECKED)` on a specific LVGL button id — this keeps the physical button's "lit" state in sync with actual HA state (not just what was tapped).
2. An `image:` entry (icon, resized to 50x50 or 24x24, `type: RGB565`, `transparency: alpha_channel`) used as the button's visual.
3. A `button:` widget inside `lvgl.widgets...tabview.tabs[].widgets`, positioned with absolute `x`/`y` coordinates, with `on_click: then: [switch.toggle: <switch id>]`.

To add a new HA-controlled control: add the `switch:` entry (steps above), add/reuse an `image:` icon, then add a `button:` widget in the appropriate tab. Button IDs follow the `btn_Tab<N>_id<M>` naming convention — keep it consistent when adding new ones.

**LVGL UI layout**
- Single `lvgl:` block, fixed 800x480 canvas, `id: screen`. A custom `theme:` block styles buttons (dark idle state, cyan glow/border when `checked`) and the tabview's selected-tab indicator (cyan underline via a shadow trick).
- Three tabs under `paginador` (the tabview): "Eduardo Room" and "3D Room" (grids of HA toggle buttons, hand-positioned by pixel coordinates) and "Ajustes" (settings: screen-timeout slider + restart button).
- A persistent bottom status bar (outside the tabview, siblings at the end of the root `obj`'s widget list) shows: HA API connection icon (color-coded via `api.on_client_connected/disconnected`), WiFi icon + signal % (color-coded via `wifi.on_connect/on_disconnect`), two rooms' temp/humidity (from HA sensors), battery icon/%, and a live clock.
- `blackout_screen` is a full-screen black `obj` overlaid last (top of z-order) and toggled by `screen_timer` to fake a display-off state without actually cutting power to the panel.
- Colors are named `color:` entries (`my_cyan`, `my_red`, etc.) and reused via id across theme, images (`image_recolor`), and labels (`text_color`) — add new palette entries here rather than inlining raw color values.

**Sensors**
- `bat_voltage` (ADC) has a hand-calibrated `calibrate_linear` mapping (measured against a multimeter) plus a `median` filter; its `on_value` lambda derives charge state and battery percentage and manually drives the battery icon/label — there's no separate battery-percentage sensor entity.
- Room temperature/humidity are pulled from existing HA sensors (`platform: homeassistant`, `internal: true`) with `throttle` filters, each driving a specific LVGL label via `on_value`.

## Working conventions in this file

- Comments are written in Spanish; keep new comments consistent with that if adding to this file, unless the user asks otherwise.
- IDs are the glue of this whole config — before adding a widget, sensor, or switch, check whether an `id:` you intend to reference already exists elsewhere (images, colors, fonts, switches are all shared/reused, not duplicated per tab).
- Substitutions (`device_internal_name`, `device_wifi_name`, `device_friendly_name`, `device_ip_address`, `device_sampling_time`) are the per-device knobs at the top of the file — change these, not hardcoded values, when adapting the config for a different physical device.

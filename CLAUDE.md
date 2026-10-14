# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

An [ESPHome](https://esphome.io) firmware configuration for a Waveshare 7" ESP32-S3 RGB touch display, built as a wall-mounted Home Assistant dashboard. There is no application source code — the entire "program" is a declarative YAML file compiled by the ESPHome build system into firmware for the ESP32-S3.

The active, in-use configuration is **`esp32s3-display.yaml`** (plus `dashboard_helpers.h`, which it includes). The YAML files in `legacy/` (`back.yaml`, `back2 funcional.yaml`, `demo2.yaml`) are earlier/alternate snapshots kept for reference — do not edit them, and do not assume they reflect the current design. When asked to make changes, default to `esp32s3-display.yaml` unless told otherwise.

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

**Home Assistant integration pattern (card wiring)**
Every dashboard card is wired by `id:` naming convention `<kind>_Tab<N>_id<M>`:
1. A `switch: platform: homeassistant` entry (one-line flow map) — used **only** for `switch.toggle` from the card's `on_click`. No `on_turn_on/off` lambdas.
2. A `text_sensor: platform: homeassistant` entry `st_Tab<N>_id<M>` on the same entity, whose `on_value` calls `card_set(id(btn_...), id(lbl_...), x, ACC_<TYPE> [, id(bar_...)])`. `ACC_*` (in `dashboard_helpers.h`) is the per-category accent color used when the card is on (lights amber, water cyan, media purple, air green, printers orange, A/C blue). It receives the raw HA state (`on`/`off`/`unavailable`), so cards show Encendido / Apagado / No disponible (LVGL `CHECKED` / `DISABLED` states). A plain HA switch can't detect `unavailable`, which is why the text_sensor exists.
3. Lights also get `bri_Tab<N>_id<M>` (text_sensor on `attribute: brightness`) → `card_bri(id(bar_...), x)` drives a thin brightness bar.
4. The `button:` card lives in a flex `ROW_WRAP` grid (103x105 per card, 5x3) — no absolute x/y. Its **first child must be the icon image** (`card_set` recolors/dims child 0), then name label, state label `lbl_*`, optional `bar_*`.

`card_set` / `card_bri` are in `dashboard_helpers.h`, pulled in via `esphome: includes:`. To add a card: switch + `st_*` text_sensor (+ `bri_*` for lights) + button in the grid, reusing an `image:` icon (card icons are 36x36 via the `*icon_defaults` anchor).

**LVGL UI layout**
- Single `lvgl:` block, fixed 800x480, `id: screen`. `theme: button:` is the card look (dark card, blue fill + `my_cyan` border when `checked`, grey when `disabled`). Round power/volume buttons override radius/bg inline.
- Top bar (56px): clock + Spanish date (`script: update_clock`, run on boot / time sync / every minute), outdoor weather (`weather.forecast_casa`), room temps, WiFi/HA/battery icons in a flex row (`wifi_widget`, `ha_status_widget`, `bat_icon_widget` are still recolored by `wifi:`, `api:` and `bat_voltage`).
- `paginador` tabview (y 56, 424 tall) with the tab bar at the **bottom** (`position: BOTTOM`) — swipe between pages works natively. Tab labels use the built-in `montserrat_16` font for LVGL symbols (`` etc.). Tabs: "Eduardo Room" and "3D Room" (left column: big A/C card + volume/holograma card; right: card grid) and "Ajustes".
- `blackout_screen` is a full-screen black `obj` overlaid last (top of z-order) and toggled by `screen_timer` to fake a display-off state without actually cutting power to the panel.
- Colors: redesign palette `c_*` (`c_bg`, `c_card`, `c_card_on`, `c_muted`...) plus the older `my_*` ones; add new palette entries in `color:` rather than inlining raw values. Fonts use `glyphsets: [GF_Latin_Core]` so accents render.

**Cameras (Frigate)**
- `${frigate_url}` substitution (plain HTTP, no auth). `online_image:` `cam_img_1..5` (thumbnails, `?height=140`) and `cam_big` (`?height=360`) — all `update_interval: never`; the `interval:` (2s) refreshes only what is visible: `cam_big` when `cam_popup` is open, else one thumbnail round-robin when the "Cámaras" tab (index 2) is active. Nothing downloads while the screen is off.
- `script: show_cam(cam, title, alert)` opens `cam_popup`. Person alerts come from HA `binary_sensor.*_person_occupancy` (only 3 cameras are in HA); alert = red bar, `&bbox=1`, wakes the screen, auto-closes after 30s.
- Tab switching is instant (tabview scroll disabled in `on_boot`, swipe handled by an indev `LV_EVENT_GESTURE` callback that also calls `lv_indev_wait_release` so a swipe never toggles a card). Don't re-enable the animated scroll: the S3 can't render it smoothly.
- Display tuning caveat: `buffer_size` ≤25% is allocated in internal RAM and starved WiFi (panel hung, needed USB reflash). Keep 5% unless testing with USB at hand.

**Ajustes page / options**
- Options are restored globals `opt_always_on`, `opt_auto_home`, `opt_clock_idle`, `opt_alerts`, `opt_dnd`, toggled by LVGL switches `sw_*` (`on_change` writes the global; `on_boot` re-checks the switches). `screen_timer` honors them (always-on `wait_until`, idle clock keeps the backlight on and shows `idle_clock` on `blackout_screen`, auto-home jumps to tab 0 on sleep). Person alerts go through `alerts_allowed()` (helper macro, DND 23:00-07:00).
- `sys_info` label is refreshed by a 5s `interval:` only while the Ajustes tab (index 3) is visible; memory comes from the `debug:` `heap_free` sensor.
- Decorative card backgrounds are `mdi:` images (GRAYSCALE + alpha, recolored, low `opa`) placed as the card's first children with `clip_corner: true`.

**Sensors**
- `bat_voltage` (ADC) has a hand-calibrated `calibrate_linear` mapping (measured against a multimeter) plus a `median` filter; its `on_value` lambda derives charge state and battery percentage and manually drives the battery icon/label — there's no separate battery-percentage sensor entity.
- Room temperature/humidity are pulled from existing HA sensors (`platform: homeassistant`, `internal: true`) with `throttle` filters; each `on_value` lambda updates both the top-bar label and the matching A/C card label.

## Working conventions in this file

- Comments are written in Spanish; keep new comments consistent with that if adding to this file, unless the user asks otherwise.
- IDs are the glue of this whole config — before adding a widget, sensor, or switch, check whether an `id:` you intend to reference already exists elsewhere (images, colors, fonts, switches are all shared/reused, not duplicated per tab).
- Substitutions (`device_internal_name`, `device_wifi_name`, `device_friendly_name`, `device_ip_address`, `device_sampling_time`) are the per-device knobs at the top of the file — change these, not hardcoded values, when adapting the config for a different physical device.

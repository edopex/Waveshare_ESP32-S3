#pragma once
// Helpers del dashboard: pintan una tarjeta según el estado crudo que manda Home Assistant.
// Se incluyen desde esp32s3-display.yaml (esphome: includes:).
#include "esphome.h"
#include <cstdlib>
#include <string>

// Mismos valores que los colores c_* del YAML
static const uint32_t CARD_TXT_MUTED = 0x8B95A3;
static const uint32_t CARD_TXT_ON = 0xA9CBF2;
static const uint32_t CARD_ICON_ON = 0x7FB8FF;
static const uint32_t CARD_ICON_OFF = 0xFFFFFF;
static const uint32_t CARD_BG = 0x1A1F27;  // c_card

// Color de acento por tipo de dispositivo (tarjeta encendida)
static const uint32_t ACC_LIGHT = 0xFFB547;    // luces: ámbar
static const uint32_t ACC_WATER = 0x3DD6F5;    // peceras / bombas: cian
static const uint32_t ACC_MEDIA = 0xB48CFF;    // TV, theater, PC: morado
static const uint32_t ACC_AIR = 0x4ADE80;      // ducto, humidificador, purificador: verde
static const uint32_t ACC_PRINTER = 0xFF7A45;  // impresoras 3D: naranja
static const uint32_t ACC_AC = 0x4DA3FF;       // aires acondicionados: azul

// Color de la temperatura según el valor (°C)
inline lv_color_t temp_color(float t) {
  if (t < 22) return lv_color_hex(0x5AB8FF);
  if (t < 26) return lv_color_hex(0x4ADE80);
  if (t < 29) return lv_color_hex(0xFFB547);
  return lv_color_hex(0xFF5A5A);
}

// s = estado de HA: "on", "off", "unavailable", "unknown"...
// btn = tarjeta (su primer hijo es el icono), lbl = label de estado, acc = color de acento ACC_*,
// bar = barra de brillo (opcional)
inline void card_set(lv_obj_t *btn, lv_obj_t *lbl, const std::string &s, uint32_t acc, lv_obj_t *bar = nullptr) {
  bool na = s.empty() || s == "unavailable" || s == "unknown";
  bool on = !na && s != "off";

  if (na) {
    lv_obj_clear_state(btn, LV_STATE_CHECKED);
    lv_obj_add_state(btn, LV_STATE_DISABLED);
    lv_label_set_text(lbl, "No disponible");
  } else {
    lv_obj_clear_state(btn, LV_STATE_DISABLED);
    if (on) {
      lv_obj_add_state(btn, LV_STATE_CHECKED);
      lv_label_set_text(lbl, "Encendido");
    } else {
      lv_obj_clear_state(btn, LV_STATE_CHECKED);
      lv_label_set_text(lbl, "Apagado");
    }
  }
  lv_color_t accent = lv_color_hex(acc);
  lv_obj_set_style_text_color(lbl, on ? accent : lv_color_hex(CARD_TXT_MUTED), LV_PART_MAIN);

  // Encendida: fondo teñido del acento + borde del acento.
  // Los botones redondos (sin borde, p.ej. el power del A/C) se pintan del acento completo.
  bool round_btn = lv_obj_get_style_border_width(btn, LV_PART_MAIN) == 0;
  lv_obj_set_style_bg_color(btn, round_btn ? accent : lv_color_mix(accent, lv_color_hex(CARD_BG), 70),
                            LV_PART_MAIN | LV_STATE_CHECKED);
  lv_obj_set_style_border_color(btn, accent, LV_PART_MAIN | LV_STATE_CHECKED);

  // Icono: color del acento encendido, blanco apagado, atenuado si no está disponible
  lv_obj_t *icon = lv_obj_get_child(btn, 0);
  if (icon != nullptr) {
    lv_obj_set_style_img_recolor(icon, on ? accent : lv_color_hex(CARD_ICON_OFF), LV_PART_MAIN);
    lv_obj_set_style_opa(icon, na ? LV_OPA_40 : LV_OPA_COVER, LV_PART_MAIN);
  }
  if (bar != nullptr) {
    lv_obj_set_style_bg_color(bar, accent, LV_PART_INDICATOR);
  }

  // Apagada o no disponible: la barra de brillo baja a 0
  if (bar != nullptr && !on) {
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);
  }
}

// Alertas de persona: activadas y fuera del horario "No molestar" (23:00-07:00)
#define alerts_allowed() alerts_allowed_(id(opt_alerts), id(opt_dnd), id(esptime).now())
inline bool alerts_allowed_(bool alerts, bool dnd, const esphome::ESPTime &t) {
  if (!alerts) return false;
  if (dnd && t.is_valid() && (t.hour >= 23 || t.hour < 7)) return false;
  return true;
}

// s = atributo brightness de HA (0-255, o "None" si está apagada)
inline void card_bri(lv_obj_t *bar, const std::string &s) {
  int v = atoi(s.c_str());
  lv_bar_set_value(bar, v * 100 / 255, LV_ANIM_OFF);
}

// Devuelve a y=0 el scroll vertical de un objeto y de todos sus hijos. Arregla la
// pantalla que a veces queda "subida" (al arrancar/despertar) sin tocar el scroll
// horizontal del tabview (pestaña activa).
inline void reset_scroll_y(lv_obj_t *obj) {
  if (obj == nullptr) return;
  if (lv_obj_get_scroll_y(obj) != 0) lv_obj_scroll_to_y(obj, 0, LV_ANIM_OFF);
  for (uint32_t i = 0; i < lv_obj_get_child_count(obj); i++) reset_scroll_y(lv_obj_get_child(obj, i));
}

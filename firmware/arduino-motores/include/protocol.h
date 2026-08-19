#pragma once

#include <stdint.h>
#include <string.h>
#include "commands.h"

enum Estado { ESTADO_PARADO = 0, ESTADO_LISTO = 1 };

struct MotorPins {
  uint8_t ena;
  bool in1;
  bool in2;
  bool in3;
  bool in4;
  uint8_t enb;
};

struct Robot {
  Estado estado;
  uint8_t velocidad;
  bool marcha;
  MotorPins pins;
};

inline uint8_t pwm_desde_pct(int pct) {
  if (pct < 0) {
    pct = 0;
  }
  if (pct > 100) {
    pct = 100;
  }
  return (uint8_t)((pct * 255) / 100);
}

inline void motores_off(Robot* r) {
  r->pins.ena = 0;
  r->pins.in1 = false;
  r->pins.in2 = false;
  r->pins.in3 = false;
  r->pins.in4 = false;
  r->pins.enb = 0;
  r->marcha = false;
}

inline void robot_init(Robot* r) {
  r->estado = ESTADO_PARADO;
  r->velocidad = 50;
  motores_off(r);
}

inline void aplicar_pwm(Robot* r) {
  uint8_t p = pwm_desde_pct(r->velocidad);
  r->pins.ena = p;
  r->pins.enb = p;
}

inline void aplicar_movimiento(Robot* r, const char* cmd) {
  r->marcha = true;
  aplicar_pwm(r);
  // Ajustado al cableado L298N: los motores van cruzados respecto al esquema nominal.
  if (strcmp(cmd, "FWD") == 0) {
    r->pins.in1 = false;
    r->pins.in2 = true;
    r->pins.in3 = true;
    r->pins.in4 = false;
  } else if (strcmp(cmd, "BACK") == 0) {
    r->pins.in1 = true;
    r->pins.in2 = false;
    r->pins.in3 = false;
    r->pins.in4 = true;
  } else if (strcmp(cmd, "LEFT") == 0) {
    r->pins.in1 = false;
    r->pins.in2 = true;
    r->pins.in3 = false;
    r->pins.in4 = true;
  } else if (strcmp(cmd, "RIGHT") == 0) {
    r->pins.in1 = true;
    r->pins.in2 = false;
    r->pins.in3 = true;
    r->pins.in4 = false;
  }
}

inline bool robot_aplicar(Robot* r, const char* cmd) {
  if (cmd == 0) {
    return false;
  }
  if (es_hb(cmd)) {
    return true;
  }
  int spd = 0;
  if (parse_spd(cmd, &spd)) {
    r->velocidad = (uint8_t)spd;
    if (r->marcha) {
      aplicar_pwm(r);
    }
    return true;
  }
  char txt[33];
  if (extraer_txt(cmd, txt, sizeof(txt))) {
    return true;
  }
  if (strcmp(cmd, "PARAR") == 0) {
    r->estado = ESTADO_PARADO;
    motores_off(r);
    return true;
  }
  if (strcmp(cmd, "INICIAR") == 0) {
    r->estado = ESTADO_LISTO;
    return true;
  }
  if (strcmp(cmd, "FWD") == 0 || strcmp(cmd, "BACK") == 0 ||
      strcmp(cmd, "LEFT") == 0 || strcmp(cmd, "RIGHT") == 0) {
    if (r->estado == ESTADO_PARADO) {
      r->estado = ESTADO_LISTO;
    }
    if (r->estado == ESTADO_LISTO) {
      aplicar_movimiento(r, cmd);
    }
    return true;
  }
  return false;
}

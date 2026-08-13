#pragma once

#include <string.h>

enum Estado { ESTADO_PARADO = 0, ESTADO_LISTO = 1 };

struct MotorPins {
  bool ena;
  bool in1;
  bool in2;
  bool in3;
  bool in4;
  bool enb;
};

struct Robot {
  Estado estado;
  MotorPins pins;
};

inline void motores_off(Robot* r) {
  r->pins.ena = false;
  r->pins.in1 = false;
  r->pins.in2 = false;
  r->pins.in3 = false;
  r->pins.in4 = false;
  r->pins.enb = false;
}

inline void robot_init(Robot* r) {
  r->estado = ESTADO_PARADO;
  motores_off(r);
}

inline void aplicar_movimiento(Robot* r, const char* cmd) {
  r->pins.ena = true;
  r->pins.enb = true;
  if (strcmp(cmd, "FWD") == 0) {
    r->pins.in1 = true;
    r->pins.in2 = false;
    r->pins.in3 = true;
    r->pins.in4 = false;
  } else if (strcmp(cmd, "BACK") == 0) {
    r->pins.in1 = false;
    r->pins.in2 = true;
    r->pins.in3 = false;
    r->pins.in4 = true;
  } else if (strcmp(cmd, "LEFT") == 0) {
    r->pins.in1 = false;
    r->pins.in2 = true;
    r->pins.in3 = true;
    r->pins.in4 = false;
  } else if (strcmp(cmd, "RIGHT") == 0) {
    r->pins.in1 = true;
    r->pins.in2 = false;
    r->pins.in3 = false;
    r->pins.in4 = true;
  }
}

inline bool robot_aplicar(Robot* r, const char* cmd) {
  if (cmd == 0) {
    return false;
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
    if (r->estado == ESTADO_LISTO) {
      aplicar_movimiento(r, cmd);
    }
    return true;
  }
  return false;
}

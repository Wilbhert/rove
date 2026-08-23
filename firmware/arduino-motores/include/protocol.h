#pragma once

#include <stdint.h>
#include <string.h>
#include "commands.h"

// ---------------------------------------------------------------------------
// Cerebro lógico de los motores (sin tocar pines de verdad).
//
// Aquí solo se decide: ¿el robot está parado o listo? ¿a qué velocidad?
// ¿qué pines del L298N deberían estar en 1 o en 0?
// El archivo main.cpp es el que después "pinta" esos valores en el hardware.
// ---------------------------------------------------------------------------

// El robot solo tiene dos modos grandes:
// PARADO = no se mueve aunque le mandes flechas (hasta que le des INICIAR
//          o una flecha, que lo pone en LISTO).
// LISTO  = puede mover ruedas.
enum Estado { ESTADO_PARADO = 0, ESTADO_LISTO = 1 };

// Foto de cómo deberían quedar los 6 cables del driver L298N.
// ena/enb = "cuánta fuerza" (0 a 255, como el volumen).
// in1..in4 = hacia qué lado gira cada motor (true = 1, false = 0).
struct MotorPins {
  uint8_t ena;
  bool in1;
  bool in2;
  bool in3;
  bool in4;
  uint8_t enb;
};

// Todo lo que el Arduino necesita recordar del robot en un momento dado.
struct Robot {
  Estado estado;
  uint8_t velocidad;
  bool marcha;
  MotorPins pins;
};

// Convierte un porcentaje de la web (0 a 100) al número que entiende el PWM
// del Arduino (0 a 255). 50% ≈ 127, 100% = 255.
inline uint8_t pwm_desde_pct(int pct) {
  if (pct < 0) {
    pct = 0;
  }
  if (pct > 100) {
    pct = 100;
  }
  return (uint8_t)((pct * 255) / 100);
}

// Apaga las dos ruedas: fuerza 0 y todos los IN en falso.
inline void motores_off(Robot* r) {
  r->pins.ena = 0;
  r->pins.in1 = false;
  r->pins.in2 = false;
  r->pins.in3 = false;
  r->pins.in4 = false;
  r->pins.enb = 0;
  r->marcha = false;
}

// Arranque: parado, velocidad al 50% y ruedas quietas.
inline void robot_init(Robot* r) {
  r->estado = ESTADO_PARADO;
  r->velocidad = 50;
  motores_off(r);
}

// Copia la velocidad actual a los dos canales PWM (izquierda y derecha).
inline void aplicar_pwm(Robot* r) {
  uint8_t p = pwm_desde_pct(r->velocidad);
  r->pins.ena = p;
  r->pins.enb = p;
}

// Elige la combinación de IN1..IN4 según la flecha.
// En este robot los motores van cruzados respecto al dibujo típico del L298N,
// por eso FWD no es "todos adelante" del manual, sino esta mezcla.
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

// Recibe una palabra y actualiza el robot. Devuelve true si la entendió.
// Orden de las reglas (como un portero que revisa pases):
//   1) HB        -> "sigo vivo", no mueve nada
//   2) SPD n     -> cambia velocidad; si ya iba, actualiza el PWM al vuelo
//   3) TXT ...   -> el LCD lo pinta luego; aquí solo se acepta
//   4) PARAR     -> modo parado y ruedas off
//   5) INICIAR   -> modo listo, pero aún no avanza
//   6) flechas   -> si estaba parado, primero lo pone listo y luego mueve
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

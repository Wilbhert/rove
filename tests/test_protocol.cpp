#include <cstdio>
#include <cstdlib>
#include "../firmware/shared/commands.h"
#include "../firmware/arduino-motores/include/protocol.h"

static int fails = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);              \
      fails++;                                                                 \
    }                                                                          \
  } while (0)

static void check_off(const Robot* r) {
  CHECK(r->pins.ena == false);
  CHECK(r->pins.in1 == false);
  CHECK(r->pins.in2 == false);
  CHECK(r->pins.in3 == false);
  CHECK(r->pins.in4 == false);
  CHECK(r->pins.enb == false);
}

int main() {
  CHECK(comando_permitido("INICIAR"));
  CHECK(comando_permitido("PARAR"));
  CHECK(comando_permitido("FWD"));
  CHECK(comando_permitido("BACK"));
  CHECK(comando_permitido("LEFT"));
  CHECK(comando_permitido("RIGHT"));
  CHECK(!comando_permitido("fwd"));
  CHECK(!comando_permitido("STOP"));
  CHECK(!comando_permitido(""));

  Robot r;
  robot_init(&r);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "FWD") == true);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "INICIAR") == true);
  CHECK(r.estado == ESTADO_LISTO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "FWD") == true);
  CHECK(r.estado == ESTADO_LISTO);
  CHECK(r.pins.ena == true);
  CHECK(r.pins.enb == true);
  CHECK(r.pins.in1 == true);
  CHECK(r.pins.in2 == false);
  CHECK(r.pins.in3 == true);
  CHECK(r.pins.in4 == false);

  CHECK(robot_aplicar(&r, "BACK") == true);
  CHECK(r.pins.in1 == false);
  CHECK(r.pins.in2 == true);
  CHECK(r.pins.in3 == false);
  CHECK(r.pins.in4 == true);

  CHECK(robot_aplicar(&r, "LEFT") == true);
  CHECK(r.pins.in1 == false);
  CHECK(r.pins.in2 == true);
  CHECK(r.pins.in3 == true);
  CHECK(r.pins.in4 == false);

  CHECK(robot_aplicar(&r, "RIGHT") == true);
  CHECK(r.pins.in1 == true);
  CHECK(r.pins.in2 == false);
  CHECK(r.pins.in3 == false);
  CHECK(r.pins.in4 == true);

  CHECK(robot_aplicar(&r, "PARAR") == true);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "PARAR") == true);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  robot_init(&r);
  CHECK(robot_aplicar(&r, "Hola") == false);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  robot_aplicar(&r, "INICIAR");
  robot_aplicar(&r, "FWD");
  CHECK(robot_aplicar(&r, "INICIAR") == true);
  CHECK(r.estado == ESTADO_LISTO);
  CHECK(r.pins.in1 == true);

  if (fails) {
    std::printf("%d checks failed\n", fails);
    return 1;
  }
  std::printf("all passed\n");
  return 0;
}

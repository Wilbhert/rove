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
  CHECK(r->pins.ena == 0);
  CHECK(r->pins.in1 == false);
  CHECK(r->pins.in2 == false);
  CHECK(r->pins.in3 == false);
  CHECK(r->pins.in4 == false);
  CHECK(r->pins.enb == 0);
  CHECK(r->marcha == false);
}

int main() {
  CHECK(comando_permitido("INICIAR"));
  CHECK(comando_permitido("PARAR"));
  CHECK(comando_permitido("FWD"));
  CHECK(!comando_permitido("fwd"));
  CHECK(!comando_permitido("SPD 50"));
  CHECK(!comando_permitido("HB"));

  CHECK(linea_desde_ws("FWD"));
  CHECK(linea_desde_ws("SPD 0"));
  CHECK(linea_desde_ws("SPD 50"));
  CHECK(linea_desde_ws("SPD 100"));
  CHECK(!linea_desde_ws("SPD 101"));
  CHECK(!linea_desde_ws("SPD50"));
  CHECK(!linea_desde_ws("SPD 50 "));
  CHECK(!linea_desde_ws("HB"));
  CHECK(linea_desde_ws("TXT"));
  CHECK(linea_desde_ws("TXT hola"));
  CHECK(!linea_desde_ws("TXT niño"));
  CHECK(!es_hb("FWD"));
  CHECK(es_hb("HB"));

  int spd = -1;
  CHECK(parse_spd("SPD 50", &spd) && spd == 50);
  CHECK(parse_spd("SPD 0", &spd) && spd == 0);
  CHECK(parse_spd("SPD 100", &spd) && spd == 100);
  CHECK(!parse_spd("SPD 101", &spd));
  CHECK(!parse_spd("SPD -1", &spd));
  CHECK(!parse_spd("HB", &spd));

  char txt[33];
  CHECK(extraer_txt("TXT", txt, sizeof(txt)) && txt[0] == 0);
  CHECK(extraer_txt("TXT ", txt, sizeof(txt)) && txt[0] == 0);
  CHECK(extraer_txt("TXT hola robot", txt, sizeof(txt)));
  CHECK(strcmp(txt, "hola robot") == 0);
  CHECK(!extraer_txt("FWD", txt, sizeof(txt)));

  char l1[17];
  char l2[17];
  lcd_partir("hola", l1, l2);
  CHECK(strcmp(l1, "hola") == 0);
  CHECK(l2[0] == 0);
  lcd_partir("0123456789ABCDEFGHIJ", l1, l2);
  CHECK(strcmp(l1, "0123456789ABCDEF") == 0);
  CHECK(strcmp(l2, "GHIJ") == 0);
  lcd_partir("", l1, l2);
  CHECK(l1[0] == 0 && l2[0] == 0);

  CHECK(pwm_desde_pct(50) == 127);
  CHECK(pwm_desde_pct(0) == 0);
  CHECK(pwm_desde_pct(100) == 255);

  Robot r;
  robot_init(&r);
  CHECK(r.estado == ESTADO_PARADO);
  CHECK(r.velocidad == 50);
  check_off(&r);

  CHECK(robot_aplicar(&r, "FWD") == true);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "INICIAR") == true);
  CHECK(r.estado == ESTADO_LISTO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "FWD") == true);
  CHECK(r.marcha == true);
  CHECK(r.pins.ena == 127);
  CHECK(r.pins.enb == 127);
  CHECK(r.pins.in1 == true);
  CHECK(r.pins.in2 == false);
  CHECK(r.pins.in3 == true);
  CHECK(r.pins.in4 == false);

  CHECK(robot_aplicar(&r, "SPD 80") == true);
  CHECK(r.velocidad == 80);
  CHECK(r.pins.ena == pwm_desde_pct(80));
  CHECK(r.pins.enb == pwm_desde_pct(80));
  CHECK(r.pins.in1 == true);

  CHECK(robot_aplicar(&r, "HB") == true);
  CHECK(r.estado == ESTADO_LISTO);
  CHECK(r.pins.in1 == true);
  CHECK(r.velocidad == 80);

  CHECK(robot_aplicar(&r, "TXT hola") == true);
  CHECK(r.pins.in1 == true);

  CHECK(robot_aplicar(&r, "BACK") == true);
  CHECK(r.pins.in1 == false);
  CHECK(r.pins.in2 == true);
  CHECK(r.pins.ena == pwm_desde_pct(80));

  CHECK(robot_aplicar(&r, "PARAR") == true);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);
  CHECK(r.velocidad == 80);

  CHECK(robot_aplicar(&r, "SPD 10") == true);
  CHECK(r.velocidad == 10);
  check_off(&r);

  CHECK(robot_aplicar(&r, "PARAR") == true);
  robot_init(&r);
  CHECK(robot_aplicar(&r, "Hola") == false);
  CHECK(r.estado == ESTADO_PARADO);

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

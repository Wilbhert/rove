#include <cstdio>
#include <cstdlib>
#include "../firmware/shared/commands.h"
#include "../firmware/arduino-motores/include/protocol.h"

// ---------------------------------------------------------------------------
// Examen automático del diccionario y del cerebro de motores.
//
// Corre en el PC (no en el Arduino). Cada CHECK es una pregunta:
// si falla, imprime archivo + línea y al final el programa sale con error.
// ---------------------------------------------------------------------------

static int fails = 0;

// Macro: si la condición es falsa, cuenta un fallo y dice qué se rompió.
#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);              \
      fails++;                                                                 \
    }                                                                          \
  } while (0)

// Comprueba que las ruedas están apagadas (todos los pines en 0 / false).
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
  // Palabras de mando: mayúsculas sí, "fwd" o "SPD 50" no son mando de flecha.
  CHECK(comando_permitido("INICIAR"));
  CHECK(comando_permitido("PARAR"));
  CHECK(comando_permitido("FWD"));
  CHECK(!comando_permitido("fwd"));
  CHECK(!comando_permitido("SPD 50"));
  CHECK(!comando_permitido("HB"));

  // Lo que la web SÍ puede mandar por WebSocket (y lo que no: latidos, ACK, STAT).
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
  CHECK(es_hb("HB"));
  CHECK(es_alive("ALIVE"));
  CHECK(!es_alive("ALIVE "));
  CHECK(es_cam_alive("CAM ALIVE"));
  CHECK(!linea_desde_ws("ALIVE"));
  CHECK(!linea_desde_ws("CAM ALIVE"));
  CHECK(!linea_desde_ws("ACK FWD"));
  CHECK(!linea_desde_ws("STAT ws=1 r4=1 cam=0"));
  CHECK(linea_uplink_r4("ALIVE"));
  CHECK(linea_uplink_r4("ACK PARAR"));
  CHECK(!linea_uplink_r4("HB"));
  CHECK(linea_uplink_cam("CAM ALIVE"));
  CHECK(linea_uplink_cam("ACK VID 0"));
  CHECK(!linea_uplink_cam("HB"));

  // ACK: se recorta el prefijo y queda el comando confirmado.
  char ack[48];
  CHECK(parse_ack("ACK FWD", ack, sizeof(ack)));
  CHECK(strcmp(ack, "FWD") == 0);
  CHECK(parse_ack("ACK SPD 50", ack, sizeof(ack)));
  CHECK(strcmp(ack, "SPD 50") == 0);
  CHECK(!parse_ack("ACK", ack, sizeof(ack)));

  // STAT de ida (formar) y de vuelta (parsear) tienen que coincidir.
  char stat[32];
  CHECK(formar_stat(1, 0, 1, stat, sizeof(stat)));
  CHECK(strcmp(stat, "STAT ws=1 r4=0 cam=1") == 0);
  int ws = 0;
  int r4f = 0;
  int camf = 0;
  CHECK(parse_stat("STAT ws=1 r4=0 cam=1", &ws, &r4f, &camf));
  CHECK(ws == 1 && r4f == 0 && camf == 1);

  // Flash: solo 0 o 1.
  int lamp = -1;
  CHECK(parse_lamp("LAMP 0", &lamp) && lamp == 0);
  CHECK(parse_lamp("LAMP 1", &lamp) && lamp == 1);
  CHECK(!parse_lamp("LAMP 2", &lamp));
  CHECK(linea_desde_ws("LAMP 1"));
  CHECK(!linea_desde_ws("LAMP 2"));

  // Video: misma regla.
  CHECK(parse_vid("VID 0", &lamp) && lamp == 0);
  CHECK(parse_vid("VID 1", &lamp) && lamp == 1);
  CHECK(!parse_vid("VID 2", &lamp));
  CHECK(linea_desde_ws("VID 1"));
  CHECK(!linea_desde_ws("VID 2"));

  CHECK(!es_hb("FWD"));
  CHECK(es_hb("HB"));

  // Velocidad 0..100, sin signo ni basura.
  int spd = -1;
  CHECK(parse_spd("SPD 50", &spd) && spd == 50);
  CHECK(parse_spd("SPD 0", &spd) && spd == 0);
  CHECK(parse_spd("SPD 100", &spd) && spd == 100);
  CHECK(!parse_spd("SPD 101", &spd));
  CHECK(!parse_spd("SPD -1", &spd));
  CHECK(!parse_spd("HB", &spd));

  // TXT vacío borra; "TXT hola robot" extrae el texto; FWD no es TXT.
  char txt[33];
  CHECK(extraer_txt("TXT", txt, sizeof(txt)) && txt[0] == 0);
  CHECK(extraer_txt("TXT ", txt, sizeof(txt)) && txt[0] == 0);
  CHECK(extraer_txt("TXT hola robot", txt, sizeof(txt)));
  CHECK(strcmp(txt, "hola robot") == 0);
  CHECK(!extraer_txt("FWD", txt, sizeof(txt)));

  // El LCD parte a las 16 letras.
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

  // 50% de PWM ≈ 127 (mitad de 255).
  CHECK(pwm_desde_pct(50) == 127);
  CHECK(pwm_desde_pct(0) == 0);
  CHECK(pwm_desde_pct(100) == 255);

  // Arranque: parado, 50%, ruedas off.
  Robot r;
  robot_init(&r);
  CHECK(r.estado == ESTADO_PARADO);
  CHECK(r.velocidad == 50);
  check_off(&r);

  // Una flecha desde parado lo pone LISTO y enciende los pines de FWD.
  CHECK(robot_aplicar(&r, "FWD") == true);
  CHECK(r.estado == ESTADO_LISTO);
  CHECK(r.marcha == true);
  CHECK(r.pins.in1 == false);
  CHECK(r.pins.in2 == true);
  CHECK(r.pins.in3 == true);
  CHECK(r.pins.in4 == false);

  CHECK(robot_aplicar(&r, "PARAR") == true);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  // INICIAR deja listo pero sin mover.
  CHECK(robot_aplicar(&r, "INICIAR") == true);
  CHECK(r.estado == ESTADO_LISTO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "FWD") == true);
  CHECK(r.marcha == true);
  CHECK(r.pins.ena == 127);
  CHECK(r.pins.enb == 127);
  CHECK(r.pins.in1 == false);
  CHECK(r.pins.in2 == true);
  CHECK(r.pins.in3 == true);
  CHECK(r.pins.in4 == false);

  // Cambiar SPD en marcha actualiza el PWM al vuelo.
  CHECK(robot_aplicar(&r, "SPD 80") == true);
  CHECK(r.velocidad == 80);
  CHECK(r.pins.ena == pwm_desde_pct(80));
  CHECK(r.pins.enb == pwm_desde_pct(80));
  CHECK(r.pins.in2 == true);

  // HB no toca estado ni pines.
  CHECK(robot_aplicar(&r, "HB") == true);
  CHECK(r.estado == ESTADO_LISTO);
  CHECK(r.pins.in2 == true);
  CHECK(r.velocidad == 80);

  // TXT no frena las ruedas.
  CHECK(robot_aplicar(&r, "TXT hola") == true);
  CHECK(r.pins.in2 == true);

  CHECK(robot_aplicar(&r, "BACK") == true);
  CHECK(r.pins.in1 == true);
  CHECK(r.pins.in2 == false);
  CHECK(r.pins.in3 == false);
  CHECK(r.pins.in4 == true);
  CHECK(r.pins.ena == pwm_desde_pct(80));

  // PARAR apaga ruedas pero recuerda la velocidad.
  CHECK(robot_aplicar(&r, "PARAR") == true);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);
  CHECK(r.velocidad == 80);

  // SPD parado solo guarda el número, no enciende motores.
  CHECK(robot_aplicar(&r, "SPD 10") == true);
  CHECK(r.velocidad == 10);
  check_off(&r);

  CHECK(robot_aplicar(&r, "PARAR") == true);
  robot_init(&r);
  CHECK(robot_aplicar(&r, "Hola") == false);
  CHECK(r.estado == ESTADO_PARADO);

  // INICIAR otra vez no apaga una marcha que ya iba.
  robot_aplicar(&r, "INICIAR");
  robot_aplicar(&r, "FWD");
  CHECK(robot_aplicar(&r, "INICIAR") == true);
  CHECK(r.estado == ESTADO_LISTO);
  CHECK(r.pins.in2 == true);

  if (fails) {
    std::printf("%d checks failed\n", fails);
    return 1;
  }
  std::printf("all passed\n");
  return 0;
}

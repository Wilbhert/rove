#include <Arduino.h>
#include <WiFiS3.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "Arduino_LED_Matrix.h"
#include "commands.h"
#include "protocol.h"
#include "matrix_frames.h"
#include "wifi_secrets.h"

// ---------------------------------------------------------------------------
// Arduino UNO R4 WiFi = el "cuerpo" del robot.
//
// Recibe palabras por USB o por TCP (del ESP32 orquestador) y:
//   - mueve los pines del L298N (ruedas)
//   - pinta iconos en la matriz LED
//   - escribe texto en el LCD
//   - avisa "ALIVE" para que la web sepa que sigue vivo
// ---------------------------------------------------------------------------

// Pines del driver L298N. Canal A = rueda izquierda, canal B = derecha.
static const uint8_t PIN_ENA = 5;
static const uint8_t PIN_IN1 = 6;
static const uint8_t PIN_IN2 = 7;
static const uint8_t PIN_IN3 = 8;
static const uint8_t PIN_IN4 = 9;
static const uint8_t PIN_ENB = 3;

// El orquestador escucha en el puerto 9000. Es como el número de extensión.
static const uint16_t PUERTO_TCP = 9000;

// Si no llega ninguna línea en 2 s, paramos por seguridad.
static const unsigned long TIMEOUT_MS = 2000;

// Esperar 1 s entre reintentos de conexión TCP, para no saturar la red.
static const unsigned long REINTENTO_MS = 1000;

// Cada 1 s mandamos ALIVE al orquestador.
static const unsigned long ALIVE_MS = 1000;

// Si el último latido/comando del orquestador tiene más de 3 s, el enlace
// se considera caído (el LCD muestra "Orq --").
static const unsigned long ORQ_HB_MS = 3000;

// Cajón donde vamos juntando letras hasta que llega un Enter (\n).
struct BufferLinea {
  char datos[48];
  uint8_t len;
};

Robot robot;
BufferLinea linea_serial = {{0}, 0};
BufferLinea linea_tcp = {{0}, 0};
WiFiClient cli;
unsigned long ultima_linea = 0;
unsigned long ultimo_intento = 0;
uint8_t lcd_addr = 0x27;
LiquidCrystal_I2C lcd(0x27, 16, 2);
ArduinoLEDMatrix matrix;
bool lcd_ok = false;
bool lcd_user_text = false;
unsigned long proximo_alive = 0;
bool enlace_ok_prev = false;
bool tcp_conectado_prev = false;

// El LCD I2C suele vivir en la dirección 0x27 o 0x3F.
// Preguntamos por I2C: si alguien responde, esa es la dirección.
uint8_t detectar_lcd() {
  Wire.begin();
  Wire.beginTransmission(0x27);
  if (Wire.endTransmission() == 0) {
    return 0x27;
  }
  Wire.beginTransmission(0x3F);
  if (Wire.endTransmission() == 0) {
    return 0x3F;
  }
  return 0;
}

// Segunda fila del LCD: "Orq ok" o "Orq --", salvo si el usuario
// mandó un texto propio (entonces no lo pisamos).
void lcd_enlace(bool ok) {
  if (!lcd_ok || lcd_user_text) {
    return;
  }
  lcd.setCursor(0, 1);
  lcd.print(ok ? "Orq ok          " : "Orq --          ");
}

// ¿El cable invisible (TCP + latidos) sigue sano?
bool orq_enlace_ok() {
  return cli.connected() && (millis() - ultima_linea) <= ORQ_HB_MS;
}

// Grita "ALIVE" por TCP para que el orquestador encienda la pastilla "Motores".
void enviar_alive() {
  if (!cli.connected()) {
    return;
  }
  cli.print("ALIVE\n");
}

// Si el enlace cambió (ok <-> caído), actualiza el LCD una sola vez.
void actualizar_enlace_ui() {
  bool ok = orq_enlace_ok();
  if (ok != enlace_ok_prev) {
    enlace_ok_prev = ok;
    lcd_enlace(ok);
  }
}

// Elige el dibujo de la matriz según la palabra que acaba de llegar.
void matrix_por_comando(const char* s) {
  char txt[33];
  if (extraer_txt(s, txt, sizeof(txt))) {
    matrix_cargar(matrix, MTX_TXT);
    return;
  }
  int spd = 0;
  if (parse_spd(s, &spd)) {
    matrix_mostrar_velocidad(matrix, spd);
    return;
  }
  if (strcmp(s, "PARAR") == 0) {
    matrix_cargar(matrix, MTX_STOP);
    return;
  }
  if (strcmp(s, "INICIAR") == 0) {
    matrix_cargar(matrix, MTX_PLAY);
    return;
  }
  if (!robot.marcha) {
    return;
  }
  if (strcmp(s, "FWD") == 0) {
    matrix_cargar(matrix, MTX_FWD);
  } else if (strcmp(s, "BACK") == 0) {
    matrix_cargar(matrix, MTX_BACK);
  } else if (strcmp(s, "LEFT") == 0) {
    matrix_cargar(matrix, MTX_LEFT);
  } else if (strcmp(s, "RIGHT") == 0) {
    matrix_cargar(matrix, MTX_RIGHT);
  }
}

// Enciende el LCD al arrancar y escribe "R4 listo".
void lcd_boot() {
  delay(250);
  lcd_addr = detectar_lcd();
  if (lcd_addr == 0) {
    Serial.println("LCD sin I2C (0x27/0x3F)");
    lcd_ok = false;
    return;
  }
  lcd = LiquidCrystal_I2C(lcd_addr, 16, 2);
  lcd.init();
  lcd.backlight();
  lcd.clear();
  delay(20);
  lcd.setCursor(0, 0);
  lcd.print("R4 listo");
  lcd_ok = true;
  lcd_enlace(false);
  Serial.print("LCD ok 0x");
  Serial.println(lcd_addr, HEX);
}

// Escribe un texto de usuario en las 2 filas. Si viene vacío, vuelve
// a mostrar el estado del enlace.
void lcd_texto(const char* txt) {
  if (!lcd_ok) {
    Serial.println("LCD TXT ignorado (sin init)");
    return;
  }
  lcd_user_text = txt != 0 && txt[0] != 0;
  char l1[17];
  char l2[17];
  lcd_partir(txt, l1, l2);
  lcd.clear();
  delay(2);
  lcd.setCursor(0, 0);
  lcd.print(l1);
  lcd.setCursor(0, 1);
  lcd.print(l2);
  Serial.print("LCD TXT ");
  Serial.print(l1);
  Serial.print(" | ");
  Serial.println(l2);
  if (!lcd_user_text) {
    lcd_enlace(orq_enlace_ok());
  }
}

// Copia la "foto" de pines del struct Robot a los pines de verdad.
void escribir_pines() {
  analogWrite(PIN_ENA, robot.pins.ena);
  digitalWrite(PIN_IN1, robot.pins.in1 ? HIGH : LOW);
  digitalWrite(PIN_IN2, robot.pins.in2 ? HIGH : LOW);
  digitalWrite(PIN_IN3, robot.pins.in3 ? HIGH : LOW);
  digitalWrite(PIN_IN4, robot.pins.in4 ? HIGH : LOW);
  analogWrite(PIN_ENB, robot.pins.enb);
}

// Freno de emergencia: si algo se rompe (WiFi, TCP, silencio),
// manda PARAR y muestra el icono de stop.
void failsafe() {
  if (robot.estado == ESTADO_PARADO && !robot.marcha) {
    escribir_pines();
    return;
  }
  robot_aplicar(&robot, "PARAR");
  escribir_pines();
  matrix_cargar(matrix, MTX_STOP);
  Serial.println("FAILSAFE PARAR");
}

// Limpia la línea, la aplica al robot, pinta pines/matriz/LCD
// y, si todo fue bien, responde ACK por TCP.
void procesar_linea(char* s) {
  size_t n = strlen(s);
  while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == ' ')) {
    s[n - 1] = 0;
    n--;
  }
  if (n == 0) {
    return;
  }
  bool ok = robot_aplicar(&robot, s);
  if (ok) {
    ultima_linea = millis();
  }
  escribir_pines();
  if (ok) {
    matrix_por_comando(s);
  }
  char txt[33];
  if (extraer_txt(s, txt, sizeof(txt))) {
    lcd_texto(txt);
  } else if (strncmp(s, "TXT", 3) == 0) {
    Serial.println("IGN TXT (ASCII invalido)");
  }
  if (ok && !es_hb(s) && cli.connected()) {
    cli.print("ACK ");
    cli.print(s);
    cli.print('\n');
  }
  Serial.print(ok ? "OK " : "IGN ");
  Serial.println(s);
}

// Lee un Stream (USB o TCP) letra a letra. Cuando ve \n, procesa la frase.
// Si la línea se pasa de 47 letras, la tira: algo raro está pasando.
void poll_stream(Stream& s, BufferLinea& linea) {
  while (s.available() > 0) {
    char c = (char)s.read();
    if (c == '\n') {
      linea.datos[linea.len] = 0;
      procesar_linea(linea.datos);
      linea.len = 0;
    } else if (c != '\r') {
      if (linea.len < sizeof(linea.datos) - 1) {
        linea.datos[linea.len++] = c;
      } else {
        linea.len = 0;
      }
    }
  }
}

// Intenta conectar al ESP32 orquestador. No insiste más de una vez por segundo.
void conectar_tcp() {
  if (millis() - ultimo_intento < REINTENTO_MS) {
    return;
  }
  ultimo_intento = millis();
  Serial.print("TCP ");
  Serial.println(ORQUESTADOR_IP);
  if (cli.connect(ORQUESTADOR_IP, PUERTO_TCP)) {
    ultima_linea = millis();
    proximo_alive = millis();
    enlace_ok_prev = false;
    tcp_conectado_prev = true;
    Serial.println("TCP ok");
  } else {
    Serial.println("TCP fail");
  }
}

// setup() corre una sola vez al encender: pines, LCD, matriz y WiFi.
void setup() {
  pinMode(PIN_ENA, OUTPUT);
  pinMode(PIN_IN1, OUTPUT);
  pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_IN3, OUTPUT);
  pinMode(PIN_IN4, OUTPUT);
  pinMode(PIN_ENB, OUTPUT);
  robot_init(&robot);
  escribir_pines();
  Serial.begin(115200);
  delay(400);
  lcd_boot();
  matrix.begin();
  matrix_cargar(matrix, MTX_STOP);
  Serial.println("arduino-motores R4 PARADO");

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("WiFi");
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();
  unsigned long t1 = millis();
  while (WiFi.status() == WL_CONNECTED && WiFi.localIP() == IPAddress(0, 0, 0, 0) &&
         millis() - t1 < 10000) {
    delay(200);
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("IP ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi fail (USB Serial sigue activo)");
  }
}

// loop() corre en bucle para siempre. Es el "turno de juego" del robot:
// leer mandos, reconectar si hace falta, latir y frenar si hay silencio.
void loop() {
  poll_stream(Serial, linea_serial);
  if (WiFi.status() != WL_CONNECTED) {
    failsafe();
    return;
  }
  if (!cli.connected()) {
    if (tcp_conectado_prev) {
      failsafe();
    }
    tcp_conectado_prev = false;
    conectar_tcp();
    return;
  }
  if (!tcp_conectado_prev) {
    tcp_conectado_prev = true;
    ultima_linea = millis();
    enlace_ok_prev = false;
  }
  poll_stream(cli, linea_tcp);
  if (millis() >= proximo_alive) {
    proximo_alive = millis() + ALIVE_MS;
    enviar_alive();
  }
  actualizar_enlace_ui();
  if (millis() - ultima_linea >= TIMEOUT_MS) {
    failsafe();
  }
}

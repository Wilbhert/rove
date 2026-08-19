#include <Arduino.h>
#include <WiFiS3.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "Arduino_LED_Matrix.h"
#include "commands.h"
#include "protocol.h"
#include "matrix_frames.h"
#include "wifi_secrets.h"

static const uint8_t PIN_ENA = 5;
static const uint8_t PIN_IN1 = 6;
static const uint8_t PIN_IN2 = 7;
static const uint8_t PIN_IN3 = 8;
static const uint8_t PIN_IN4 = 9;
static const uint8_t PIN_ENB = 3;
static const uint16_t PUERTO_TCP = 9000;
static const unsigned long TIMEOUT_MS = 2000;
static const unsigned long REINTENTO_MS = 1000;
static const unsigned long ALIVE_MS = 1000;
static const unsigned long ORQ_HB_MS = 3000;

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

void lcd_enlace(bool ok) {
  if (!lcd_ok || lcd_user_text) {
    return;
  }
  lcd.setCursor(0, 1);
  lcd.print(ok ? "Orq ok          " : "Orq --          ");
}

bool orq_enlace_ok() {
  return cli.connected() && (millis() - ultima_linea) <= ORQ_HB_MS;
}

void enviar_alive() {
  if (!cli.connected()) {
    return;
  }
  cli.print("ALIVE\n");
}

void actualizar_enlace_ui() {
  bool ok = orq_enlace_ok();
  if (ok != enlace_ok_prev) {
    enlace_ok_prev = ok;
    lcd_enlace(ok);
  }
}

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

void escribir_pines() {
  analogWrite(PIN_ENA, robot.pins.ena);
  digitalWrite(PIN_IN1, robot.pins.in1 ? HIGH : LOW);
  digitalWrite(PIN_IN2, robot.pins.in2 ? HIGH : LOW);
  digitalWrite(PIN_IN3, robot.pins.in3 ? HIGH : LOW);
  digitalWrite(PIN_IN4, robot.pins.in4 ? HIGH : LOW);
  analogWrite(PIN_ENB, robot.pins.enb);
}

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

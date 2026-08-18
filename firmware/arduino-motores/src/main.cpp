#include <Arduino.h>
#include <WiFiS3.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "commands.h"
#include "protocol.h"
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
bool lcd_ok = false;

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
  return 0x27;
}

void lcd_boot() {
  lcd_addr = detectar_lcd();
  lcd = LiquidCrystal_I2C(lcd_addr, 16, 2);
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("R4 listo");
  lcd_ok = true;
}

void lcd_texto(const char* txt) {
  if (!lcd_ok) {
    return;
  }
  char l1[17];
  char l2[17];
  lcd_partir(txt, l1, l2);
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(l1);
  lcd.setCursor(0, 1);
  lcd.print(l2);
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
  char txt[33];
  if (extraer_txt(s, txt, sizeof(txt))) {
    lcd_texto(txt);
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
    Serial.println("TCP ok");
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
  Serial.println("arduino-motores R4 PARADO");

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("WiFi");
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();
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
    failsafe();
    conectar_tcp();
    return;
  }
  poll_stream(cli, linea_tcp);
  if (millis() - ultima_linea >= TIMEOUT_MS) {
    failsafe();
  }
}

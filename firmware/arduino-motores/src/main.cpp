#include <Arduino.h>
#include <SoftwareSerial.h>
#include "commands.h"
#include "protocol.h"

static const uint8_t PIN_ENA = 5;
static const uint8_t PIN_IN1 = 6;
static const uint8_t PIN_IN2 = 7;
static const uint8_t PIN_IN3 = 8;
static const uint8_t PIN_IN4 = 9;
static const uint8_t PIN_ENB = 3;
static const uint8_t PIN_RX_ESP = 10;
static const uint8_t PIN_TX_UNUSED = 11;

SoftwareSerial link(PIN_RX_ESP, PIN_TX_UNUSED);
Robot robot;
char linea[32];
uint8_t linea_len = 0;

void escribir_pines() {
  digitalWrite(PIN_ENA, robot.pins.ena ? HIGH : LOW);
  digitalWrite(PIN_IN1, robot.pins.in1 ? HIGH : LOW);
  digitalWrite(PIN_IN2, robot.pins.in2 ? HIGH : LOW);
  digitalWrite(PIN_IN3, robot.pins.in3 ? HIGH : LOW);
  digitalWrite(PIN_IN4, robot.pins.in4 ? HIGH : LOW);
  digitalWrite(PIN_ENB, robot.pins.enb ? HIGH : LOW);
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
  escribir_pines();
  Serial.print(ok ? "OK " : "IGN ");
  Serial.println(s);
}

void poll_stream(Stream& s) {
  while (s.available() > 0) {
    char c = (char)s.read();
    if (c == '\n') {
      linea[linea_len] = 0;
      procesar_linea(linea);
      linea_len = 0;
    } else if (c != '\r') {
      if (linea_len < sizeof(linea) - 1) {
        linea[linea_len++] = c;
      } else {
        linea_len = 0;
      }
    }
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
  Serial.begin(9600);
  link.begin(9600);
  Serial.println("arduino-motores listo PARADO");
}

void loop() {
  poll_stream(Serial);
  poll_stream(link);
}

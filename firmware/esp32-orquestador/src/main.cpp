#include <Arduino.h>
#include "commands.h"

static const int PIN_UART_RX_UNUSED = 16;
static const int PIN_UART_TX = 17;

char linea[32];
uint8_t linea_len = 0;

void uart_enviar(const char* cmd) {
  Serial2.print(cmd);
  Serial2.print('\n');
  Serial.print("UART ");
  Serial.println(cmd);
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, PIN_UART_RX_UNUSED, PIN_UART_TX);
  Serial.println("esp32 puente USB->UART");
}

void loop() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n') {
      linea[linea_len] = 0;
      if (linea_len > 0 && linea[linea_len - 1] == '\r') {
        linea[linea_len - 1] = 0;
      }
      if (comando_permitido(linea)) {
        uart_enviar(linea);
      } else if (linea[0] != 0) {
        Serial.print("IGN ");
        Serial.println(linea);
      }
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

#pragma once

#include <stdint.h>
#include "Arduino_LED_Matrix.h"

// ---------------------------------------------------------------------------
// Dibujos para la matriz LED 8x12 del Arduino UNO R4 WiFi.
//
// Cada dibujo es una cuadrícula de 8 filas x 12 columnas.
// 1 = LED encendido, 0 = apagado. Como un pixel-art diminuto.
// ---------------------------------------------------------------------------

// Convierte nuestra cuadrícula 8x12 en los 3 números de 32 bits que pide
// loadFrame() de ArduinoLEDMatrix. Recorre los 96 LEDs y, si hay un 1,
// enciende el bit correspondiente.
inline void matrix_cargar(ArduinoLEDMatrix& m, const uint8_t g[8][12]) {
  uint32_t f[3] = {0, 0, 0};
  for (int i = 0; i < 96; i++) {
    if (g[i / 12][i % 12]) {
      f[i / 32] |= (1UL << (31 - (i % 32)));
    }
  }
  m.loadFrame(f);
}

// Flecha hacia adelante (arriba).
static const uint8_t MTX_FWD[8][12] = {
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0},
    {0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
    {0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0},
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
};

// Flecha hacia atrás (abajo).
static const uint8_t MTX_BACK[8][12] = {
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0},
    {0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
    {0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
};

// Flecha a la izquierda.
static const uint8_t MTX_LEFT[8][12] = {
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0},
    {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0},
    {0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
};

// Flecha a la derecha.
static const uint8_t MTX_RIGHT[8][12] = {
    {0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0},
    {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0},
    {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0},
};

// Triángulo de "play" cuando llega INICIAR.
static const uint8_t MTX_PLAY[8][12] = {
    {0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
    {0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0},
    {0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
    {0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
};

// Icono de stop (un círculo con una marca) cuando el robot para.
static const uint8_t MTX_STOP[8][12] = {
    {0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0},
    {0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 0},
    {1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 1, 1},
    {1, 1, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1},
    {1, 1, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1},
    {1, 1, 0, 1, 1, 0, 0, 0, 0, 0, 1, 1},
    {0, 1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 0},
    {0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0},
};

// Dos "antenas" / ondas: hay enlace con el orquestador.
static const uint8_t MTX_LINK[8][12] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 0},
    {0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0},
    {0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 0},
    {0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
};

// Una X: no hay enlace.
static const uint8_t MTX_NOLINK[8][12] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0},
    {0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0},
    {0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0},
    {0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
};

// Las letras "TXT" cuando llega un mensaje para el LCD.
static const uint8_t MTX_TXT[8][12] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 1, 1, 1, 0, 1, 0, 1, 0, 1, 1, 1},
    {0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0},
    {0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0},
    {0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0},
    {0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
};

// Mini fuente de dígitos 3x5. Cada número es 5 filas; cada fila es un
// número de 3 bits (7 = 111, 5 = 101, 2 = 010...). Así cabe "88" o "100".
static const uint8_t FONT3[10][5] = {
    {7, 5, 5, 5, 7},
    {2, 6, 2, 2, 7},
    {7, 1, 7, 4, 7},
    {7, 1, 7, 1, 7},
    {5, 5, 7, 1, 1},
    {7, 4, 7, 1, 7},
    {7, 4, 7, 5, 7},
    {7, 1, 1, 1, 1},
    {7, 5, 7, 5, 7},
    {7, 5, 7, 1, 7},
};

// Pega un dígito 3x5 en la cuadrícula, en la fila/columna que le pidas.
inline void matrix_blit3(uint8_t g[8][12], int row, int col, int dig) {
  if (dig < 0 || dig > 9) {
    return;
  }
  for (int r = 0; r < 5; r++) {
    uint8_t bits = FONT3[dig][r];
    for (int c = 0; c < 3; c++) {
      int x = col + c;
      int y = row + r;
      if (x >= 0 && x < 12 && y >= 0 && y < 8) {
        g[y][x] = (bits >> (2 - c)) & 1;
      }
    }
  }
}

// Muestra la velocidad: dos dígitos (o 100) y una barrita abajo
// que se llena según el porcentaje. Como la batería de un celular.
inline void matrix_mostrar_velocidad(ArduinoLEDMatrix& m, int pct) {
  if (pct < 0) {
    pct = 0;
  }
  if (pct > 100) {
    pct = 100;
  }
  uint8_t g[8][12] = {{0}};
  if (pct >= 100) {
    matrix_blit3(g, 1, 0, 1);
    matrix_blit3(g, 1, 4, 0);
    matrix_blit3(g, 1, 8, 0);
  } else {
    matrix_blit3(g, 1, 2, pct / 10);
    matrix_blit3(g, 1, 7, pct % 10);
  }
  int barras = (pct * 12) / 100;
  for (int c = 0; c < barras && c < 12; c++) {
    g[7][c] = 1;
  }
  matrix_cargar(m, g);
}

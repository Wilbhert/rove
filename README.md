# Robot teleoperado (v1)

Demo educativa: web en el ESP32 orquestador, video MJPEG de la ESP32-CAM, motores en Arduino + L298N.

- Spec: `docs/superpowers/specs/2026-08-13-robot-teleoperado-web-design.md`

## Hardware

GND común: ESP32, Arduino, L298N.

| L298N | Arduino |
|-------|---------|
| ENA   | D5      |
| IN1   | D6      |
| IN2   | D7      |
| IN3   | D8      |
| IN4   | D9      |
| ENB   | D3      |

UART **solo** ESP32 GPIO17 (TX) → Arduino D10 (RX). GPIO16 ESP sin cable. **No** TX Arduino → ESP (5 V).

Motores: alimentación propia en el L298N. No usar el 5 V USB para motores.

Canal A = izquierda, canal B = derecha. Si un motor gira al revés, invertir sus dos cables en el L298N.

## Firmware

```text
firmware/arduino-motores      pio run -t upload
firmware/esp32-orquestador    editar include/wifi_secrets.h, pio run -t upload
firmware/esp32-cam            no tocar; ver README de esa carpeta
```

Tests de protocolo (sin hardware):

```text
g++ -std=c++17 tests/test_protocol.cpp -o tests/test_protocol.exe
.\tests\test_protocol.exe
```

## Uso

1. CAM y orquestador en la misma WiFi.
2. Monitor ESP 115200: copiar la IP.
3. Navegador: `http://IP-del-ESP/`.
4. Pegar URL del stream de la CAM.
5. Iniciar, luego flechas. Parar detiene. Cerrar la pestaña detiene.

## Aceptación v1

- [ ] Video de la CAM en la página
- [ ] Iniciar + flecha mueve; Parar detiene
- [ ] Cerrar pestaña detiene motores
- [ ] Un solo operador de mando a la vez

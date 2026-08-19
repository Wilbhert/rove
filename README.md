# Robot teleoperado (v3)

Demo educativa: web en el ESP32 orquestador, video MJPEG de la ESP32-CAM, motores y LCD en Arduino Uno R4 WiFi. Enlaces orquestador ↔ R4 (`:9000`) y orquestador ↔ CAM (`:9001`) por TCP.

- Spec v2: `docs/superpowers/specs/2026-08-18-r4-wifi-tcp-lcd-velocidad-design.md`
- Spec v3 (presencia): `docs/superpowers/specs/2026-08-19-presencia-tcp-stat-design.md`

## Hardware

R4 y L298N: GND común. El ESP32 no comparte GND con el R4.

| L298N | R4 |
|-------|-----|
| ENA   | D5  |
| IN1   | D6  |
| IN2   | D7  |
| IN3   | D8  |
| IN4   | D9  |
| ENB   | D3  |

LCD 1602 I2C (bus `Wire` a 5 V, no el conector Qwiic):

| LCD | R4 |
|-----|-----|
| VCC | 5 V (no 3.3 V) |
| GND | GND |
| SDA | A4 o el pin **SDA** junto a AREF (mismo bus) |
| SCL | A5 o el pin **SCL** junto a AREF (mismo bus) |

No uses el conector Qwiic: es 3.3 V y `Wire1`, el firmware habla por `Wire`. Si la pantalla queda en negro, gira el potenciómetro de contraste del backpack. Tras cablear, resetea el R4. El monitor USB 115200 debe mostrar `I2C 0x27` (o `0x3F`) y `LCD ok`.

Motores: alimentación propia en el L298N. No usar el 5 V USB para motores.

Canal A = izquierda, canal B = derecha. Si un motor gira al revés, invertir sus dos cables en el L298N.

## Firmware

```text
firmware/esp32-orquestador    editar include/wifi_secrets.h, pio run -t upload
                              monitor 115200: copiar IP · TCP 9000 (R4) y 9001 (CAM)
firmware/arduino-motores      editar include/wifi_secrets.h (mismo SSID y ORQUESTADOR_IP), pio run -t upload
firmware/esp32-cam              copiar wifi_secrets.h.example, pio run -t upload
                              stream: http://IP-CAM:81/stream
scripts/gen_web_page.py       tras editar web/index.html, regenera web_page.h
```

Tests de protocolo (sin hardware):

```text
g++ -std=c++17 -I firmware/shared tests/test_protocol.cpp -o tests/test_protocol.exe
.\tests\test_protocol.exe
```

## Uso

1. CAM, orquestador y R4 en la misma WiFi.
2. Monitor ESP 115200: copiar la IP al navegador y a `ORQUESTADOR_IP` del R4 y la CAM. TCP **9000** = R4, **9001** = CAM.
3. Navegador: `http://IP-del-ESP/`. Tres pills: **Web**, **Motores**, **Cam** (STAT cada 500 ms).
4. Pegar URL del stream de la CAM (`http://IP-CAM:81/stream`).
5. Iniciar, luego flechas. Slider 50 % por defecto; al arrastrar cambia PWM. Enviar texto al LCD (ASCII, 32).
6. Parar detiene. Cerrar la pestaña detiene. Si se cae el TCP, el R4 para en ~2 s.

## Aceptación v3

- [ ] Tres pills reflejan WS, R4 y CAM
- [ ] LED CAM fijo con orquestador; parpadeo sin enlace TCP
- [ ] R4 LCD `Orq ok` / matriz link cuando hay HB
- [ ] Mandos, slider, TXT y failsafe v2 siguen OK

## Aceptación v2

- [ ] Video de la CAM en la página
- [ ] Iniciar + flecha mueve; Parar detiene
- [ ] Slider en marcha cambia velocidad sin otro botón
- [ ] Enviar texto ASCII lo muestra el 1602
- [ ] Cerrar pestaña detiene motores
- [ ] Sin cable de datos ESP ↔ R4
- [ ] Cortar el enlace TCP deja motores en PARADO

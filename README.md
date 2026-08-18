# Robot teleoperado (v2)

Demo educativa: web en el ESP32 orquestador, video MJPEG de la ESP32-CAM, motores y LCD en Arduino Uno R4 WiFi. Enlace orquestador ↔ R4 por TCP, sin cable de datos.

- Spec: `docs/superpowers/specs/2026-08-18-r4-wifi-tcp-lcd-velocidad-design.md`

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

LCD 1602 I2C: VCC 5 V, GND, SDA (A4), SCL (A5). Direcciones 0x27 o 0x3F.

Motores: alimentación propia en el L298N. No usar el 5 V USB para motores.

Canal A = izquierda, canal B = derecha. Si un motor gira al revés, invertir sus dos cables en el L298N.

## Firmware

```text
firmware/esp32-orquestador    editar include/wifi_secrets.h, pio run -t upload
                              monitor 115200: copiar IP
firmware/arduino-motores      editar include/wifi_secrets.h (mismo SSID y ORQUESTADOR_IP), pio run -t upload
firmware/esp32-cam            no tocar; ver README de esa carpeta
```

Tests de protocolo (sin hardware):

```text
g++ -std=c++17 -I firmware/shared tests/test_protocol.cpp -o tests/test_protocol.exe
.\tests\test_protocol.exe
```

## Uso

1. CAM, orquestador y R4 en la misma WiFi.
2. Monitor ESP 115200: copiar la IP al navegador y a `ORQUESTADOR_IP` del R4. El orquestador sirve TCP en el puerto 9000 y el R4 se conecta como cliente.
3. Navegador: `http://IP-del-ESP/`.
4. Pegar URL del stream de la CAM.
5. Iniciar, luego flechas. Slider 50 % por defecto; al arrastrar cambia PWM. Enviar texto al LCD (ASCII, 32).
6. Parar detiene. Cerrar la pestaña detiene. Si se cae el TCP, el R4 para en ~2 s.

## Aceptación v2

- [ ] Video de la CAM en la página
- [ ] Iniciar + flecha mueve; Parar detiene
- [ ] Slider en marcha cambia velocidad sin otro botón
- [ ] Enviar texto ASCII lo muestra el 1602
- [ ] Cerrar pestaña detiene motores
- [ ] Sin cable de datos ESP ↔ R4
- [ ] Cortar el enlace TCP deja motores en PARADO

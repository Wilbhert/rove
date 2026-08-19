# ESP32-CAM (v3 — stream + presencia)

Firmware con stream MJPEG en `:81/stream` y heartbeat `CAM ALIVE` al orquestador en TCP `:9001`.

## Configuración

1. Copiar `include/wifi_secrets.h.example` → `include/wifi_secrets.h`
2. Mismo `WIFI_SSID` / `WIFI_PASSWORD` que orquestador y R4
3. `ORQUESTADOR_IP` = IP del ESP32 orquestador (monitor 115200)

```text
py -m platformio run -d firmware/esp32-cam -t upload
```

Monitor 115200: ver `IP` y `Use http://IP:81/stream` para la web.

## LED flash (GPIO 4)

| Estado | LED |
|--------|-----|
| Sin WiFi | apagado |
| WiFi OK, sin TCP al orquestador | parpadeo lento (LED rojo GPIO33) |
| TCP `:9001` OK, enviando `CAM ALIVE` | fijo encendido |

**LED rojo** junto al botón RESET = GPIO **33** (activo en LOW). **No** uses GPIO **4** (flash blanco del lente).

## Puertos

| Servicio | Puerto |
|----------|--------|
| MJPEG | 81 (`/stream`) |
| Presencia → orquestador | cliente TCP 9001 |

El video sigue yendo **directo** al navegador; el TCP solo registra presencia en la UI.

Desde la web del orquestador, el botón **Flash** envía `LAMP 0` / `LAMP 1` por TCP `:9001` y controla el **GPIO 4** (luz blanca del lente). El botón **Video** envía `VID 0` / `VID 1` y detiene o reanuda la transmisión MJPEG en `:81/stream` (la presencia `CAM ALIVE` sigue activa). Tras aplicar `LAMP` o `VID`, la CAM responde `ACK LAMP n` / `ACK VID n` al orquestador (igual que el R4 con los motores). El estado de video y flash se persiste en NVS de la CAM (sobrevive reinicios). El LED rojo de estado sigue en GPIO 33.

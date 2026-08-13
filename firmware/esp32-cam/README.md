# ESP32-CAM (v1)

No se reescribe el firmware. Usar el sketch que ya sirve el stream HTTP.

1. Misma WiFi que el ESP32 orquestador y el navegador.
2. Abrir en el PC la URL que ya funciona (ejemplo: `http://10.x.x.x:81/stream`).
3. Pegar esa URL en la página del orquestador (`Ver cámara`). Se guarda en `localStorage`.

El orquestador no habla con la CAM.

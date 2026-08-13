#pragma once

static const char INDEX_HTML[] PROGMEM = R"html(
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Robot</title>
  <style>
    body { font-family: sans-serif; max-width: 720px; margin: 1rem auto; }
    #cam { width: 100%; background: #222; min-height: 200px; }
    .row { display: flex; gap: 0.5rem; flex-wrap: wrap; margin: 0.5rem 0; }
    button { font-size: 1.1rem; padding: 0.6rem 1rem; }
    #estado { font-weight: bold; }
    #estado.off { color: #a00; }
    #estado.on { color: #060; }
    input[type=url], input[type=text] { flex: 1; min-width: 12rem; }
  </style>
</head>
<body>
  <h1>Robot teleoperado</h1>
  <p>WebSocket: <span id="estado" class="off">desconectado</span></p>
  <div class="row">
    <input id="camurl" type="text" placeholder="http://10.x.x.x:81/stream" />
    <button type="button" id="aplicarcam">Ver cámara</button>
  </div>
  <img id="cam" alt="stream CAM">
  <div class="row">
    <button type="button" data-cmd="INICIAR">Iniciar</button>
    <button type="button" data-cmd="PARAR">Parar</button>
  </div>
  <div class="row">
    <button type="button" data-cmd="FWD">↑</button>
  </div>
  <div class="row">
    <button type="button" data-cmd="LEFT">←</button>
    <button type="button" data-cmd="RIGHT">→</button>
  </div>
  <div class="row">
    <button type="button" data-cmd="BACK">↓</button>
  </div>
  <script>
    const estado = document.getElementById("estado");
    const camurl = document.getElementById("camurl");
    const cam = document.getElementById("cam");
    const saved = localStorage.getItem("cam_url") || "";
    camurl.value = saved;
    if (saved) { cam.src = saved; }

    document.getElementById("aplicarcam").onclick = function () {
      localStorage.setItem("cam_url", camurl.value);
      cam.src = camurl.value || "";
    };

    let ws;
    function setEstado(ok) {
      estado.textContent = ok ? "conectado" : "desconectado";
      estado.className = ok ? "on" : "off";
    }
    function conectar() {
      ws = new WebSocket("ws://" + location.host + "/ws");
      ws.onopen = function () { setEstado(true); };
      ws.onclose = function () {
        setEstado(false);
        setTimeout(conectar, 1000);
      };
      ws.onerror = function () { ws.close(); };
    }
    document.querySelectorAll("button[data-cmd]").forEach(function (btn) {
      btn.onclick = function () {
        if (ws && ws.readyState === 1) {
          ws.send(btn.getAttribute("data-cmd"));
        }
      };
    });
    conectar();
  </script>
</body>
</html>
)html";

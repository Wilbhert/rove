#pragma once

static const char INDEX_HTML[] PROGMEM = R"html(
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
  <title>Robot</title>
  <style>
    :root {
      --bg: #071018;
      --panel: #0f1c28;
      --line: #1e3a4c;
      --text: #e8f4ff;
      --muted: #8aa4b8;
      --cyan: #2ee6d6;
      --go: #3ee0a0;
      --stop: #ff5d6c;
    }
    * { box-sizing: border-box; }
    body {
      margin: 0;
      min-height: 100dvh;
      font-family: ui-sans-serif, system-ui, sans-serif;
      color: var(--text);
      background:
        radial-gradient(900px 420px at 10% -10%, #12324a 0%, transparent 55%),
        radial-gradient(700px 380px at 110% 10%, #0a3d38 0%, transparent 50%),
        var(--bg);
    }
    .wrap { max-width: 520px; margin: 0 auto; padding: 16px 16px 28px; }
    header { display: flex; align-items: center; justify-content: space-between; gap: 12px; margin-bottom: 14px; }
    h1 { margin: 0; font-size: 1.25rem; letter-spacing: .04em; }
    h1 span { color: var(--cyan); }
    .pill {
      display: flex; align-items: center; gap: 8px;
      padding: 6px 10px; border-radius: 999px;
      background: #0b1822; border: 1px solid var(--line); font-size: .78rem;
    }
    .dot { width: 8px; height: 8px; border-radius: 50%; background: #ff5d6c; }
    .pill.on .dot { background: var(--go); box-shadow: 0 0 8px var(--go); }
    .pill.off .dot { background: var(--stop); }
    .screen {
      position: relative; overflow: hidden; border-radius: 18px;
      border: 1px solid var(--line); background: #02080d; min-height: 210px;
      box-shadow: 0 12px 40px rgba(0,0,0,.35);
    }
    #cam { display: block; width: 100%; min-height: 210px; object-fit: cover; background: #02080d; }
    .hud {
      position: absolute; left: 10px; bottom: 10px;
      font-size: .72rem; color: var(--cyan); letter-spacing: .12em;
      text-transform: uppercase; background: rgba(7,16,24,.7); padding: 4px 8px; border-radius: 8px;
    }
    .camrow { display: flex; gap: 8px; margin: 12px 0 18px; }
    input[type=text] {
      flex: 1; min-width: 0; border: 1px solid var(--line); border-radius: 12px;
      background: var(--panel); color: var(--text); padding: 12px 12px; font-size: 16px;
    }
    .ghost, .go, .halt, .pad button {
      border: 0; cursor: pointer; font-weight: 700; color: var(--text);
    }
    .ghost {
      background: var(--panel); border: 1px solid var(--line); border-radius: 12px; padding: 12px 14px;
    }
    .actions { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; margin-bottom: 18px; }
    .go { background: linear-gradient(180deg, #49f0b3, #1fb37e); color: #042016; border-radius: 14px; padding: 16px; font-size: 1.05rem; }
    .halt { background: linear-gradient(180deg, #ff7a86, #e23b4c); border-radius: 14px; padding: 16px; font-size: 1.05rem; }
    .pad {
      display: grid; grid-template-columns: 1fr 1fr 1fr; grid-template-rows: 1fr 1fr 1fr;
      gap: 10px; width: min(280px, 100%); margin: 0 auto;
    }
    .pad button {
      height: 72px; border-radius: 18px; font-size: 1.6rem;
      background: var(--panel); border: 1px solid var(--line); color: var(--cyan);
    }
    .pad button:active { transform: scale(.96); background: #173445; }
    .pad .u { grid-column: 2; grid-row: 1; }
    .pad .l { grid-column: 1; grid-row: 2; }
    .pad .r { grid-column: 3; grid-row: 2; }
    .pad .d { grid-column: 2; grid-row: 3; }
    .hint { text-align: center; color: var(--muted); font-size: .8rem; margin-top: 14px; }
    .speed { margin: 18px 0 10px; }
    .speed label {
      display: flex; justify-content: space-between;
      color: var(--muted); font-size: .85rem; margin-bottom: 6px;
    }
    input[type=range] { width: 100%; accent-color: var(--cyan); }
    .txtrow { display: flex; gap: 8px; margin-top: 12px; }
  </style>
</head>
<body>
  <div class="wrap">
    <header>
      <h1>Robot <span>live v2</span></h1>
      <div id="pill" class="pill off"><span class="dot"></span><span id="estado">desconectado</span></div>
    </header>
    <div class="screen">
      <img id="cam" alt="stream CAM">
      <div class="hud">CAM · MJPEG</div>
    </div>
    <div class="camrow">
      <input id="camurl" type="text" placeholder="http://10.x.x.x:81/stream" />
      <button type="button" class="ghost" id="aplicarcam">Ver</button>
    </div>
    <div class="actions">
      <button type="button" class="go" data-cmd="INICIAR">Iniciar</button>
      <button type="button" class="halt" data-cmd="PARAR">Parar</button>
    </div>
    <div class="pad">
      <button type="button" class="u" data-cmd="FWD">↑</button>
      <button type="button" class="l" data-cmd="LEFT">←</button>
      <button type="button" class="r" data-cmd="RIGHT">→</button>
      <button type="button" class="d" data-cmd="BACK">↓</button>
    </div>
    <div class="speed">
      <label>Velocidad <span id="veln">50</span>%</label>
      <input id="vel" type="range" min="0" max="100" value="50">
    </div>
    <div class="txtrow">
      <input id="lcdtxt" type="text" maxlength="32" placeholder="Texto LCD (ASCII)" />
      <button type="button" class="ghost" id="enviartxt">Enviar</button>
    </div>
    <p class="hint">Misma WiFi · slider en vivo · LCD ASCII</p>
  </div>
  <script>
    const estado = document.getElementById("estado");
    const pill = document.getElementById("pill");
    const camurl = document.getElementById("camurl");
    const cam = document.getElementById("cam");
    const saved = localStorage.getItem("cam_url") || "";
    camurl.value = saved;

    function urlStream(raw) {
      raw = (raw || "").trim();
      if (!raw) return "";
      if (!/^https?:\/\//i.test(raw)) raw = "http://" + raw;
      try {
        var u = new URL(raw);
        var soloHost = !u.pathname || u.pathname === "/";
        if (soloHost) {
          if (!u.port) u.port = "81";
          u.pathname = "/stream";
        }
        return u.toString();
      } catch (e) {
        return raw;
      }
    }

    function aplicarCam() {
      var url = urlStream(camurl.value);
      camurl.value = url;
      localStorage.setItem("cam_url", url);
      cam.src = url || "";
    }

    if (saved) { aplicarCam(); }

    document.getElementById("aplicarcam").onclick = aplicarCam;

    let ws;
    let lastSpd = 0;
    const vel = document.getElementById("vel");
    const veln = document.getElementById("veln");
    const lcdtxt = document.getElementById("lcdtxt");

    function setEstado(ok) {
      estado.textContent = ok ? "conectado" : "desconectado";
      pill.className = ok ? "pill on" : "pill off";
    }

    function sendSpd(force) {
      veln.textContent = vel.value;
      var now = Date.now();
      if (!force && now - lastSpd < 100) return;
      lastSpd = now;
      if (ws && ws.readyState === 1) {
        ws.send("SPD " + vel.value);
      }
    }

    function enviarTxt() {
      if (ws && ws.readyState === 1) {
        var texto = lcdtxt.value.replace(/[^\x20-\x7E]/g, "");
        ws.send("TXT " + texto);
      }
    }

    function conectar() {
      ws = new WebSocket("ws://" + location.host + "/ws");
      ws.onopen = function () {
        setEstado(true);
        sendSpd(true);
      };
      ws.onclose = function () { setEstado(false); };
      ws.onerror = function () { ws.close(); };
    }

    vel.oninput = function () { sendSpd(false); };
    vel.onchange = function () { sendSpd(true); };
    document.getElementById("enviartxt").onclick = enviarTxt;
    lcdtxt.addEventListener("keydown", function (e) {
      if (e.key === "Enter") {
        e.preventDefault();
        enviarTxt();
      }
    });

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

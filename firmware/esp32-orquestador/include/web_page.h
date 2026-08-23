#pragma once

// Autogenerado por scripts/gen_web_page.py. No edites este archivo a mano:
// cambia web/index.html y vuelve a ejecutar el script.
// INDEX_HTML es la página completa guardada en flash (PROGMEM).
static const char INDEX_HTML[] PROGMEM = R"html(
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
  <title>Robot</title>
  <!--
    Página de control del robot. El ESP32 orquestador la sirve en http://su-IP/.
    Tres pastillas (Web / Motores / Cam) dicen si cada pieza está viva.
    El video NO pasa por el orquestador: el <img> pide el MJPEG a la CAM.
  -->
  <style>
    /* Paleta: colores con nombre para no repetir códigos hex. */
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
    header { display: flex; flex-wrap: wrap; align-items: flex-start; justify-content: space-between; gap: 10px; margin-bottom: 14px; }
    h1 { margin: 0; font-size: 1.25rem; letter-spacing: .04em; flex: 1 1 140px; }
    h1 span { color: var(--cyan); }
    .status { display: flex; flex-wrap: wrap; gap: 6px; justify-content: flex-end; }
    /* Pastilla = chip con un puntito verde/rojo. */
    .pill {
      display: flex; align-items: center; gap: 6px;
      padding: 5px 9px; border-radius: 999px;
      background: #0b1822; border: 1px solid var(--line); font-size: .72rem;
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
    .camrow { display: flex; gap: 8px; margin: 12px 0 10px; }
    .lamprow { display: flex; gap: 8px; margin: 0 0 18px; }
    .ghost.lamp-on { border-color: var(--cyan); color: var(--cyan); box-shadow: 0 0 12px rgba(46,230,214,.25); }
    .ghost.vid-on { border-color: var(--go); color: var(--go); box-shadow: 0 0 12px rgba(62,224,160,.25); }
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
    /* Cruz de flechas: 3x3, solo se usan arriba/izq/der/abajo. */
    .pad {
      display: grid; grid-template-columns: 1fr 1fr 1fr; grid-template-rows: 1fr 1fr 1fr;
      gap: 10px; width: min(280px, 100%); margin: 0 auto;
      touch-action: none;
    }
    .pad button {
      height: 72px; border-radius: 18px; font-size: 1.6rem;
      background: var(--panel); border: 1px solid var(--line); color: var(--cyan);
    }
    .pad button.pressed { transform: scale(.96); background: #173445; }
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
    .ackhint { text-align: center; color: var(--muted); font-size: .72rem; margin-top: 8px; min-height: 1em; }
  </style>
</head>
<body>
  <div class="wrap">
    <header>
      <h1>Robot <span>live v3</span></h1>
      <div class="status">
        <div id="pill-ws" class="pill off"><span class="dot"></span><span>Web</span></div>
        <div id="pill-r4" class="pill off"><span class="dot"></span><span>Motores</span></div>
        <div id="pill-cam" class="pill off"><span class="dot"></span><span>Cam</span></div>
      </div>
    </header>
    <div class="screen">
      <img id="cam" alt="stream CAM">
      <div class="hud">CAM · MJPEG</div>
    </div>
    <div class="camrow">
      <input id="camurl" type="text" placeholder="http://10.x.x.x:81/stream" />
      <button type="button" class="ghost" id="aplicarcam">Ver</button>
    </div>
    <div class="lamprow">
      <button type="button" class="ghost vid-on" id="vidbtn">Video on</button>
      <button type="button" class="ghost" id="lampbtn">Flash off</button>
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
    <p id="ackhint" class="ackhint"></p>
  </div>
  <script>
    // ---- Atajos a los elementos de la página ----
    const pillWs = document.getElementById("pill-ws");
    const pillR4 = document.getElementById("pill-r4");
    const pillCam = document.getElementById("pill-cam");
    const ackhint = document.getElementById("ackhint");
    const camurl = document.getElementById("camurl");
    const cam = document.getElementById("cam");
    // localStorage = cajón del navegador que sobrevive a recargar la página.
    const saved = localStorage.getItem("cam_url") || "";
    camurl.value = saved;

    // Completa una URL de cámara. Si solo pones la IP, añade :81/stream.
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

    // Guarda la URL y se la pone al <img>. Así empieza el MJPEG.
    function aplicarCam() {
      var url = urlStream(camurl.value);
      camurl.value = url;
      localStorage.setItem("cam_url", url);
      cam.src = url || "";
    }

    if (saved) { aplicarCam(); }

    document.getElementById("aplicarcam").onclick = aplicarCam;

    let vidOn = localStorage.getItem("vid_on") !== "0";
    const vidbtn = document.getElementById("vidbtn");
    // Pinta el botón Video y, si está on, vuelve a pedir el stream.
    function setVidUi(on, persist) {
      vidOn = on;
      vidbtn.textContent = on ? "Video on" : "Video off";
      vidbtn.className = on ? "ghost vid-on" : "ghost";
      if (persist !== false) {
        localStorage.setItem("vid_on", on ? "1" : "0");
      }
      if (on) {
        aplicarCam();
      } else {
        cam.src = "";
      }
    }
    setVidUi(vidOn, false);
    vidbtn.onclick = function () {
      setVidUi(!vidOn);
      if (ws && ws.readyState === 1) {
        ws.send("VID " + (vidOn ? "1" : "0"));
      }
    };

    let lampOn = localStorage.getItem("lamp_on") === "1";
    const lampbtn = document.getElementById("lampbtn");
    // Pinta el botón Flash. persist=false = solo dibujar, no guardar.
    function setLampUi(on, persist) {
      lampOn = on;
      lampbtn.textContent = on ? "Flash on" : "Flash off";
      lampbtn.className = on ? "ghost lamp-on" : "ghost";
      if (persist !== false) {
        localStorage.setItem("lamp_on", on ? "1" : "0");
      }
    }
    setLampUi(lampOn, false);
    lampbtn.onclick = function () {
      setLampUi(!lampOn);
      if (ws && ws.readyState === 1) {
        ws.send("LAMP " + (lampOn ? "1" : "0"));
      }
    };

    let ws;
    let lastSpd = 0;
    const vel = document.getElementById("vel");
    const veln = document.getElementById("veln");
    const lcdtxt = document.getElementById("lcdtxt");

    // Verde / rojo en una pastilla.
    function setPill(el, ok) {
      el.className = ok ? "pill on" : "pill off";
    }

    // Lee "STAT ws=1 r4=0 cam=1" y actualiza Motores y Cam.
    // La pastilla Web la controla onopen/onclose, no este mensaje.
    function parseStat(msg) {
      if (msg.indexOf("STAT ws=") !== 0) return false;
      var m = msg.match(/^STAT ws=(\d) r4=(\d) cam=(\d)$/);
      if (!m) return false;
      setPill(pillR4, m[2] === "1");
      setPill(pillCam, m[3] === "1");
      return true;
    }

    // Manda "SPD n" como mucho cada 100 ms para no inundar el WebSocket.
    function sendSpd(force) {
      veln.textContent = vel.value;
      var now = Date.now();
      if (!force && now - lastSpd < 100) return;
      lastSpd = now;
      if (ws && ws.readyState === 1) {
        ws.send("SPD " + vel.value);
      }
    }

    // Si el ACK es de LAMP o VID, sincroniza los botones con lo que hizo la CAM.
    function syncCamDesdeAck(msg) {
      var m = msg.match(/^ACK (LAMP|VID) ([01])$/);
      if (!m) return false;
      if (m[1] === "VID") {
        setVidUi(m[2] === "1", false);
      } else {
        setLampUi(m[2] === "1", false);
      }
      return true;
    }

    // Al conectar, le decimos a la CAM el estado que recordamos.
    function enviarEstadoCam() {
      if (!ws || ws.readyState !== 1) return;
      ws.send("VID " + (vidOn ? "1" : "0"));
      ws.send("LAMP " + (lampOn ? "1" : "0"));
    }

    // Quita tildes/emojis y manda "TXT hola" al LCD.
    function enviarTxt() {
      if (ws && ws.readyState === 1) {
        var texto = lcdtxt.value.replace(/[^\x20-\x7E]/g, "");
        ws.send("TXT " + texto);
      }
    }

    // Abre el walkie-talkie WebSocket contra el mismo host de la página, ruta /ws.
    // readyState 1 = OPEN (se puede mandar).
    function conectar() {
      ws = new WebSocket("ws://" + location.host + "/ws");
      ws.onopen = function () {
        setPill(pillWs, true);
        sendSpd(true);
        enviarEstadoCam();
      };
      ws.onclose = function () {
        pararPad();
        setPill(pillWs, false);
        setPill(pillR4, false);
        setPill(pillCam, false);
        setVidUi(vidOn, false);
        setLampUi(lampOn, false);
      };
      ws.onerror = function () { ws.close(); };
      ws.onmessage = function (ev) {
        if (typeof ev.data !== "string") return;
        if (parseStat(ev.data)) return;
        if (ev.data.indexOf("ACK ") === 0) {
          ackhint.textContent = ev.data;
          syncCamDesdeAck(ev.data);
        }
      };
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

    const DIRS = new Set(["FWD", "BACK", "LEFT", "RIGHT"]);
    let padActivo = null;
    let padBtn = null;

    function wsSend(cmd) {
      if (ws && ws.readyState === 1) {
        ws.send(cmd);
      }
    }

    function setPadPressed(btn, on) {
      if (btn) {
        btn.classList.toggle("pressed", on);
      }
    }

    // Suelta la flecha: deja de verse "apretada" y manda PARAR.
    function pararPad() {
      if (!padActivo) return;
      setPadPressed(padBtn, false);
      padActivo = null;
      padBtn = null;
      wsSend("PARAR");
    }

    // Mantener pulsado = ir. pointer capture = aunque el dedo se salga
    // del botón, seguimos recibiendo el "solté".
    function iniciarPad(cmd, btn, e) {
      if (padActivo === cmd) return;
      if (padActivo) pararPad();
      padActivo = cmd;
      padBtn = btn;
      setPadPressed(btn, true);
      wsSend(cmd);
      if (btn.setPointerCapture) {
        btn.setPointerCapture(e.pointerId);
      }
    }

    document.querySelectorAll(".pad button[data-cmd]").forEach(function (btn) {
      btn.addEventListener("pointerdown", function (e) {
        e.preventDefault();
        var cmd = btn.getAttribute("data-cmd");
        if (!DIRS.has(cmd)) return;
        iniciarPad(cmd, btn, e);
      });
      btn.addEventListener("pointerup", pararPad);
      btn.addEventListener("pointercancel", pararPad);
      btn.addEventListener("pointerleave", function (e) {
        if (padBtn === btn && btn.hasPointerCapture && btn.hasPointerCapture(e.pointerId)) {
          pararPad();
        }
      });
    });

    document.querySelectorAll(".actions button[data-cmd]").forEach(function (btn) {
      btn.onclick = function () {
        pararPad();
        wsSend(btn.getAttribute("data-cmd"));
      };
    });

    // Si cambias de pestaña o minimizas, frena. Mejor quieto que a ciegas.
    window.addEventListener("blur", pararPad);
    document.addEventListener("visibilitychange", function () {
      if (document.hidden) pararPad();
    });

    conectar();
  </script>
</body>
</html>

)html";

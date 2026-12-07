// GENERADO por 05_codigo_fuente_y_pruebas/build.py desde pagina.html. No editar.
#pragma once
#include <pgmspace.h>
const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="es">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#0a0e13">
<title>Banco de pruebas · Motores brushless</title>
<style>
:root{--bg:#0a0e13;--s1:#111821;--s2:#172130;--s3:#1d2a3c;--bd:#233044;--tx:#e8eef6;--mu:#8798ad;--ac:#2dd4bf;--ac2:#14b8a6;--ok:#22c55e;--wa:#f59e0b;--er:#ef4444;--bl:#60a5fa;--vi:#a78bfa;--ro:#fb7185}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html{color-scheme:dark}
body{margin:0;background:radial-gradient(900px 500px at 85% -10%,rgba(45,212,191,.10),transparent),radial-gradient(700px 400px at -10% 10%,rgba(96,165,250,.07),transparent),var(--bg);color:var(--tx);font:14px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,Helvetica,Arial,sans-serif;min-height:100vh;font-variant-numeric:tabular-nums}
button,input,select{font:inherit;color:inherit}
.wrap{max-width:1240px;margin:0 auto;padding:0 16px 80px}
/* ---------- encabezado ---------- */
.top{position:sticky;top:0;z-index:20;background:rgba(10,14,19,.86);backdrop-filter:blur(10px);border-bottom:1px solid var(--bd)}
.top .in{max-width:1240px;margin:0 auto;padding:10px 16px;display:flex;align-items:center;gap:14px;flex-wrap:wrap}
.brand{display:flex;align-items:center;gap:10px;margin-right:auto}
.logo{width:36px;height:36px;border-radius:10px;background:linear-gradient(135deg,var(--ac),var(--bl));display:grid;place-items:center;color:#06231f}
.brand b{display:block;font-size:15px;letter-spacing:.2px}
.brand small{color:var(--mu);font-size:12px}
.chips{display:flex;gap:6px;flex-wrap:wrap}
.chip{display:inline-flex;align-items:center;gap:6px;padding:4px 10px;border-radius:999px;background:var(--s2);border:1px solid var(--bd);font-size:12px;color:var(--mu);white-space:nowrap}
.chip i{width:8px;height:8px;border-radius:50%;background:var(--mu)}
.chip.ok{color:var(--tx)}.chip.ok i{background:var(--ok);box-shadow:0 0 8px var(--ok)}
.chip.warn{color:var(--tx)}.chip.warn i{background:var(--wa);box-shadow:0 0 8px var(--wa)}
.chip.bad{color:var(--tx)}.chip.bad i{background:var(--er);box-shadow:0 0 8px var(--er)}
.chip.live i{animation:pulse 1.2s infinite}
@keyframes pulse{50%{opacity:.25}}
.estop{background:linear-gradient(#ff5a5a,#d92d2d);border:0;border-radius:10px;padding:10px 22px;color:#fff;font-weight:800;letter-spacing:1px;cursor:pointer;box-shadow:0 4px 18px rgba(239,68,68,.35)}
.estop:active{transform:translateY(1px)}
.tabs{max-width:1240px;margin:0 auto;padding:0 12px;display:flex;gap:2px;overflow-x:auto}
.tab-b{background:none;border:0;padding:11px 14px;color:var(--mu);cursor:pointer;border-bottom:2px solid transparent;white-space:nowrap;font-weight:600}
.tab-b:hover{color:var(--tx)}
.tab-b.on{color:var(--ac);border-color:var(--ac)}
.tab{display:none;padding-top:16px}.tab.on{display:block}
/* ---------- tarjetas ---------- */
.card{background:linear-gradient(180deg,var(--s1),#0f161f);border:1px solid var(--bd);border-radius:16px;padding:16px;margin-bottom:14px}
.card h2{margin:0 0 12px;font-size:12px;letter-spacing:1.2px;text-transform:uppercase;color:var(--mu);font-weight:700;display:flex;align-items:center;gap:8px}
.card h2 .sp{margin-left:auto;display:flex;gap:6px;text-transform:none;letter-spacing:0}
.grid{display:grid;gap:14px}
.g3{grid-template-columns:repeat(3,1fr)}
.g2{grid-template-columns:repeat(2,1fr)}
.g6{grid-template-columns:repeat(6,1fr)}
.g-auto{grid-template-columns:repeat(auto-fit,minmax(260px,1fr))}
@media(max-width:980px){.g6{grid-template-columns:repeat(3,1fr)}.g3{grid-template-columns:1fr}}
@media(max-width:700px){.g2{grid-template-columns:1fr}.g6{grid-template-columns:repeat(2,1fr)}.brand small{display:none}}
/* ---------- indicadores ---------- */
.gauge{position:relative;text-align:center;padding-top:4px}
.gauge svg{width:100%;max-width:300px;display:block;margin:0 auto}
.g-bg{fill:none;stroke:var(--s3);stroke-width:14;stroke-linecap:round}
.g-fg{fill:none;stroke-width:14;stroke-linecap:round;transition:stroke-dashoffset .25s ease}
.gauge .val{position:absolute;left:0;right:0;top:44%;font-size:34px;font-weight:800;letter-spacing:-.5px}
.gauge .unit{font-size:13px;color:var(--mu);font-weight:600;margin-left:4px}
.gauge .lbl{color:var(--mu);font-size:12px;letter-spacing:1px;text-transform:uppercase;margin-top:2px}
.gauge .sub{color:var(--mu);font-size:12px;margin-top:2px;min-height:17px}
.tile{background:var(--s1);border:1px solid var(--bd);border-radius:14px;padding:12px 14px}
.tile .l{color:var(--mu);font-size:11px;letter-spacing:1px;text-transform:uppercase}
.tile .v{font-size:26px;font-weight:800;margin:2px 0}
.tile .v small{font-size:12px;color:var(--mu);font-weight:600;margin-left:3px}
.tile .m{color:var(--mu);font-size:11px}
/* ---------- control del motor ---------- */
.ctl{display:grid;grid-template-columns:1fr auto;gap:16px;align-items:start}
@media(max-width:700px){.ctl{grid-template-columns:1fr}}
.thr-big{display:flex;align-items:baseline;gap:10px;margin-bottom:6px}
.thr-big b{font-size:54px;line-height:1;font-weight:800;letter-spacing:-1px}
.thr-big span{color:var(--mu)}
input[type=range]{-webkit-appearance:none;appearance:none;width:100%;height:34px;background:transparent;margin:6px 0;cursor:pointer;--p:0%}
input[type=range]::-webkit-slider-runnable-track{height:12px;border-radius:8px;background:linear-gradient(90deg,var(--ac) var(--p),var(--s3) var(--p))}
input[type=range]::-moz-range-track{height:12px;border-radius:8px;background:linear-gradient(90deg,var(--ac) var(--p),var(--s3) var(--p))}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:30px;height:30px;border-radius:50%;background:#fff;border:4px solid var(--ac);margin-top:-9px;box-shadow:0 2px 10px rgba(0,0,0,.5)}
input[type=range]::-moz-range-thumb{width:22px;height:22px;border-radius:50%;background:#fff;border:4px solid var(--ac)}
input[type=range]:disabled{opacity:.35;cursor:not-allowed}
.ticks{display:flex;justify-content:space-between;color:var(--mu);font-size:11px;margin-top:-2px}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
.btn{background:var(--s2);border:1px solid var(--bd);border-radius:10px;padding:9px 14px;cursor:pointer;font-weight:600;transition:.15s}
.btn:hover:not(:disabled){background:var(--s3);border-color:#32445d}
.btn:disabled{opacity:.4;cursor:not-allowed}
.btn.pri{background:linear-gradient(var(--ac),var(--ac2));color:#04231f;border:0}
.btn.pri:hover:not(:disabled){filter:brightness(1.08);background:linear-gradient(var(--ac),var(--ac2))}
.btn.dng{background:rgba(239,68,68,.14);border-color:rgba(239,68,68,.45);color:#ffb4b4}
.btn.sm{padding:5px 10px;font-size:12px;border-radius:8px}
.btn.arm{min-width:150px}
.btn.arm.on{background:rgba(245,158,11,.16);border-color:var(--wa);color:#ffd9a0}
.armbox{display:flex;flex-direction:column;gap:8px;min-width:200px}
.hint{color:var(--mu);font-size:12px}
.pre{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px}
/* ---------- formularios ---------- */
label.f{display:flex;flex-direction:column;gap:4px;color:var(--mu);font-size:12px}
.in,select.in{background:var(--bg);border:1px solid var(--bd);border-radius:9px;padding:8px 10px;color:var(--tx);width:100%;min-width:0}
.in:focus,select.in:focus{outline:2px solid rgba(45,212,191,.45);border-color:var(--ac)}
.form{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px}
.sw{display:flex;align-items:center;gap:10px;color:var(--tx);font-size:13px;cursor:pointer}
.sw input{width:18px;height:18px;accent-color:var(--ac)}
/* ---------- gráficas ---------- */
.ch{background:var(--s1);border:1px solid var(--bd);border-radius:14px;padding:10px 12px 6px}
.ch .hd{display:flex;align-items:baseline;gap:8px;margin-bottom:2px}
.ch .hd b{font-size:12px;letter-spacing:1px;text-transform:uppercase;color:var(--mu)}
.ch .hd .now{margin-left:auto;font-weight:800;font-size:18px}
.ch .hd .lg{display:flex;gap:10px;font-size:11px;color:var(--mu)}
.ch .hd .lg i{display:inline-block;width:10px;height:3px;border-radius:2px;margin-right:4px;vertical-align:middle}
canvas.cv{width:100%;height:170px;display:block}
canvas.xy{width:100%;height:340px;display:block}
/* ---------- tablas ---------- */
.tw{overflow-x:auto;border:1px solid var(--bd);border-radius:12px}
table{border-collapse:collapse;width:100%;font-size:13px;min-width:720px}
th,td{padding:8px 10px;text-align:right;white-space:nowrap}
th{color:var(--mu);font-size:11px;text-transform:uppercase;letter-spacing:.8px;background:var(--s1);position:sticky;top:0}
tbody tr:nth-child(odd){background:rgba(255,255,255,.02)}
td:first-child,th:first-child{text-align:left}
.empty{color:var(--mu);text-align:center;padding:26px}
.bar{height:10px;border-radius:6px;background:var(--s3);overflow:hidden}
.bar i{display:block;height:100%;width:0;background:linear-gradient(90deg,var(--ac),var(--bl));transition:width .3s}
/* ---------- celdas ---------- */
.cell{background:var(--s1);border:1px solid var(--bd);border-radius:14px;padding:14px}
.cell .nm{display:flex;align-items:center;gap:8px;font-weight:700}
.cell .nm i{width:9px;height:9px;border-radius:50%;background:var(--er)}
.cell .nm i.ok{background:var(--ok)}
.cell .rd{font-size:30px;font-weight:800;margin:8px 0 2px}
.cell .rd small{font-size:12px;color:var(--mu);font-weight:600}
.cell .fc{color:var(--mu);font-size:12px;margin-bottom:10px}
.cell .row .in{flex:1}
/* ---------- avisos ---------- */
#toasts{position:fixed;left:0;right:0;bottom:16px;display:flex;flex-direction:column;align-items:center;gap:8px;z-index:50;pointer-events:none;padding:0 12px}
.toast{background:#0e1620;border:1px solid var(--bd);border-left:4px solid var(--ac);padding:10px 14px;border-radius:10px;box-shadow:0 8px 30px rgba(0,0,0,.5);max-width:560px;animation:in .2s}
.toast.warn{border-left-color:var(--wa)}.toast.err{border-left-color:var(--er)}.toast.ok{border-left-color:var(--ok)}
@keyframes in{from{transform:translateY(10px);opacity:0}}
#banner{display:none;background:rgba(239,68,68,.15);border:1px solid var(--er);color:#ffc9c9;padding:10px 14px;border-radius:12px;margin-bottom:14px}
#banner.show{display:block}
#alarm{display:none;background:rgba(245,158,11,.14);border:1px solid var(--wa);color:#ffe2b0;padding:10px 14px;border-radius:12px;margin-bottom:14px;font-weight:600}
#alarm.show{display:block}
#tip{position:fixed;z-index:60;background:#0e1620;border:1px solid var(--bd);border-radius:8px;padding:6px 9px;font-size:12px;pointer-events:none;display:none;white-space:nowrap}
details.lg2{margin-top:6px}
details.lg2 summary{cursor:pointer;color:var(--mu)}
#log{max-height:200px;overflow:auto;font-size:12px;color:var(--mu);margin-top:8px}
.kbd{display:inline-block;border:1px solid var(--bd);border-bottom-width:2px;border-radius:5px;padding:0 6px;font-size:11px;color:var(--tx);background:var(--s2)}
</style>
</head>
<body>
<div class="top"><div class="in">
  <div class="brand">
    <div class="logo"><svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><circle cx="12" cy="12" r="2"/><path d="M12 10c0-4 1-7 3-7s2 3-1 6M14 12c4 0 7 1 7 3s-3 2-6-1M12 14c0 4-1 7-3 7s-2-3 1-6M10 12c-4 0-7-1-7-3s3-2 6 1"/></svg></div>
    <div><b>Banco de pruebas</b><small>Caracterización de motores brushless</small></div>
  </div>
  <div class="chips">
    <span class="chip" id="chConn"><i></i><span>Conectando…</span></span>
    <span class="chip" id="chArm"><i></i><span>Desarmado</span></span>
    <span class="chip" id="chIna"><i></i><span>ADC</span></span>
    <span class="chip" id="chRec"><i></i><span>Sin grabar</span></span>
    <span class="chip" id="chSw" style="display:none"><i></i><span>Barrido</span></span>
  </div>
  <button class="estop" id="estopTop" title="Espacio o Esc">PARO</button>
</div>
<div class="tabs" id="tabs">
  <button class="tab-b on" data-t="panel">Panel</button>
  <button class="tab-b" data-t="barrido">Barrido automático</button>
  <button class="tab-b" data-t="calib">Calibración y ajustes</button>
  <button class="tab-b" data-t="arch">Archivos</button>
</div></div>

<div class="wrap">
<div style="height:14px"></div>
<div id="banner">Sin conexión con la placa. Revisa que estés conectado a la red WiFi del banco. Si el motor estaba girando, se detiene solo en 3 segundos.</div>
<div id="alarm"></div>

<!-- ================= PANEL ================= -->
<section class="tab on" id="tab-panel">
  <div class="card">
    <h2>Motor y control</h2>
    <div class="ctl">
      <div>
        <div class="thr-big"><b id="thrBig">0</b><span>% throttle &nbsp;·&nbsp; real <b id="thrReal" style="font-size:inherit;color:var(--tx)">0</b> %</span></div>
        <input type="range" id="thr" min="0" max="50" step="1" value="0" disabled>
        <div class="ticks" id="ticks"></div>
        <div class="pre" id="presets"></div>
        <div class="row" style="margin-top:10px">
          <button class="btn" id="dn1" disabled>− 1 %</button>
          <button class="btn" id="up1" disabled>+ 1 %</button>
          <span class="hint">Teclado: <span class="kbd">↑</span> <span class="kbd">↓</span> ±1 · <span class="kbd">Re Pág</span> <span class="kbd">Av Pág</span> ±5 · <span class="kbd">Espacio</span> paro</span>
        </div>
      </div>
      <div class="armbox">
        <button class="btn arm" id="btnArm">Armar motor</button>
        <button class="btn dng" id="btnStop2">PARO</button>
        <div class="hint" id="armHint">El control está bloqueado hasta que armes el motor. Hazlo solo con la hélice protegida y la zona despejada.</div>
      </div>
    </div>
  </div>

  <div class="grid g3">
    <div class="card gauge" id="gRpm"></div>
    <div class="card gauge" id="gEmp"></div>
    <div class="card gauge" id="gTq"></div>
  </div>

  <div class="grid g6" id="tiles" style="margin-bottom:14px"></div>
  <div class="grid g6" style="margin-bottom:14px">
    <div class="tile"><div class="l">Temperatura</div><div class="v"><span id="aT">–</span><small>°C</small></div></div>
    <div class="tile"><div class="l">Humedad</div><div class="v"><span id="aH">–</span><small>%</small></div></div>
    <div class="tile"><div class="l">Presión</div><div class="v"><span id="aP">–</span><small>hPa</small></div></div>
    <div class="tile"><div class="l">Densidad</div><div class="v"><span id="aR">–</span><small>kg/m³</small></div></div>
    <div class="tile"><div class="l">Empuje normalizado</div><div class="v"><span id="aE">–</span><small>N</small></div></div>
  </div>
  <div class="hint" id="avisoLim" style="margin-bottom:14px;display:none"></div>
  <div class="hint" id="diagAdc" style="margin-bottom:14px"></div>

  <div class="card">
    <h2>Gráficas en tiempo real
      <span class="sp">
        <select class="in" id="win" style="width:auto;padding:4px 8px"><option value="30">30 s</option><option value="60" selected>60 s</option><option value="120">120 s</option><option value="180">180 s</option></select>
        <button class="btn sm" id="btnPause">Pausar</button>
        <button class="btn sm" id="btnClr">Limpiar</button>
        <button class="btn sm" id="btnExpBuf">Exportar CSV</button>
      </span>
    </h2>
    <div class="grid g2" id="charts"></div>
  </div>

  <div class="card">
    <h2>Grabación en la memoria de la placa</h2>
    <div class="row">
      <button class="btn pri" id="btnRec">Iniciar grabación</button>
      <button class="btn" id="btnTare">Tarar celdas</button>
      <button class="btn" id="btnPeaks">Reiniciar máximos</button>
      <span class="hint" id="recInfo">0 muestras</span>
    </div>
    <div class="hint" style="margin-top:8px">Se guarda en la placa a 20 muestras por segundo, aunque se cierre la página. Descárgala desde la pestaña Archivos. Para tarar, el motor debe estar detenido.</div>
  </div>
  </div>
</section>

<!-- ================= BARRIDO ================= -->
<section class="tab" id="tab-barrido">
  <div class="card">
    <h2>Datos del ensayo</h2>
    <div class="form">
      <label class="f">Motor<input class="in" id="mMotor" placeholder="p. ej. 2207 1900KV"></label>
      <label class="f">Hélice<input class="in" id="mProp" placeholder="p. ej. 5045 tripala"></label>
      <label class="f">Batería / fuente<input class="in" id="mBat" placeholder="p. ej. 4S LiPo"></label>
    </div>
    <div class="hint" style="margin-top:8px">Estos datos se agregan a los archivos que exportes desde esta página.</div>
  </div>

  <div class="card">
    <h2>Barrido de throttle (curva característica)</h2>
    <div class="form">
      <label class="f">Desde (%)<input class="in" type="number" id="swFrom" value="10" min="0" max="100" step="1"></label>
      <label class="f">Hasta (%)<input class="in" type="number" id="swTo" value="50" min="0" max="100" step="1"></label>
      <label class="f">Paso (%)<input class="in" type="number" id="swStep" value="5" min="1" max="50" step="1"></label>
      <label class="f">Tiempo por escalón (s)<input class="in" type="number" id="swDwell" value="6" min="4" max="60" step="1"></label>
    </div>
    <div class="row" style="margin-top:12px">
      <label class="sw"><input type="checkbox" id="swRec" checked> Grabar también la telemetría completa</label>
    </div>
    <div class="row" style="margin-top:12px">
      <button class="btn pri" id="btnSw">Iniciar barrido</button>
      <button class="btn dng" id="btnSwStop" disabled>Detener barrido</button>
      <span class="hint" id="swEst"></span>
    </div>
    <div style="margin-top:14px">
      <div class="bar"><i id="swBar"></i></div>
      <div class="hint" id="swTxt" style="margin-top:6px">Sin barrido en curso. Requiere el motor armado.</div>
    </div>
    <div class="hint" style="margin-top:8px">En cada escalón se espera a que el motor se estabilice (primera mitad del tiempo) y se promedian las lecturas de la segunda mitad. Si se pierde la conexión, se supera la corriente máxima o pulsas PARO, el barrido se aborta y los puntos medidos se conservan.</div>
  </div>

  <div class="card">
    <h2>Curva característica
      <span class="sp">
        <select class="in" id="xyY" style="width:auto;padding:4px 8px"></select>
        <span class="hint">vs</span>
        <select class="in" id="xyX" style="width:auto;padding:4px 8px"></select>
      </span>
    </h2>
    <canvas class="xy" id="xyCv"></canvas>
  </div>

  <div class="card">
    <h2>Resultados
      <span class="sp"><button class="btn sm" id="btnResCsv">Exportar CSV</button></span>
    </h2>
    <div class="tw"><table id="tbl"><thead><tr>
      <th>Throttle %</th><th>RPM</th><th>V</th><th>I (A)</th><th>P eléc (W)</th><th>Empuje (N)</th><th>Empuje (gf)</th><th>Torque (N·m)</th><th>P mec (W)</th><th>Efic. (%)</th><th>gf/W</th>
    </tr></thead><tbody id="tbody"></tbody></table></div>
  </div>
</section>

<!-- ================= CALIBRACIÓN ================= -->
<section class="tab" id="tab-calib">
  <div class="card">
    <h2>Celdas de carga
      <span class="sp"><button class="btn sm" id="btnTare2">Tarar todas</button></span>
    </h2>
    <div class="grid g3" id="cells"></div>
    <div class="hint" style="margin-top:10px"><b>Cómo calibrar:</b> con el motor detenido y sin carga, presiona Tarar. Luego coloca una masa conocida (por ejemplo 500 g = 0.500 kg), escribe su valor en kg y presiona Calibrar. Para las celdas de torque, cuelga la masa de cada una por separado. La calibración queda guardada en la placa.</div>
  </div>

  <div class="card">
    <h2>Ajustes del banco</h2>
    <div class="form">
      <label class="f">Brazo de torque (cm)<input class="in" type="number" id="cBrazo" step="0.01" min="0.1" max="200"></label>
      <label class="f">Pulsos por vuelta (RPM)<input class="in" type="number" id="cPpr" step="1" min="1" max="64"></label>
      <label class="f">Ajuste de voltaje (k)<input class="in" type="number" id="cKv" step="0.001" min="0.5" max="1.5"></label>
      <label class="f">Ajuste de corriente (k)<input class="in" type="number" id="cKi" step="0.001" min="0.5" max="1.5"></label>
      <label class="f">Corriente máxima (A)<input class="in" type="number" id="cImax" step="0.5" min="0" max="200"></label>
      <label class="f">Voltaje mínimo (V)<input class="in" type="number" id="cVmin" step="0.1" min="0" max="40"></label>
    </div>
    <div class="row" style="margin-top:12px">
      <label class="sw"><input type="checkbox" id="cInv"> Invertir el signo del torque</label>
      <label class="sw"><input type="checkbox" id="cSinI"> Sin sensor de corriente (solo pruebas sin hélice: no hay límite de sobrecorriente)</label>
    </div>
    <div class="row" style="margin-top:12px">
      <button class="btn pri" id="btnCfg">Guardar ajustes</button>
    </div>
    <div class="hint" style="margin-top:8px">Torque = (Torque A − Torque B) × g × brazo. El brazo es la distancia del eje del motor a cada celda de torque. Si la corriente supera el máximo, o el voltaje baja del mínimo, la placa detiene el motor y lo desarma (0 desactiva el límite).</div>
  </div>
  <div class="card">
    <h2>ESC: revisión del PWM y calibración del rango</h2>
    <div class="hint" id="pwmInfo">Pulso enviado: – · medido en el pin: –</div>
    <div class="hint" style="margin-top:8px"><b>Calibración (sin hélice):</b> 1) Desconecta la batería del ESC. 2) Presiona «Pulso máximo» y conecta la batería: el ESC hace tonos de máximo. 3) Presiona «Pulso mínimo»: el ESC confirma con tonos. 4) Presiona «Terminar». Si la página se cierra, la calibración se cancela sola.</div>
    <div class="row" style="margin-top:12px">
      <button class="btn" id="btnEscMax">1 · Pulso máximo</button>
      <button class="btn" id="btnEscMin">2 · Pulso mínimo</button>
      <button class="btn pri" id="btnEscFin">3 · Terminar</button>
    </div>
</section>

<!-- ================= ARCHIVOS ================= -->
<section class="tab" id="tab-arch">
  <div class="card">
    <h2>Archivos en la placa</h2>
    <div class="tw"><table style="min-width:520px"><thead><tr><th>Archivo</th><th>Contenido</th><th>Tamaño</th><th></th></tr></thead><tbody id="files"></tbody></table></div>
    <div class="hint" style="margin-top:8px" id="fsInfo"></div>
  </div>
  <div class="card">
    <h2>Registro de eventos</h2>
    <div id="log" style="margin:0;max-height:300px">Sin eventos todavía.</div>
  </div>
</section>
</div>

<div id="toasts"></div>
<div id="tip"></div>

<script>
(() => {
'use strict';
const $ = id => document.getElementById(id);
const G = 9.80665;
const f = (v, d = 1) => (v == null || isNaN(v)) ? '–' : Number(v).toFixed(d);
const clamp = (v, a, b) => Math.min(b, Math.max(a, v));
const C = {ac:'#2dd4bf', bl:'#60a5fa', vi:'#a78bfa', wa:'#f59e0b', ro:'#fb7185', ok:'#22c55e', mu:'#8798ad'};

const S = {
  armado:false, thrMax:50, thrCmd:0, conectado:false, fallos:0, polling:false,
  pausa:false, pausaT:0, win:60, hist:[], peaks:{},
  sw:false, swPrev:false, lastRes:0, pts:[], cfg:null, cfgListo:false,
  gmax:{rpm:5000, emp:10, tq:0.5}, mon:null, drag:false, avisoUlt:''
};

/* ---------------- utilidades ---------------- */
async function api(url, ms = 2500) {
  const ac = new AbortController(), t = setTimeout(() => ac.abort(), ms);
  try {
    const r = await fetch(url, {signal: ac.signal, cache: 'no-store'});
    if (!r.ok) throw new Error('HTTP ' + r.status);
    return await r.json();
  } finally { clearTimeout(t); }
}
const logEl = $('log'); let logN = 0;
function log(msg) {
  if (!logN) logEl.innerHTML = '';
  logN++;
  const d = document.createElement('div');
  d.textContent = '[' + new Date().toLocaleTimeString() + '] ' + msg;
  logEl.prepend(d);
}
function toast(msg, kind = '') {
  log(msg);
  const t = document.createElement('div');
  t.className = 'toast ' + kind; t.textContent = msg;
  $('toasts').appendChild(t);
  setTimeout(() => t.remove(), 4200);
  while ($('toasts').children.length > 4) $('toasts').firstChild.remove();
}
async function cmd(q) {
  try {
    const d = await api('/cmd?' + q);
    if (d.mensaje) toast(d.mensaje, d.ok ? 'ok' : 'warn');
    return d;
  } catch (e) { toast('Sin respuesta de la placa.', 'err'); return {ok:false}; }
}
function niceCeil(v) {
  if (v <= 0) return 1;
  const m = Math.pow(10, Math.floor(Math.log10(v))), n = v / m;
  return (n <= 1 ? 1 : n <= 2 ? 2 : n <= 2.5 ? 2.5 : n <= 5 ? 5 : 10) * m;
}
function niceAxis(lo, hi, n = 4) {
  let span = hi - lo;
  if (!(span > 0)) { span = Math.abs(hi) || 1; hi = lo + span; }
  const s0 = span / n, mag = Math.pow(10, Math.floor(Math.log10(s0))), nn = s0 / mag;
  const step = (nn < 1.5 ? 1 : nn < 3 ? 2 : nn < 7 ? 5 : 10) * mag;
  const a = Math.floor(lo / step + 1e-9) * step, b = Math.ceil(hi / step - 1e-9) * step, t = [];
  for (let v = a; v <= b + step * 0.001; v += step) t.push(+v.toFixed(10));
  return {a, b, t, dec: clamp(-Math.floor(Math.log10(step) + 1e-9), 0, 4)};
}
function motorTag() {
  const s = [$('mMotor').value, $('mProp').value].map(x => x.trim().replace(/[^\w.\-]+/g, '_')).filter(Boolean).join('_');
  return s || 'banco';
}
function descargar(nombre, texto) {
  const a = document.createElement('a');
  a.href = URL.createObjectURL(new Blob([texto], {type:'text/csv;charset=utf-8'}));
  a.download = nombre; document.body.appendChild(a); a.click();
  setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 500);
}
const q = s => '"' + String(s).replace(/"/g, '""') + '"';
const fecha = () => new Date().toISOString().slice(0, 16).replace(/[:T]/g, '-');

/* ---------------- pestañas ---------------- */
$('tabs').addEventListener('click', e => {
  const b = e.target.closest('.tab-b'); if (!b) return;
  document.querySelectorAll('.tab-b').forEach(x => x.classList.toggle('on', x === b));
  document.querySelectorAll('.tab').forEach(x => x.classList.toggle('on', x.id === 'tab-' + b.dataset.t));
  if (b.dataset.t === 'barrido') { drawXY(); loadRes(); }
  if (b.dataset.t === 'arch' || b.dataset.t === 'calib') loadEstado();
  redrawAll();
});

/* ---------------- indicadores (arcos) ---------------- */
const ARC = Math.PI * 80;
function mkGauge(id, label, unit, color, key) {
  $(id).innerHTML =
    '<svg viewBox="0 0 200 124"><path class="g-bg" d="M20 100A80 80 0 0 1 180 100"/>' +
    '<path class="g-fg" id="' + id + 'A" stroke="' + color + '" d="M20 100A80 80 0 0 1 180 100" stroke-dasharray="' + ARC + '" stroke-dashoffset="' + ARC + '"/>' +
    '<text x="20" y="118" text-anchor="middle" fill="#8798ad" font-size="10">0</text><text id="' + id + 'M" x="180" y="118" text-anchor="middle" fill="#8798ad" font-size="10"></text></svg>' +
    '<div class="val"><span id="' + id + 'V">0</span><span class="unit">' + unit + '</span></div>' +
    '<div class="lbl">' + label + '</div><div class="sub" id="' + id + 'S"></div>';
}
function setGauge(id, v, max, dec) {
  $(id + 'A').style.strokeDashoffset = ARC * (1 - clamp(v / max, 0, 1));
  $(id + 'V').textContent = f(v, dec);
  $(id + 'M').textContent = f(max, max < 10 ? 1 : 0);
}
mkGauge('gRpm', 'Velocidad', 'RPM', C.wa);
mkGauge('gEmp', 'Empuje', 'N', C.ac);
mkGauge('gTq', 'Torque', 'N·m', C.vi);

/* ---------------- tarjetas pequeñas ---------------- */
const TILES = [
  {k:'v',  l:'Voltaje',           u:'V',    d:2, c:C.bl},
  {k:'i',  l:'Corriente',         u:'A',    d:2, c:C.ro},
  {k:'pe', l:'Potencia eléctrica',u:'W',    d:1, c:C.bl},
  {k:'pm', l:'Potencia mecánica', u:'W',    d:1, c:C.vi},
  {k:'ef', l:'Eficiencia',        u:'%',    d:1, c:C.ok},
  {k:'gw', l:'Empuje específico', u:'gf/W', d:2, c:C.ac}
];
$('tiles').innerHTML = TILES.map(t =>
  '<div class="tile"><div class="l">' + t.l + '</div><div class="v" id="t_' + t.k + '">–<small>' + t.u + '</small></div><div class="m" id="m_' + t.k + '">máx –</div></div>').join('');

/* ---------------- gráficas temporales ---------------- */
class Chart {
  constructor(cv, series, o) {
    this.cv = cv; this.s = series; this.o = Object.assign({dec:1, zero:true}, o);
    this.ctx = cv.getContext('2d');
    new ResizeObserver(() => this.draw()).observe(cv.parentElement);
  }
  fit() {
    const r = this.cv.getBoundingClientRect(), d = window.devicePixelRatio || 1;
    const w = Math.max(10, Math.round(r.width * d)), h = Math.max(10, Math.round(r.height * d));
    if (this.cv.width !== w || this.cv.height !== h) { this.cv.width = w; this.cv.height = h; }
    this.ctx.setTransform(d, 0, 0, d, 0, 0);
    return {w:r.width, h:r.height};
  }
  draw() {
    const {w, h} = this.fit(), c = this.ctx;
    c.clearRect(0, 0, w, h);
    const L = 46, R = 10, T = 8, B = 20, pw = w - L - R, ph = h - T - B;
    const hist = S.hist, last = hist.length ? hist[hist.length - 1].t : 0;
    const tEnd = S.pausa ? S.pausaT : last, t0 = tEnd - S.win;
    let lo = Infinity, hi = -Infinity;
    const data = this.s.map(s => {
      const arr = [];
      for (let i = hist.length - 1; i >= 0; i--) {
        const p = hist[i]; if (p.t > tEnd) continue; if (p.t < t0) break;
        if (p[s.k] != null) arr.push([p.t, p[s.k]]);
      }
      arr.reverse();
      arr.forEach(p => { if (p[1] < lo) lo = p[1]; if (p[1] > hi) hi = p[1]; });
      return arr;
    });
    if (!isFinite(lo)) { lo = 0; hi = 1; }
    if (this.o.zero) lo = Math.min(0, lo);
    if (hi - lo < 1e-9) hi = lo + 1;
    const ax = niceAxis(lo, this.o.zero ? hi * 1.05 : hi + (hi - lo) * 0.1, 4);
    const X = t => L + (t - t0) / S.win * pw, Y = v => T + ph - (v - ax.a) / (ax.b - ax.a) * ph;
    c.font = '11px system-ui,sans-serif'; c.textBaseline = 'middle'; c.lineWidth = 1;
    ax.t.forEach(v => {
      const y = Math.round(Y(v)) + .5;
      c.strokeStyle = 'rgba(135,152,173,.16)'; c.beginPath(); c.moveTo(L, y); c.lineTo(w - R, y); c.stroke();
      c.fillStyle = C.mu; c.textAlign = 'right'; c.fillText(v.toFixed(ax.dec), L - 6, y);
    });
    c.textAlign = 'center'; c.textBaseline = 'alphabetic';
    for (let i = 0; i <= 4; i++) {
      const x = L + pw * i / 4, s = Math.round(S.win * (4 - i) / 4);
      c.fillStyle = C.mu; c.textAlign = i === 0 ? 'left' : i === 4 ? 'right' : 'center'; c.fillText(s ? '−' + s + ' s' : 'ahora', i === 0 ? L : i === 4 ? w - R : x, h - 5);
    }
    c.save(); c.beginPath(); c.rect(L, T - 2, pw, ph + 4); c.clip();
    data.forEach((arr, i) => {
      if (arr.length < 2) return;
      const col = this.s[i].c;
      c.beginPath();
      arr.forEach((p, j) => j ? c.lineTo(X(p[0]), Y(p[1])) : c.moveTo(X(p[0]), Y(p[1])));
      if (i === 0) {
        const g = c.createLinearGradient(0, T, 0, T + ph);
        g.addColorStop(0, col + '55'); g.addColorStop(1, col + '00');
        c.lineTo(X(arr[arr.length - 1][0]), Y(Math.max(ax.a, 0))); c.lineTo(X(arr[0][0]), Y(Math.max(ax.a, 0))); c.closePath();
        c.fillStyle = g; c.fill();
        c.beginPath(); arr.forEach((p, j) => j ? c.lineTo(X(p[0]), Y(p[1])) : c.moveTo(X(p[0]), Y(p[1])));
      }
      c.strokeStyle = col; c.lineWidth = 2; c.lineJoin = 'round'; c.stroke();
    });
    c.restore();
  }
}
const CH = [
  {id:'cEmp', t:'Empuje',     u:'N',   s:[{k:'emp', c:C.ac, l:'Empuje'}], d:2},
  {id:'cTq',  t:'Torque',     u:'N·m', s:[{k:'tq',  c:C.vi, l:'Torque'}], d:3},
  {id:'cRpm', t:'Velocidad',  u:'RPM', s:[{k:'rpm', c:C.wa, l:'RPM'}], d:0},
  {id:'cV',   t:'Voltaje',    u:'V',   s:[{k:'v',   c:C.bl, l:'Voltaje'}], d:2, libre:true},
  {id:'cI',   t:'Corriente',  u:'A',   s:[{k:'i',   c:C.ro, l:'Corriente'}], d:2},
  {id:'cP',   t:'Potencia',   u:'W',   s:[{k:'pe', c:C.bl, l:'Eléctrica'}, {k:'pm', c:C.vi, l:'Mecánica'}], d:1},
  {id:'cEf',  t:'Eficiencia', u:'%',   s:[{k:'ef',  c:C.ok, l:'Eficiencia'}], d:1},
  {id:'cT',   t:'Temperatura', u:'°C',  s:[{k:'temp', c:C.wa, l:'Temperatura'}], d:1, libre:true},
  {id:'cH',   t:'Humedad',     u:'%',   s:[{k:'hum',  c:C.bl, l:'Humedad'}], d:0, libre:true},
  {id:'cPa',  t:'Presión',     u:'hPa', s:[{k:'pres', c:C.ac, l:'Presión'}], d:1, libre:true}
];
$('charts').innerHTML = CH.map(c =>
  '<div class="ch"><div class="hd"><b>' + c.t + '</b>' +
  (c.s.length > 1 ? '<span class="lg">' + c.s.map(s => '<span><i style="background:' + s.c + '"></i>' + s.l + '</span>').join('') + '</span>' : '') +
  '<span class="now" id="n_' + c.id + '">–</span></div><canvas class="cv" id="' + c.id + '"></canvas></div>').join('');
CH.forEach(c => { c.chart = new Chart($(c.id), c.s, {dec:c.d, zero:!c.libre}); });

function redrawAll() { CH.forEach(c => c.chart.draw()); }
$('win').onchange = e => { S.win = +e.target.value; redrawAll(); };
$('btnPause').onclick = () => {
  S.pausa = !S.pausa;
  if (S.pausa) S.pausaT = S.hist.length ? S.hist[S.hist.length - 1].t : 0;
  $('btnPause').textContent = S.pausa ? 'Reanudar' : 'Pausar';
  redrawAll();
};
$('btnClr').onclick = () => { S.hist.length = 0; redrawAll(); };
$('btnExpBuf').onclick = () => {
  if (!S.hist.length) { toast('No hay datos en las gráficas.', 'warn'); return; }
  const t0 = S.hist[0].t;
  const rows = ['tiempo_s,empuje_N,torque_Nm,rpm,V,I_A,P_elec_W,P_mec_W,eficiencia_pct,empuje_gf_por_W,temp_C,humedad_pct,presion_hPa'];
  S.hist.forEach(p => rows.push([(p.t - t0).toFixed(2), p.emp.toFixed(3), p.tq.toFixed(4), p.rpm.toFixed(0), p.v.toFixed(2), p.i.toFixed(2), p.pe.toFixed(1), p.pm.toFixed(1), p.ef.toFixed(1), p.gw.toFixed(2), p.temp == null ? '' : p.temp.toFixed(1), p.hum == null ? '' : p.hum.toFixed(1), p.pres == null ? '' : p.pres.toFixed(1)].join(',')));
  descargar(motorTag() + '_grafica_' + fecha() + '.csv', rows.join('\n') + '\n');
};

/* ---------------- control de throttle ---------------- */
const thr = $('thr');
function paintSlider() {
  thr.style.setProperty('--p', (thr.max > 0 ? thr.value / thr.max * 100 : 0) + '%');
  $('thrBig').textContent = thr.value;
}
let pend = null, busy = false, lastSend = 0;
function thrMove(v) {
  thr.value = v; paintSlider(); pend = +v; thrSend();
}
function thrSend() {
  if (busy || pend === null) return;
  const wait = 100 - (Date.now() - lastSend);
  if (wait > 0) { setTimeout(thrSend, wait); return; }
  const v = pend; pend = null; busy = true; lastSend = Date.now();
  api('/cmd?op=thr&val=' + v).then(d => { if (d && d.ok === false && d.mensaje) toast(d.mensaje, 'warn'); })
    .catch(() => log('Sin respuesta al enviar el throttle.'))
    .finally(() => { busy = false; thrSend(); });
}
thr.addEventListener('input', () => thrMove(thr.value));
thr.addEventListener('pointerdown', () => S.drag = true);
addEventListener('pointerup', () => setTimeout(() => S.drag = false, 400));
const step = d => { if (!thr.disabled) thrMove(clamp(+thr.value + d, 0, +thr.max)); };
$('dn1').onclick = () => step(-1);
$('up1').onclick = () => step(1);
function paro() {
  pend = null; thr.value = 0; paintSlider();
  api('/cmd?op=estop').then(d => toast(d.mensaje || 'PARO', 'warn')).catch(() => toast('PARO enviado sin respuesta: revisa la conexión.', 'err'));
}
$('estopTop').onclick = paro; $('btnStop2').onclick = paro;
$('btnArm').onclick = async () => {
  if (S.armado) { await cmd('op=disarm'); } else { thr.value = 0; paintSlider(); await cmd('op=arm'); }
};
addEventListener('keydown', e => {
  const tg = e.target, txt = tg.matches && tg.matches('input:not([type=range]):not([type=checkbox]),textarea,select');
  if (e.key === 'Escape') { paro(); return; }
  if (e.code === 'Space' && !txt) { e.preventDefault(); paro(); return; }
  if (txt || tg === thr || !$('tab-panel').classList.contains('on')) return;
  const m = {ArrowUp:1, ArrowRight:1, ArrowDown:-1, ArrowLeft:-1, PageUp:5, PageDown:-5}[e.key];
  if (m) { e.preventDefault(); step(m); }
});

/* ---------------- grabación y archivos ---------------- */
$('btnRec').onclick = async () => {
  const on = S.mon && S.mon.streaming;
  await cmd('op=' + (on ? 'stop' : 'start'));
};
$('btnTare').onclick = () => cmd('op=tarar');
$('btnTare2').onclick = () => cmd('op=tarar');
$('btnPeaks').onclick = () => { S.peaks = {}; toast('Máximos reiniciados.'); };

/* ---------------- datos en vivo ---------------- */
function setChip(id, cls, txt) {
  const e = $(id); e.className = 'chip ' + cls; e.lastChild.textContent = txt;
}
function setConn(ok) {
  if (ok === S.conectado) return;
  S.conectado = ok;
  setChip('chConn', ok ? 'ok' : 'bad', ok ? 'Conectado' : 'Sin conexión');
  $('banner').classList.toggle('show', !ok);
  if (!ok) { log('Se perdió la conexión con la placa.'); }
  else { log('Conexión establecida.'); loadEstado(); }
}
function onData(d) {
  // lectura de V/I inválida: no mostrar el último valor como si fuera vigente
  if (!d.v_ok) d.v = null;
  if (!d.i_ok) ['i', 'pe', 'ef', 'gw'].forEach(k => { d[k] = null; });
  $('diagAdc').textContent = 'Diagnóstico ADC: pin voltaje ' + f(d.mv_v, 0) + ' mV (≈2100 con 4S lleno) · pin ACS758 ' + f(d.mv_i, 0) + ' mV (≈1650 en reposo) · cero aprendido ' + (d.cero_i ? f(d.cero_i, 0) + ' mV' : 'ninguno');
  $('pwmInfo').textContent = 'Pulso enviado: ' + f(d.esc_us, 0) + ' µs · medido en el pin: ' + (d.pwm_per ? f(d.pwm_alto, 0) + ' µs cada ' + f(d.pwm_per / 1000, 1) + ' ms' : 'sin medición') + (d.esc_cal ? ' · CALIBRANDO ESC (paso ' + d.esc_cal + ')' : '');
  S.mon = d; S.thrMax = d.thr_max || S.thrMax;
  const now = performance.now() / 1000;
  S.hist.push({t:now, emp:d.empuje, tq:d.torque, rpm:d.rpm, v:d.v, i:d.i, pe:d.pe, pm:d.pm, ef:d.ef, gw:d.gw,
    temp:d.amb ? d.temp : null, hum:d.amb ? d.hum : null, pres:d.amb ? d.pres / 100 : null});
  if (S.hist.length > 1200) S.hist.splice(0, S.hist.length - 1200);
  const pk = (k, v) => { if (!(k in S.peaks) || v > S.peaks[k]) S.peaks[k] = v; };
  ['empuje','torque','rpm','v','i','pe','pm','ef','gw'].forEach(k => pk(k, d[k]));

  // indicadores
  const nm = (v, def) => Math.max(def, niceCeil((v || 0) * 1.1));
  S.gmax.rpm = nm(S.peaks.rpm, 5000); S.gmax.emp = nm(S.peaks.empuje, 10); S.gmax.tq = nm(S.peaks.torque, 0.5);
  setGauge('gRpm', d.rpm, S.gmax.rpm, 0);
  setGauge('gEmp', Math.max(0, d.empuje), S.gmax.emp, 2);
  setGauge('gTq', Math.max(0, d.torque), S.gmax.tq, 3);
  $('gEmpS').textContent = f(d.empuje / G * 1000, 0) + ' gf';
  $('gRpmS').textContent = d.thr > 0 ? 'throttle real ' + f(d.thr, 0) + ' %' : 'motor detenido';
  $('gTqS').textContent = d.torque < -0.002 ? 'negativo: invierte el signo en Ajustes' : '';
  TILES.forEach(t => {
    $('t_' + t.k).innerHTML = f(d[t.k], t.d) + '<small>' + t.u + '</small>';
    $('m_' + t.k).textContent = 'máx ' + f(S.peaks[t.k], t.d);
  });
  const ult = S.hist[S.hist.length - 1];
  CH.forEach(c => { $('n_' + c.id).textContent = f(ult[c.s[0].k], c.d) + ' ' + c.u; });
  redrawAll();

  // estado
  S.armado = !!d.armado; S.sw = !!d.sw;
  setChip('chArm', S.armado ? 'warn' : '', S.armado ? 'ARMADO' : 'Desarmado');
  [['aT', d.temp, 1], ['aH', d.hum, 0], ['aP', d.pres / 100, 1], ['aR', d.rho, 3], ['aE', d.emp_norm, 2]].forEach(a => { $(a[0]).textContent = d.amb ? f(a[1], a[2]) : '–'; });
  const lim = S.est ? [d.sin_i ? 'SIN SENSOR DE CORRIENTE: no hay límite de sobrecorriente, úsalo solo sin hélice' : (!S.est.imax && 'corriente máxima'), !S.est.vmin && 'voltaje mínimo'].filter(Boolean) : [];
  $('avisoLim').style.display = lim.length ? '' : 'none';
  $('avisoLim').textContent = lim.length ? 'Sin límite configurado: ' + lim.join(' y ') + '. Ajústalo antes de armar.' : '';
  setChip('chIna', d.adc ? (d.sin_i ? 'warn' : 'ok') : 'bad', d.adc ? (d.sin_i ? 'V OK · sin sensor de I' : 'V/I OK') : (d.v_ok ? 'Revisa corriente' : (d.i_ok ? 'Revisa voltaje' : 'Revisa V/I')));
  setChip('chRec', d.streaming ? 'bad live' : '', d.streaming ? 'Grabando' : 'Sin grabar');
  $('chSw').style.display = S.sw ? '' : 'none';
  if (S.sw) setChip('chSw', 'warn live', 'Barrido ' + f(d.swPct, 0) + ' %');
  $('btnArm').textContent = S.armado ? 'Desarmar motor' : 'Armar motor';
  $('btnArm').classList.toggle('on', S.armado);
  $('btnArm').disabled = S.sw;
  const ctlOk = S.armado && !S.sw;
  thr.disabled = !ctlOk; $('dn1').disabled = !ctlOk; $('up1').disabled = !ctlOk;
  document.querySelectorAll('#presets .btn').forEach(b => b.disabled = !ctlOk);
  $('armHint').textContent = S.sw ? 'Barrido automático en curso: el control manual está bloqueado.' :
    S.armado ? 'Motor armado. Mueve la barra para cambiar el throttle; PARO lo desarma.' :
    'El control está bloqueado hasta que armes el motor. Hazlo solo con la hélice protegida y la zona despejada.';
  if (+thr.max !== S.thrMax) { thr.max = S.thrMax; buildTicks(); }
  if (!S.drag && pend === null && !busy) { thr.value = Math.round(d.thrCmd); paintSlider(); }
  $('thrReal').textContent = f(d.thr, 0);
  $('btnRec').textContent = d.streaming ? 'Detener grabación' : 'Iniciar grabación';
  $('btnRec').classList.toggle('pri', !d.streaming);
  $('recInfo').textContent = d.muestras + ' muestras' + (d.streaming ? ' · grabando' : '');

  // celdas (pestaña de calibración)
  [d.c1, d.c2, d.c3].forEach((v, i) => {
    const r = $('cr' + i); if (r) r.innerHTML = f(v, 3) + ' <small>kg</small>';
    const dot = $('cd' + i); if (dot) dot.className = [d.r1, d.r2, d.r3][i] ? 'ok' : '';
  });

  // avisos de la placa
  if (d.aviso && d.aviso !== S.avisoUlt) {
    S.avisoUlt = d.aviso;
    toast(d.aviso, /ERROR|FAILSAFE|SOBRE|BAJO|PARO/.test(d.aviso) ? 'err' : 'warn');
    const al = $('alarm'); al.textContent = d.aviso; al.classList.add('show');
    setTimeout(() => al.classList.remove('show'), 12000);
  }
  if (!d.aviso) S.avisoUlt = '';

  // barrido
  $('btnSw').disabled = S.sw;
  $('btnSwStop').disabled = !S.sw;
  $('swBar').style.width = (S.sw ? d.swPct : (S.swPrev ? 100 : 0)) + '%';
  if (S.sw) {
    $('swTxt').textContent = 'Escalón ' + d.swN + ' de ' + d.swTot + ' · throttle ' + f(d.swThr, 0) + ' % · ' + f(d.swPct, 0) + ' %';
    if (Date.now() - S.lastRes > 1200) loadRes();
  }
  if (S.swPrev && !S.sw) {
    loadRes();
    $('swTxt').textContent = 'Barrido terminado.';
    toast('Barrido terminado.', 'ok');
  }
  S.swPrev = S.sw;
}
async function poll() {
  if (S.polling) return;
  S.polling = true;
  try { const d = await api('/monitor', 1500); S.fallos = 0; setConn(true); onData(d); }
  catch (e) { if (++S.fallos >= 3) setConn(false); }
  finally { S.polling = false; }
}

/* ---------------- barrido ---------------- */
function buildTicks() {
  const m = +thr.max, n = m >= 40 ? 5 : 4;
  $('ticks').innerHTML = Array.from({length:n + 1}, (_, i) => '<span>' + Math.round(m * i / n) + '</span>').join('');
  const pr = [0, 10, 20, 30, 40, 50].filter(v => v <= m);
  $('presets').innerHTML = pr.map(v => '<button class="btn sm" data-v="' + v + '" disabled>' + v + ' %</button>').join('');
}
$('presets').addEventListener('click', e => { const b = e.target.closest('button'); if (b && !b.disabled) thrMove(+b.dataset.v); });

function swEstimate() {
  const a = +$('swFrom').value, b = +$('swTo').value, s = +$('swStep').value, t = +$('swDwell').value;
  if (!(s > 0) || b < a) { $('swEst').textContent = ''; return; }
  const n = Math.floor((b - a) / s + 1e-6) + 1;
  $('swEst').textContent = n + ' escalones · duración aprox. ' + Math.round(n * t) + ' s';
}
['swFrom','swTo','swStep','swDwell'].forEach(id => $(id).addEventListener('input', swEstimate));
$('btnSw').onclick = async () => {
  const a = +$('swFrom').value, b = +$('swTo').value, s = +$('swStep').value, t = +$('swDwell').value;
  if (!S.armado) { toast('Arma el motor en la pestaña Panel antes de iniciar el barrido.', 'warn'); return; }
  if (!(s >= 1) || b < a || a < 0) { toast('Revisa los valores: desde ≤ hasta y paso ≥ 1.', 'warn'); return; }
  if (b > S.thrMax) { toast('El máximo permitido es ' + S.thrMax + ' %.', 'warn'); return; }
  if (!(t >= 4)) { toast('El tiempo por escalón debe ser de 4 s o más.', 'warn'); return; }
  S.pts = []; renderRes();
  const r = await api('/barrido?op=start&from=' + a + '&to=' + b + '&step=' + s + '&dwell=' + t + '&rec=' + ($('swRec').checked ? 1 : 0)).catch(() => null);
  if (!r) { toast('Sin respuesta de la placa.', 'err'); return; }
  toast(r.mensaje, r.ok ? 'ok' : 'warn');
};
$('btnSwStop').onclick = async () => {
  const r = await api('/barrido?op=stop').catch(() => null);
  if (r) toast(r.mensaje, 'warn');
};
async function loadRes() {
  S.lastRes = Date.now();
  try { const d = await api('/resultados', 3000); S.pts = d.pts || []; renderRes(); drawXY(); } catch (e) {}
}
function renderRes() {
  const tb = $('tbody');
  if (!S.pts.length) { tb.innerHTML = '<tr><td colspan="11" class="empty">Todavía no hay resultados. Inicia un barrido para ver aquí cada punto medido.</td></tr>'; return; }
  tb.innerHTML = S.pts.map(p =>
    '<tr><td>' + f(p[0], 0) + '</td><td>' + f(p[1], 0) + '</td><td>' + f(p[2], 2) + '</td><td>' + f(p[3], 2) + '</td><td>' + f(p[4], 1) +
    '</td><td>' + f(p[5], 2) + '</td><td>' + f(p[5] / G * 1000, 0) + '</td><td>' + f(p[6], 4) + '</td><td>' + f(p[7], 1) + '</td><td>' + f(p[8], 1) + '</td><td>' + f(p[9], 2) + '</td></tr>').join('');
}
$('btnResCsv').onclick = () => {
  if (!S.pts.length) { toast('No hay resultados que exportar.', 'warn'); return; }
  const meta = [q($('mMotor').value), q($('mProp').value), q($('mBat').value)].join(',');
  const rows = ['motor,helice,bateria,throttle_pct,rpm,V,I_A,P_elec_W,empuje_N,empuje_gf,torque_Nm,P_mec_W,eficiencia_pct,empuje_gf_por_W'];
  S.pts.forEach(p => rows.push(meta + ',' + [p[0], p[1].toFixed(0), p[2].toFixed(2), p[3].toFixed(2), p[4].toFixed(1), p[5].toFixed(3), (p[5] / G * 1000).toFixed(0), p[6].toFixed(4), p[7].toFixed(1), p[8].toFixed(1), p[9].toFixed(2)].join(',')));
  descargar(motorTag() + '_barrido_' + fecha() + '.csv', rows.join('\n') + '\n');
};

/* ---------------- curva característica (XY) ---------------- */
const XV = [['Throttle (%)',0],['RPM',1],['Potencia eléctrica (W)',4],['Corriente (A)',3],['Empuje (N)',5]];
const YV = [['Empuje (N)',5,C.ac],['Torque (N·m)',6,C.vi],['RPM',1,C.wa],['Corriente (A)',3,C.ro],['Potencia eléctrica (W)',4,C.bl],['Potencia mecánica (W)',7,C.vi],['Eficiencia (%)',8,C.ok],['Empuje específico (gf/W)',9,C.ac]];
$('xyX').innerHTML = XV.map((x, i) => '<option value="' + i + '">' + x[0] + '</option>').join('');
$('xyY').innerHTML = YV.map((x, i) => '<option value="' + i + '">' + x[0] + '</option>').join('');
$('xyX').onchange = $('xyY').onchange = drawXY;
let xyPts = [];
function drawXY() {
  const cv = $('xyCv'), r = cv.getBoundingClientRect(), d = window.devicePixelRatio || 1;
  if (!r.width) return;
  cv.width = Math.round(r.width * d); cv.height = Math.round(r.height * d);
  const c = cv.getContext('2d'); c.setTransform(d, 0, 0, d, 0, 0);
  const w = r.width, h = r.height, L = 56, R = 16, T = 14, B = 38;
  const xi = XV[+$('xyX').value][1], yv = YV[+$('xyY').value], yi = yv[1], col = yv[2];
  const pts = S.pts.map(p => [p[xi], p[yi]]);
  c.clearRect(0, 0, w, h);
  c.font = '12px system-ui,sans-serif';
  xyPts = [];
  if (!pts.length) { c.fillStyle = C.mu; c.textAlign = 'center'; c.fillText('Sin datos: inicia un barrido para dibujar la curva.', w / 2, h / 2); return; }
  const xs = pts.map(p => p[0]), ys = pts.map(p => p[1]);
  const ax = niceAxis(Math.min(...xs), Math.max(...xs), 6), ay = niceAxis(Math.min(0, ...ys), Math.max(...ys) * 1.05, 5);
  const X = v => L + (v - ax.a) / ((ax.b - ax.a) || 1) * (w - L - R), Y = v => T + (h - T - B) - (v - ay.a) / ((ay.b - ay.a) || 1) * (h - T - B);
  c.textBaseline = 'middle'; c.textAlign = 'right';
  ay.t.forEach(v => { const y = Math.round(Y(v)) + .5; c.strokeStyle = 'rgba(135,152,173,.16)'; c.beginPath(); c.moveTo(L, y); c.lineTo(w - R, y); c.stroke(); c.fillStyle = C.mu; c.fillText(v.toFixed(ay.dec), L - 7, y); });
  c.textAlign = 'center'; c.textBaseline = 'top';
  ax.t.forEach(v => { const x = Math.round(X(v)) + .5; c.strokeStyle = 'rgba(135,152,173,.10)'; c.beginPath(); c.moveTo(x, T); c.lineTo(x, h - B); c.stroke(); c.fillStyle = C.mu; c.fillText(v.toFixed(ax.dec), x, h - B + 6); });
  c.fillStyle = C.mu; c.textBaseline = 'alphabetic';
  c.fillText(XV[+$('xyX').value][0], L + (w - L - R) / 2, h - 4);
  c.save(); c.translate(13, T + (h - T - B) / 2); c.rotate(-Math.PI / 2); c.fillText(yv[0], 0, 0); c.restore();
  const sp = pts.slice().sort((a, b) => a[0] - b[0]);
  c.beginPath(); sp.forEach((p, i) => i ? c.lineTo(X(p[0]), Y(p[1])) : c.moveTo(X(p[0]), Y(p[1])));
  c.strokeStyle = col; c.lineWidth = 2.5; c.lineJoin = 'round'; c.stroke();
  pts.forEach((p, i) => {
    const x = X(p[0]), y = Y(p[1]); xyPts.push({x, y, i});
    c.beginPath(); c.arc(x, y, 4.5, 0, 7); c.fillStyle = '#0a0e13'; c.fill(); c.lineWidth = 2.5; c.strokeStyle = col; c.stroke();
  });
}
$('xyCv').addEventListener('mousemove', e => {
  const r = e.target.getBoundingClientRect(), mx = e.clientX - r.left, my = e.clientY - r.top;
  let best = null, bd = 18;
  xyPts.forEach(p => { const dd = Math.hypot(p.x - mx, p.y - my); if (dd < bd) { bd = dd; best = p; } });
  const tip = $('tip');
  if (!best) { tip.style.display = 'none'; return; }
  const p = S.pts[best.i];
  tip.innerHTML = '<b>' + f(p[0], 0) + ' %</b> · ' + f(p[1], 0) + ' RPM<br>' + f(p[5], 2) + ' N · ' + f(p[3], 1) + ' A · ' + f(p[4], 0) + ' W<br>η ' + f(p[8], 1) + ' % · ' + f(p[9], 2) + ' gf/W';
  tip.style.display = 'block'; tip.style.left = Math.min(innerWidth - 220, e.clientX + 14) + 'px'; tip.style.top = (e.clientY + 14) + 'px';
});
$('xyCv').addEventListener('mouseleave', () => $('tip').style.display = 'none');
addEventListener('resize', drawXY);

/* ---------------- calibración y ajustes ---------------- */
const CN = ['Empuje (C1)', 'Torque A (C2)', 'Torque B (C3)'];
$('cells').innerHTML = CN.map((n, i) =>
  '<div class="cell"><div class="nm"><i id="cd' + i + '"></i>' + n + '</div>' +
  '<div class="rd" id="cr' + i + '">– <small>kg</small></div><div class="fc" id="cf' + i + '">Factor: –</div>' +
  '<div class="row"><button class="btn sm" data-tare="' + (i + 1) + '">Tarar</button></div>' +
  '<div class="row" style="margin-top:10px"><input class="in" type="number" step="0.001" min="0" id="cw' + i + '" placeholder="masa en kg"><button class="btn sm" data-cal="' + (i + 1) + '">Calibrar</button></div></div>').join('');
$('cells').addEventListener('click', async e => {
  const t = e.target.closest('button'); if (!t) return;
  if (t.dataset.tare) { await cmd('op=tarar&celda=' + t.dataset.tare); }
  if (t.dataset.cal) {
    const i = +t.dataset.cal - 1, w = parseFloat($('cw' + i).value);
    if (!(w > 0)) { toast('Escribe la masa de referencia en kg.', 'warn'); return; }
    try {
      const d = await api('/calibrar?celda=' + t.dataset.cal + '&peso=' + w, 6000);
      toast(d.mensaje, d.ok ? 'ok' : 'warn'); loadEstado();
    } catch (er) { toast('Sin respuesta de la placa.', 'err'); }
  }
});
async function loadEstado() {
  try {
    const d = await api('/estado'); S.est = d;
    [d.f1, d.f2, d.f3].forEach((v, i) => $('cf' + i).textContent = 'Factor: ' + f(v, 2));
    if (!S.cfgListo || !$('tab-calib').classList.contains('on')) {
      $('cBrazo').value = d.brazo; $('cPpr').value = d.ppr; $('cImax').value = d.imax; $('cVmin').value = d.vmin; $('cInv').checked = !!d.inv; $('cSinI').checked = !!d.sin_i;
      $('cKv').value = d.kv; $('cKi').value = d.ki; S.cfgListo = true;
    }
    thr.max = d.thr_max; S.thrMax = d.thr_max; buildTicks(); paintSlider();
    $('swTo').max = d.thr_max;
    const kb = n => n > 0 ? (n < 1024 ? n + ' B' : (n / 1024).toFixed(1) + ' KB') : '—';
    $('files').innerHTML =
      '<tr><td style="text-align:left">telemetria.csv</td><td style="text-align:left">Grabación continua (20 muestras/s)</td><td>' + kb(d.tel_bytes) + '</td><td><button class="btn sm" data-dl="tel"' + (d.tel_bytes ? '' : ' disabled') + '>Descargar</button> <button class="btn sm dng" data-rm="tel"' + (d.tel_bytes ? '' : ' disabled') + '>Borrar</button></td></tr>' +
      '<tr><td style="text-align:left">barrido.csv</td><td style="text-align:left">Último barrido automático</td><td>' + kb(d.bar_bytes) + '</td><td><button class="btn sm" data-dl="bar"' + (d.bar_bytes ? '' : ' disabled') + '>Descargar</button> <button class="btn sm dng" data-rm="bar"' + (d.bar_bytes ? '' : ' disabled') + '>Borrar</button></td></tr>';
    $('fsInfo').textContent = (d.fs_ok ? 'Memoria libre: ' + d.libres_kb + ' KB. ' : 'ERROR: memoria flash no disponible. ') + 'Red WiFi: ' + d.ssid + ' · IP ' + d.ip;
  } catch (e) {}
}
$('files').addEventListener('click', async e => {
  const b = e.target.closest('button'); if (!b || b.disabled) return;
  if (b.dataset.dl) location.href = '/descargar?f=' + b.dataset.dl;
  if (b.dataset.rm && confirm('¿Borrar este archivo de la placa? No se puede deshacer.')) { await cmd('op=borrar&f=' + b.dataset.rm); loadEstado(); }
});
$('btnEscMax').onclick = () => { if (confirm('¿La hélice está QUITADA y la batería del ESC desconectada?')) cmd('op=esc_cal&paso=max'); };
$('btnEscMin').onclick = () => cmd('op=esc_cal&paso=min');
$('btnEscFin').onclick = () => cmd('op=esc_cal&paso=fin');
$('btnCfg').onclick = async () => {
  const u = '/config?brazo=' + $('cBrazo').value + '&ppr=' + $('cPpr').value + '&kv=' + $('cKv').value + '&ki=' + $('cKi').value + '&imax=' + $('cImax').value + '&vmin=' + $('cVmin').value + '&inv=' + ($('cInv').checked ? 1 : 0) + '&sin_i=' + ($('cSinI').checked ? 1 : 0);
  try { const d = await api(u); toast(d.mensaje, d.ok ? 'ok' : 'warn'); loadEstado(); } catch (e) { toast('Sin respuesta de la placa.', 'err'); }
};

/* ---------------- datos del ensayo (se recuerdan) ---------------- */
['mMotor','mProp','mBat'].forEach(id => {
  try { $(id).value = localStorage.getItem('banco_' + id) || ''; } catch (e) {}
  $(id).addEventListener('input', () => { try { localStorage.setItem('banco_' + id, $(id).value); } catch (e) {} });
});

/* ---------------- arranque ---------------- */
buildTicks(); paintSlider(); renderRes(); swEstimate();
setChip('chConn', '', 'Conectando…');
loadEstado();
setInterval(poll, 200); poll();
})();
</script>
</body>
</html>
)rawliteral";

/* SIMULACIÓN DE LA PLACA (solo para ver y probar la página sin la ESP32).
   Reproduce la API del firmware: /estado /monitor /cmd /barrido /resultados /config /calibrar /descargar */
(function () {
  const G = 9.80665;
  const M = {
    armado: false, thrCmd: 0, thr: 0, rec: false, muestras: 0, aviso: '',
    brazo: 3.5, ppr: 1, kv: 1, ki: 1, imax: 30, vmin: 0, inv: 0,
    f: [-22822.33, -22378.17, -22674.34],
    sw: null, pts: [], t: Date.now(), telBytes: 0, barBytes: 0, ruido: 0
  };
  const THR_MAX = 50;
  function modelo(thr) {
    const k = thr / 50;
    return {
      rpm: 11800 * Math.pow(k, 0.92),
      emp: 15.5 * k * k + 0.15 * k,
      tq: 0.21 * k * k,
      V: 16.6 - 1.1 * k * k,
      I: 31 * Math.pow(k, 2.15)
    };
  }
  function tick() {
    const now = Date.now(), dt = (now - M.t) / 1000; M.t = now;
    if (M.thr < M.thrCmd) M.thr = Math.min(M.thrCmd, M.thr + 20 * dt); else M.thr = M.thrCmd;
    if (M.rec) M.muestras += Math.round(dt * 20);
    if (M.sw) {
      const s = M.sw, el = now - s.t0;
      if (el >= s.dwell * 500) {
        const m = modelo(M.thr);
        s.acc.push(m);
      }
      if (el >= s.dwell * 1000) {
        const n = s.acc.length || 1, a = k => s.acc.reduce((x, y) => x + y[k], 0) / n;
        const pe = a('V') * a('I'), pm = a('tq') * a('rpm') * 2 * Math.PI / 60;
        M.pts.push([s.cur, a('rpm'), a('V'), a('I'), pe, a('emp'), a('tq'), pm, pe > 1 ? pm / pe * 100 : 0, pe > 1 ? a('emp') / G * 1000 / pe : 0]);
        s.idx++; s.cur += s.step;
        if (s.cur > s.to + 1e-6) { M.sw = null; M.thrCmd = 0; M.armado = false; M.barBytes = 400 + M.pts.length * 80; M.aviso = 'Barrido terminado: ' + M.pts.length + ' puntos guardados.'; if (M.rec) M.rec = false; }
        else { M.thrCmd = s.cur; s.t0 = now; s.acc = []; }
      }
    }
  }
  setInterval(tick, 50);
  function snap() {
    const m = modelo(M.thr), jit = () => (Math.random() - .5);
    const emp = m.emp + jit() * 0.04 * (M.thr > 0), I = m.I + jit() * 0.3 * (M.thr > 0), V = m.V + jit() * 0.05;
    const tq = m.tq + jit() * 0.004 * (M.thr > 0), rpm = m.rpm + jit() * 40 * (M.thr > 0);
    const pe = V * I, pm = Math.abs(tq * rpm * 2 * Math.PI / 60);
    const half = tq / (2 * G * M.brazo / 100) * (M.inv ? -1 : 1);
    const o = {
      c1: emp / G + jit() * 0.002, c2: half, c3: -half, empuje: emp, torque: tq * (M.inv ? -1 : 1), rpm, v: V, i: I, pe, pm,
      ef: pe > 1 ? pm / pe * 100 : 0, gw: pe > 1 ? emp / G * 1000 / pe : 0, thr: M.thr, thrCmd: M.thrCmd, thr_max: THR_MAX,
      amb: true, temp: 24.5, hum: 45, pres: 81500, rho: 0.951, emp_norm: 0, r1: true, r2: true, r3: Math.random() > 0.02, adc: true, v_ok: true, i_ok: true, sin_i: false, mv_v: 2075, mv_i: 1652, cero_i: 1650, esc_cal: 0, esc_us: 1000, pwm_alto: 1000, pwm_per: 20000, armado: M.armado, streaming: M.rec, muestras: M.muestras,
      sw: !!M.sw, swThr: M.sw ? M.sw.cur : 0, swN: M.sw ? M.sw.idx + 1 : 0, swTot: M.sw ? M.sw.tot : 0,
      swPct: M.sw ? Math.min(100, (M.sw.idx + Math.min(1, (Date.now() - M.sw.t0) / (M.sw.dwell * 1000))) / M.sw.tot * 100) : 0,
      aviso: M.aviso
    };
    M.aviso = '';
    return o;
  }
  function estado() {
    return {
      ip: '192.168.4.1', ssid: 'BANCO_MOTORES', wifi_ok: true, fs_ok: true,
      f1: M.f[0], f2: M.f[1], f3: M.f[2], thr_max: THR_MAX, brazo: M.brazo, ppr: M.ppr, kv: M.kv, ki: M.ki, imax: M.imax, vmin: M.vmin, inv: M.inv,
      libres_kb: 1184, tel_bytes: M.telBytes, bar_bytes: M.barBytes
    };
  }
  function cmd(q) {
    const op = q.get('op'); let ok = true, msg = '';
    if (op === 'arm') { M.armado = true; M.thrCmd = 0; msg = 'Motor ARMADO. Control habilitado.'; }
    else if (op === 'disarm') { M.armado = false; M.thrCmd = 0; msg = 'Motor desarmado.'; }
    else if (op === 'thr') { if (!M.armado) { ok = false; msg = 'Arma el motor antes de mover el throttle.'; } else { M.thrCmd = Math.max(0, Math.min(THR_MAX, +q.get('val'))); msg = ''; } }
    else if (op === 'estop') { M.thrCmd = 0; M.thr = 0; M.armado = false; M.sw = null; msg = 'PARO: motor a 0 y desarmado.'; }
    else if (op === 'start') { M.rec = true; M.muestras = 0; M.telBytes = 1200; msg = 'Grabación iniciada.'; }
    else if (op === 'stop') { M.rec = false; M.telBytes = 1200 + M.muestras * 70; msg = 'Grabación detenida: ' + M.muestras + ' muestras.'; }
    else if (op === 'tarar') { msg = q.get('celda') ? 'Tara aplicada a C' + q.get('celda') : 'Tara aplicada a las 3 celdas.'; }
    else if (op === 'borrar') { if (q.get('f') === 'tel') M.telBytes = 0; else M.barBytes = 0; msg = 'Archivo borrado.'; }
    else { ok = false; msg = 'Comando desconocido.'; }
    return {ok, mensaje: msg};
  }
  function barrido(q) {
    if (q.get('op') === 'stop') { if (M.sw) { M.sw = null; M.thrCmd = 0; return {ok: true, mensaje: 'Barrido detenido. Puntos conservados: ' + M.pts.length}; } return {ok: false, mensaje: 'No hay barrido en curso.'}; }
    if (!M.armado) return {ok: false, mensaje: 'Arma el motor antes de iniciar el barrido.'};
    const from = +q.get('from'), to = +q.get('to'), step = +q.get('step'), dwell = +q.get('dwell');
    const tot = Math.floor((to - from) / step + 1e-6) + 1;
    M.pts = []; M.sw = {from, to, step, dwell, cur: from, idx: 0, tot, t0: Date.now(), acc: []};
    M.thrCmd = from; if (q.get('rec') === '1') { M.rec = true; M.muestras = 0; }
    return {ok: true, mensaje: 'Barrido iniciado: ' + tot + ' escalones.'};
  }
  const J = o => Promise.resolve(new Response(JSON.stringify(o), {status: 200, headers: {'Content-Type': 'application/json'}}));
  const realFetch = window.fetch.bind(window);
  window.__mock = M;
  window.fetch = function (url, opt) {
    const u = new URL(url, location.href), p = u.pathname, q = u.searchParams;
    if (window.__mockOffline && p !== '/') return Promise.reject(new Error('offline'));
    if (p === '/monitor') return J(snap());
    if (p === '/estado') return J(estado());
    if (p === '/cmd') return J(cmd(q));
    if (p === '/barrido') return J(barrido(q));
    if (p === '/resultados') return J({on: !!M.sw, n: M.pts.length, pts: M.pts});
    if (p === '/calibrar') { const c = +q.get('celda') - 1; M.f[c] = M.f[c] * (1 + (Math.random() - .5) * .01); return J({ok: true, mensaje: 'Celda ' + (c + 1) + ' calibrada. Nuevo factor: ' + M.f[c].toFixed(2)}); }
    if (p === '/config') { ['brazo', 'ppr', 'kv', 'ki', 'imax', 'vmin', 'inv'].forEach(k => { if (q.has(k)) M[k] = +q.get(k); }); return J({ok: true, mensaje: 'Configuración guardada.'}); }
    return realFetch(url, opt);
  };
})();

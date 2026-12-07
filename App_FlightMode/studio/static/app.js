/* FlightMode Studio — interfaz */
(function () {
  const $ = (sel) => document.querySelector(sel);
  const el = (tag, attrs = {}, ...kids) => {
    const n = document.createElement(tag);
    for (const [k, v] of Object.entries(attrs)) {
      if (k === "class") n.className = v;
      else if (k.startsWith("on")) n.addEventListener(k.slice(2), v);
      else if (v !== undefined && v !== null && v !== false) n.setAttribute(k, v === true ? "" : v);
    }
    kids.flat().forEach((c) => c != null && n.append(c.nodeType ? c : document.createTextNode(c)));
    return n;
  };
  const store = {
    get(k, d) { try { const v = localStorage.getItem(k); return v === null ? d : JSON.parse(v); } catch { return d; } },
    set(k, v) { try { localStorage.setItem(k, JSON.stringify(v)); } catch { /* sin almacenamiento */ } },
  };

  // ---------------------------------------------------------------- token / API
  let token = store.get("fm_token", "");
  const query = new URLSearchParams(location.search);
  const urlTok = query.get("token");
  if (urlTok) token = urlTok;
  store.set("fm_token", token);
  if (query.has("token")) {
    query.delete("token");
    history.replaceState(null, "", location.pathname + (query.toString() ? "?" + query : "") + location.hash);
  }

  async function api(method, path, body) {
    const r = await fetch(path, {
      method,
      headers: { "Content-Type": "application/json", "X-Token": token },
      body: body === undefined ? undefined : JSON.stringify(body),
    });
    if (r.status === 401) { showToken(); throw new Error("Token inválido"); }
    const data = await r.json().catch(() => ({}));
    if (!r.ok) throw new Error(data.detail || r.statusText);
    return data;
  }
  function showToken() { $("#token-overlay").classList.remove("hidden"); $("#token-input").focus(); }
  $("#token-form").addEventListener("submit", (e) => {
    e.preventDefault();
    token = $("#token-input").value.trim(); store.set("fm_token", token);
    $("#token-overlay").classList.add("hidden"); init();
  });

  function setMsg(node, text, kind) { node.textContent = text || ""; node.className = "msg " + (kind || ""); }

  // ---------------------------------------------------------------- pestañas
  let activeTab = location.hash.slice(1) || store.get("fm_tab", "terminals");
  function showTab(name) {
    activeTab = name; store.set("fm_tab", name);
    document.querySelectorAll(".tab").forEach((t) => t.classList.toggle("active", t.dataset.tab === name));
    document.querySelectorAll(".panel").forEach((p) => p.classList.toggle("active", p.id === "tab-" + name));
    if (name === "terminals") terms.forEach((t) => t.fit && setTimeout(() => fitTerm(t), 0));
    if (name === "designer" && !paramsData) loadParams();
    if (name === "designer") renderPreview();
    if (name === "diag") loadDiag();
    if (name === "profiles") loadProfilesRaw();
    if (name === "data") loadData();
  }
  document.querySelectorAll(".tab").forEach((t) => t.addEventListener("click", () => showTab(t.dataset.tab)));

  // ---------------------------------------------------------------- perfil
  let profileId = query.get("profile") || store.get("fm_profile", null);
  let profile = null;

  async function init() {
    let list;
    try { list = await api("GET", "/api/profiles"); } catch (e) { return; }
    const sel = $("#profile");
    sel.innerHTML = "";
    list.forEach((p) => sel.append(el("option", { value: p.id }, p.title)));
    if (!list.find((p) => p.id === profileId)) profileId = list[0]?.id;
    sel.value = profileId;
    await selectProfile(profileId);
    showTab(activeTab);
    if (!pollTimer) poll();
    checkClock();
  }
  $("#profile").addEventListener("change", (e) => selectProfile(e.target.value));

  async function selectProfile(pid) {
    profileId = pid; store.set("fm_profile", pid);
    profile = await api("GET", "/api/profile/" + pid);
    terms.forEach(disposeTerm); terms.clear();
    $("#terminals").innerHTML = "";
    $("#telemetry").innerHTML = "";
    profile.terminals.forEach(buildTermCard);
    buildTelemetry();
    buildChecklist();
    paramsData = null;
    if (activeTab === "designer") loadParams();
    if (activeTab === "diag") loadDiag();
  }

  $("#btn-start-all").addEventListener("click", () => api("POST", `/api/profile/${profileId}/start`).catch(alert));
  $("#btn-stop-all").addEventListener("click", () => {
    if (confirm("¿Detener todas las terminales del perfil? (Ctrl-C ordenado: nodo → agente)"))
      api("POST", `/api/profile/${profileId}/stop`).catch(alert);
  });
  $("#btn-abort").addEventListener("click", async () => {
    const b = $("#btn-abort"); b.disabled = true;
    try {
      const r = await api("POST", `/api/ros/${profileId}/abort`);
      const via = `(${r.via === "puente" ? "puente rclpy" : "CLI ros2"}, ${r.elapsed_ms} ms)`;
      alert((r.ok ? `Aborto aceptado ${via}.\n\n` : `FALLÓ el servicio de aborto ${via}. Usar el switch RC.\n\n`) + r.output);
    } catch (e) { alert("FALLÓ: " + e.message + "\nUsar el switch RC."); }
    b.disabled = false;
  });

  // ---------------------------------------------------------------- terminales
  const terms = new Map(); // session -> {card, body, pill, term, fit, ws, status}
  const STATUS_TXT = {
    stopped: "detenida", waiting: "esperando dependencias", starting: "iniciando…",
    running: "en ejecución", ready: "lista", timeout: "sin señal de listo", idle: "shell inactivo",
  };

  function buildTermCard(t) {
    const pill = el("span", { class: "pill" }, "—");
    const body = el("div", { class: "term-body" }, el("div", { class: "placeholder" }, "Terminal detenida."));
    const act = (a) => () => api("POST", `/api/term/${profileId}/${t.id}/${a}`).catch(alert);
    const card = el("div", { class: "term-card" },
      el("div", { class: "term-head" },
        el("div", { class: "term-title" }, t.title || t.id), pill,
        el("div", { class: "term-actions" },
          el("button", { class: "btn sm", title: "Iniciar", onclick: act("start") }, "▶"),
          el("button", { class: "btn sm", title: "Reiniciar (Ctrl-C y relanzar)", onclick: act("restart") }, "⟳"),
          el("button", { class: "btn sm", title: "Enviar Ctrl-C", onclick: act("interrupt") }, "^C"),
          el("button", { class: "btn sm", title: "Detener y cerrar", onclick: act("stop") }, "■"),
          t.ready ? el("button", { class: "btn sm", title: "Marcar como lista (desbloquea dependientes)", onclick: act("force_ready") }, "✓ listo") : null,
          el("button", { class: "btn sm", title: "Ampliar", onclick: () => { card.classList.toggle("max"); fitTerm(terms.get(t.session)); } }, "⤢"),
        )),
      el("div", { class: "term-cmd", title: t.cmd }, "$ " + t.cmd),
      body);
    $("#terminals").append(card);
    terms.set(t.session, { def: t, card, body, pill, status: null });
  }

  function attachTerm(rec) {
    rec.body.innerHTML = "";
    const term = new Terminal({
      fontFamily: getComputedStyle(document.documentElement).getPropertyValue("--mono"),
      fontSize: 12.5, cursorBlink: true, scrollback: 5000, convertEol: false,
      theme: { background: "#111110", foreground: "#e6e5e0" },
    });
    const fit = new FitAddon.FitAddon();
    term.loadAddon(fit);
    term.open(rec.body);
    rec.term = term; rec.fit = fit;
    const proto = location.protocol === "https:" ? "wss" : "ws";
    const ws = new WebSocket(`${proto}://${location.host}/ws/term/${rec.def.session}?token=${encodeURIComponent(token)}`);
    ws.binaryType = "arraybuffer";
    rec.ws = ws;
    ws.onopen = () => fitTerm(rec);
    ws.onmessage = (e) => term.write(new Uint8Array(e.data));
    ws.onclose = () => { if (rec.ws === ws) rec.ws = null; };
    term.onData((d) => ws.readyState === 1 && ws.send(JSON.stringify({ t: "i", d })));
    rec.ro = new ResizeObserver(() => fitTerm(rec));
    rec.ro.observe(rec.body);
  }

  function fitTerm(rec) {
    if (!rec || !rec.fit || !rec.body.offsetParent) return;
    try { rec.fit.fit(); } catch { return; }
    if (rec.ws && rec.ws.readyState === 1)
      rec.ws.send(JSON.stringify({ t: "r", c: rec.term.cols, r: rec.term.rows }));
  }

  function disposeTerm(rec) {
    if (rec.ro) rec.ro.disconnect();
    if (rec.ws) { const ws = rec.ws; rec.ws = null; ws.close(); }
    if (rec.term) rec.term.dispose();
    rec.term = rec.fit = rec.ro = null;
  }

  function updateTerms(list) {
    list.forEach((s) => {
      const rec = terms.get(s.session);
      if (!rec) return;
      rec.pill.className = "pill " + s.status;
      rec.pill.textContent = STATUS_TXT[s.status] || s.status;
      const alive = s.status !== "stopped" && s.status !== "waiting";
      if (alive && (!rec.term || !rec.ws)) { disposeTerm(rec); attachTerm(rec); }
      if (!alive && rec.term) {
        disposeTerm(rec);
        rec.body.innerHTML = "";
        rec.body.append(el("div", { class: "placeholder" }, s.status === "waiting" ? "Esperando dependencias…" : "Terminal detenida."));
      }
      rec.status = s.status;
    });
  }

  // ---------------------------------------------------------------- telemetría
  const STATE_CLASS = (s) => {
    if (!s) return ["state-unknown", "sin datos"];
    const u = s.toUpperCase();
    if (u.includes("ABORT")) return ["state-abort", s];
    if (u.includes("STEP") || u.includes("DOUBLET")) return ["state-active", s];
    if (u.includes("SETTL")) return ["state-settling", s];
    if (u.includes("TURN") || u.includes("CRUISE") || u.includes("HANDOFF")) return ["state-nav", s];
    if (u.includes("RECOVER") || u.includes("COMPLETE") || u.includes("HOLD")) return ["state-done", s];
    return ["state-idle", s];
  };
  const tmCards = new Map();
  // Salud del enlace PX4 -> computadora (frecuencia de tópicos clave; ver `link` en el perfil)
  let linkCard = null;
  const LINK_TXT = { ok: "OK", degradado: "DEGRADADO", caido: "CAÍDO", sin_datos: "sin datos" };
  function buildLinkCard() {
    linkCard = { card: el("div", { class: "tm-card link-card" }), list: el("div", { class: "link-list" }),
                 head: el("div", { class: "tm-value" }, "—") };
    linkCard.card.append(el("div", { class: "tm-label" }, "Enlace PX4 → computadora"), linkCard.head, linkCard.list);
    $("#telemetry").append(linkCard.card);
  }
  function updateLink(link) {
    if (!linkCard) return;
    const ov = (link && link.overall) || "sin_datos";
    linkCard.card.className = "tm-card link-card link-" + ov;
    linkCard.head.textContent = LINK_TXT[ov] || ov;
    linkCard.list.innerHTML = "";
    Object.values((link && link.topics) || {}).forEach((v) => {
      const hz = v.hz == null ? "—" : `${v.hz} Hz`;
      linkCard.list.append(el("div", { class: "link-row link-" + v.status, title: `mínimo ${v.min_hz} Hz · hueco máx ${v.gap ?? "—"} s` },
        el("span", {}, v.label), el("span", {}, hz)));
    });
  }
  function linkAlert(link) {
    if (!link || !["degradado", "caido"].includes(link.overall)) return null;
    const bad = Object.values(link.topics || {}).filter((v) => v.status === "bajo" || v.status === "caido").map((v) => v.label);
    return { id: "enlace", title: "Enlace PX4", alert: `${LINK_TXT[link.overall]}: ${bad.join(", ")} (revisar cable TELEM2 / ruido; PX4 puede retirar el modo)` };
  }
  // Alimentación de la Pi (vcgencmd): bajo voltaje / limitación. Ver `power: true` en el perfil.
  let powerCard = null;
  const POWER_TXT = { ok: "OK", aviso: "AVISO", bajo_voltaje: "BAJO VOLTAJE", limitada: "LIMITADA", sin_datos: "sin datos" };
  function buildPowerCard() {
    powerCard = { card: el("div", { class: "tm-card power-card" }), list: el("div", { class: "link-list" }),
                  head: el("div", { class: "tm-value" }, "—") };
    powerCard.card.append(el("div", { class: "tm-label" }, "Alimentación Raspberry Pi"), powerCard.head, powerCard.list);
    $("#telemetry").append(powerCard.card);
  }
  function updatePower(p) {
    if (!powerCard) return;
    if (!p || !p.available) { powerCard.card.className = "tm-card power-card power-sin_datos"; powerCard.head.textContent = "no disponible"; return; }
    const st = p.status || "sin_datos";
    powerCard.card.className = "tm-card power-card power-" + st;
    powerCard.head.textContent = POWER_TXT[st] || st;
    powerCard.list.innerHTML = "";
    const row = (k, v, cls) => powerCard.list.append(el("div", { class: "link-row " + (cls || "") }, el("span", {}, k), el("span", {}, v)));
    if (p.ext5v_v != null) row("Entrada 5 V", p.ext5v_v.toFixed(2) + " V", p.ext5v_v < 4.85 ? "link-bajo" : "link-ok");
    if (p.temp_c != null) row("Temperatura", p.temp_c.toFixed(0) + " °C", p.temp_c > 80 ? "link-bajo" : "link-ok");
    row("Ahora", (p.now || []).join(", ") || "sin problemas", (p.now || []).length ? "link-caido" : "link-ok");
    row("Desde el arranque", (p.since_boot || []).join(", ") || "—", (p.since_boot || []).length ? "link-bajo" : "link-ok");
    if (p.boot_note) powerCard.list.append(el("div", { class: "link-row link-bajo" }, el("span", {}, p.boot_note)));
  }
  function powerAlert(p) {
    if (!p || !p.available) return null;
    if (p.status === "bajo_voltaje" || p.status === "limitada")
      return { id: "energia", title: "Alimentación Pi", alert: `${POWER_TXT[p.status]}: ${(p.now || []).join(", ")}${p.ext5v_v != null ? ` (5 V = ${p.ext5v_v.toFixed(2)} V)` : ""} — la Pi puede reiniciarse; revisar regulador/cable` };
    if ((p.since_boot || []).includes("bajo voltaje"))
      return { id: "energia", title: "Alimentación Pi", alert: "Hubo bajo voltaje desde el arranque (vcgencmd get_throttled): revisar el regulador CON carga antes de volar" };
    return null;
  }

  function buildTelemetry() {
    tmCards.clear();
    if (profile.power) buildPowerCard(); else powerCard = null;
    if ((profile.link || []).length) buildLinkCard(); else linkCard = null;
    profile.monitors.filter((m) => m.id !== "state").forEach((m) => {
      const value = el("div", { class: "tm-value" }, "—");
      const canvas = el("canvas");
      const card = el("div", { class: "tm-card stale" }, el("div", { class: "tm-label" }, `${m.label || m.id} · ${m.topic}`), value, canvas);
      $("#telemetry").append(card);
      tmCards.set(m.topic, { m, card, value, canvas });
    });
  }
  function updateTelemetry(st) {
    let [cls, label] = STATE_CLASS(st.state);
    // este nodo sólo publica /state con el modo activo
    if (!st.state && st.terminals.some((t) => t.id === "node" && t.status === "ready"))
      [cls, label] = ["state-idle", "nodo listo · modo inactivo"];
    $("#state-badge").className = "badge " + cls;
    $("#state-badge .label").textContent = label;
    const topics = st.monitor.topics || {};
    tmCards.forEach(({ m, card, value, canvas }, topic) => {
      const d = topics[topic];
      const fresh = d && d.age_s !== null && d.age_s < 2;
      card.classList.toggle("stale", !fresh);
      value.innerHTML = "";
      if (d && typeof d.value === "number") value.append(Charts.fmt(d.value), " ", el("small", {}, m.unit || ""));
      else value.append(d && d.value != null ? String(d.value) : "—");
      if (activeTab === "terminals" && d && d.points.length > 1)
        Charts.draw(canvas, { points: d.points, compact: true, xMin: -60, xMax: 0 });
    });
  }

  // ---------------------------------------------------------------- alertas (aborto / failsafe)
  // El servidor devuelve la última línea de cada terminal que coincide con sus regex `alerts`.
  // Una alerta descartada no vuelve a mostrarse mientras el texto sea el mismo.
  function updateAlert(list) {
    const banner = $("#alert-banner");
    const dismissed = store.get("fm_alert_dismissed", "");
    const hit = list.find((t) => t.alert && t.alert !== dismissed);
    if (!hit) { banner.classList.add("hidden"); return; }
    if (banner.dataset.text === hit.alert && !banner.classList.contains("hidden")) return;
    banner.dataset.text = hit.alert;
    banner.innerHTML = "";
    banner.append(
      el("span", {}, "⚠ " + (hit.title || hit.id)),
      el("span", { class: "alert-text" }, hit.alert),
      el("button", { class: "btn sm", onclick: () => { store.set("fm_alert_dismissed", hit.alert); banner.classList.add("hidden"); } }, "Entendido"));
    banner.classList.remove("hidden");
  }

  // ---------------------------------------------------------------- sondeo
  let pollTimer = null;
  async function poll() {
    try {
      const st = await api("GET", "/api/status/" + profileId);
      updateTerms(st.terminals);
      updateTelemetry(st);
      updateLink(st.monitor.link);
      updatePower(st.power);
      updateBench(st.bench);
      const extra = [powerAlert(st.power), linkAlert(st.monitor.link)].filter(Boolean);
      updateAlert([...extra, ...st.terminals]);
      lastState = st.state;
    } catch (e) { /* servidor no disponible: reintentar */ }
    pollTimer = setTimeout(poll, 1000);
  }
  let lastState = null;

  // ---------------------------------------------------------------- modo banco
  let benchActive = false;
  function updateBench(b) {
    benchActive = !!(b && b.active);
    $("#bench-badge").classList.toggle("hidden", !benchActive);
    if (benchActive) $("#bench-badge").title = `Activo desde ${b.since || "?"}: límites de vuelo relajados. Desactivar antes de volar (pestaña Diagnóstico).`;
    $("#btn-bench").textContent = benchActive ? "Desactivar modo banco" : "Activar modo banco";
    $("#btn-bench").className = "btn" + (benchActive ? " danger" : "");
  }
  $("#btn-bench").addEventListener("click", async () => {
    const on = !benchActive;
    if (on && !confirm("Modo banco: los parámetros fuera de los límites de VUELO (p. ej. doublet grande) sólo avisarán.\n\nÚsalo sólo en tierra con la hélice fuera. ¿Activar?")) return;
    try { updateBench(await api("PUT", "/api/bench/" + profileId, { active: on })); loadDiag(); } catch (e) { alert(e.message); }
  });

  // ---------------------------------------------------------------- hora de la Pi
  // La Pi en campo no tiene RTC con batería ni NTP: se compara con el reloj de este dispositivo.
  const clockFields = () => ({ browser_epoch_ms: Date.now(), browser_time: new Date().toString() });
  let clockOffset = 0;
  const fmtOffset = (s) => { const a = Math.abs(s); return a >= 86400 ? (a / 86400).toFixed(1) + " d" : a >= 3600 ? (a / 3600).toFixed(1) + " h" : a >= 60 ? Math.round(a / 60) + " min" : Math.round(a) + " s"; };
  async function checkClock() {
    try {
      const t0 = Date.now(); const r = await api("GET", "/api/time"); const t1 = Date.now();
      clockOffset = (r.epoch_ms - (t0 + t1) / 2) / 1000;
      const bad = Math.abs(clockOffset) > 60;
      const b = $("#clock-badge");
      b.classList.toggle("hidden", !bad);
      if (bad) { b.textContent = `⏱ Pi ${clockOffset < 0 ? "atrasada" : "adelantada"} ${fmtOffset(clockOffset)} — sincronizar`; b.title = `Reloj de la Pi: ${r.local}`; }
    } catch (e) { /* sin servidor */ }
  }
  $("#clock-badge").addEventListener("click", async () => {
    if (!confirm(`Poner la hora de la Pi con la de este dispositivo (${new Date().toLocaleString()})?`)) return;
    try { const r = await api("POST", "/api/time", { epoch_ms: Date.now() }); alert(r.changed ? `Hora actualizada: ${r.now}` : "La hora ya coincidía."); }
    catch (e) { alert(e.message); }
    checkClock();
  });
  setInterval(checkClock, 60000);

  // ---------------------------------------------------------------- diseñador
  let paramsData = null;
  let values = {};     // valores efectivos (YAML o default)
  let dirty = new Set();
  let lastSaved = [];

  async function loadParams() {
    try { paramsData = await api("GET", "/api/params/" + profileId); }
    catch (e) { setMsg($("#params-msg"), e.message, "err"); return; }
    dirty = new Set(); lastSaved = [];
    values = {};
    paramsData.fields.forEach((f) => {
      values[f.name] = f.name in paramsData.values ? paramsData.values[f.name] : (f.default ?? f.code_default ?? null);
    });
    $("#params-file").textContent =
      `${paramsData.file}${paramsData.exists ? "" : " (no existe: se creará al guardar)"} · ` +
      `${paramsData.source_count} parámetros detectados en ${paramsData.source_dir}`;
    setMsg($("#params-msg"), paramsData.errors.join("\n"), paramsData.errors.length ? "err" : "");
    renderForm();
    renderCalibration();
    renderPreview();
  }

  function fieldError(f, v) {
    if (v === null || v === "" || v === undefined) return null;
    if (f.type === "int" || f.type === "double") {
      const n = Number(v);
      if (!isFinite(n)) return "número inválido";
      if (f.type === "int" && !Number.isInteger(n)) return "debe ser entero";
      if (f.min !== undefined && n < f.min) return `mínimo ${f.min}`;
      if (f.max !== undefined && n > f.max) return `máximo ${f.max}`;
    }
    return null;
  }

  function renderForm() {
    const form = $("#params-form");
    form.innerHTML = "";
    const groups = [...paramsData.groups, { id: "other", title: "Otros (no descritos en el esquema)" }];
    groups.forEach((g) => {
      const flds = paramsData.fields.filter((f) => f.group === g.id || (g.id === "other" && !paramsData.groups.find((x) => x.id === f.group)));
      if (!flds.length) return;
      const fs = el("fieldset", {}, el("legend", {}, g.title));
      flds.forEach((f) => fs.append(renderField(f)));
      form.append(fs);
    });
  }

  function renderField(f) {
    const inYaml = f.name in paramsData.values;
    const v = values[f.name];
    let input;
    if (f.type === "bool") {
      input = el("input", { type: "checkbox" });
      input.checked = !!v;
    } else if (f.options) {
      input = el("select", {}, f.options.map((o) => el("option", { value: o }, o)));
      input.value = v ?? "";
    } else {
      input = el("input", { type: f.type === "string" ? "text" : "number", step: f.type === "int" ? "1" : "any", value: v ?? "" });
    }
    const err = el("div", { class: "ferr" });
    const row = el("div", { class: "field" + (inYaml ? "" : " absent") },
      el("div", { class: "fname" }, f.name, f.unit ? el("span", { class: "unit" }, ` [${f.unit}]`) : null),
      input,
      f.desc ? el("div", { class: "fdesc" }, f.desc) : null,
      el("div", { class: "fmeta" }, [
        `${f.type}`,
        f.code_default !== undefined ? `código: ${f.code_default}` : null,
        f.min !== undefined || f.max !== undefined ? `rango: [${f.min ?? "−∞"}, ${f.max ?? "∞"}]` : null,
        inYaml ? null : "no está en el YAML",
        f.in_code ? null : (paramsData.source_count ? "no declarado en el código" : null),
        f.type_conflict || null,
      ].filter(Boolean).join(" · ")),
      err);
    const onChange = () => {
      let nv;
      if (f.type === "bool") nv = input.checked;
      else if (f.type === "string") nv = input.value;
      else nv = input.value === "" ? null : Number(input.value);
      values[f.name] = nv;
      dirty.add(f.name);
      row.classList.add("dirty");
      const e = fieldError(f, nv);
      row.classList.toggle("invalid", !!e);
      err.textContent = e || "";
      renderPreview();
    };
    input.addEventListener(f.type === "bool" || f.options ? "change" : "input", onChange);
    return row;
  }

  function changedValues(names) {
    const out = {};
    names.forEach((n) => { if (values[n] !== null && values[n] !== undefined && values[n] !== "") out[n] = values[n]; });
    return out;
  }

  $("#btn-params-reload").addEventListener("click", () => {
    if (!dirty.size || confirm("¿Descartar cambios sin guardar?")) loadParams();
  });
  $("#btn-params-save").addEventListener("click", async () => {
    const vals = changedValues(paramsData.exists ? [...dirty] : Object.keys(values));
    if (!Object.keys(vals).length) { setMsg($("#params-msg"), "Sin cambios.", ""); return; }
    try {
      const r = await api("PUT", "/api/params/" + profileId, { values: vals });
      const saved = Object.keys(vals);
      await loadParams();
      lastSaved = saved;
      setMsg($("#params-msg"),
        `Guardado (${saved.length} parámetros).` + (r.backup ? ` Copia: ${r.backup}` : "") +
        (r.warnings?.length ? "\n⚠ " + r.warnings.join("\n⚠ ") : "") +
        "\nEl YAML se lee al iniciar el nodo: reinicia T2, o usa «Aplicar en vivo» con el modo inactivo.",
        r.warnings?.length ? "warn" : "ok");
    } catch (e) { setMsg($("#params-msg"), e.message, "err"); }
  });
  $("#btn-params-push").addEventListener("click", async () => {
    const names = [...new Set([...dirty, ...lastSaved])];
    if (!names.length) { setMsg($("#params-msg"), "No hay parámetros modificados o recién guardados para aplicar.", ""); return; }
    if (!confirm(`ros2 param set en ${profile.vars.node}:\n${names.join(", ")}\n\nSólo con el modo inactivo. ¿Continuar?`)) return;
    setMsg($("#params-msg"), "Aplicando…", "");
    try {
      const r = await api("POST", `/api/params/${profileId}/push`, { values: changedValues(names) });
      const lines = r.results.map((x) => `${x.ok ? "✓" : "✗"} ${x.name}: ${x.output.trim().split("\n").pop()}`);
      setMsg($("#params-msg"), lines.join("\n") + "\nSe aplican en la próxima activación del modo.", r.ok ? "ok" : "err");
    } catch (e) { setMsg($("#params-msg"), e.message, "err"); }
  });

  // ---- vista previa de la maniobra
  ["#pv-k", "#pv-wsp", "#pv-v"].forEach((s) => {
    const n = $(s); n.value = store.get("fm" + s, n.value);
    n.addEventListener("input", () => { store.set("fm" + s, n.value); renderPreview(); });
  });
  window.addEventListener("resize", () => activeTab === "designer" && renderPreview());

  const G = 9.80665;
  const num = (v, d) => (typeof v === "number" && isFinite(v) ? v : d);

  function buildTimeline(p) {
    const variable = p.step_variable || (p.enable_surface_doublet !== undefined ? "surface_doublet" : "airspeed");
    const settle = num(p.settle_duration_s, 5);
    const V = num(+$("#pv-v").value || undefined, num(p.airspeed_baseline_mps, 14));
    const segs = [];
    const add = (label, dur, value) => dur > 0 && segs.push({ label, dur, value });
    let base, unit, yLabel;
    const oval = p.oval_turn_radius_m !== undefined;
    const tTurn = oval ? Math.PI * num(p.oval_turn_radius_m, 60) / V : 0;

    // Secuencia del nodo consolidado: SETTLING y CRUISE_2 exigen además trim sostenido
    // trim_hold_duration_s (reloj PX4) antes de excitar; STEP_x_ACTIVE dura 2·T½ + recuperación
    // (código: activeExcitationDuration); HANDOFF_HOLD espera AUTO_LOITER hasta hold_transition_timeout_s.
    const tHold = num(p.trim_hold_duration_s, 0);
    if (variable === "surface_doublet") {
      const A = num(p.surface_doublet_amplitude, 0.08), T = Math.max(0.05, num(p.surface_doublet_half_duration_s, 1.0));
      const rec = Math.max(0, num(p.surface_doublet_recovery_s, 2));
      base = 0; unit = "norm."; yLabel = "Δδ (normalizado)";
      const doublet = (n) => { add(`+A`, T, A); add(`−A`, T, -A); add(`rec ${n}`, rec, 0); };
      add("SETTLING", settle, 0);
      add("trim", tHold, 0);
      doublet(1);
      if (oval) {
        add("TURN_1", tTurn, 0);
        add("CRUISE_2", num(p.cruise_between_steps_s, 10), 0);
        add("trim", tHold, 0);
        doublet(2);
        add("TURN_2", tTurn, 0);
        add("HANDOFF", num(p.hold_transition_timeout_s, 5), 0);
      }
      return { variable, segs, base, unit, yLabel, V, A, T, rec, tTurn, settle, tHold, exc: 2 * T + rec };
    }
    const amp = { airspeed: num(p.airspeed_step_amplitude_mps, 4), height_rate: num(p.height_rate_step_mps, 2), throttle: num(p.throttle_step_amplitude, 0.15) }[variable] ?? 0;
    base = { airspeed: num(p.airspeed_baseline_mps, 14), height_rate: 0, throttle: num(p.throttle_baseline, 0.5) }[variable] ?? 0;
    unit = { airspeed: "m/s", height_rate: "m/s", throttle: "" }[variable] ?? "";
    yLabel = { airspeed: "V_cmd [m/s]", height_rate: "ḣ_cmd [m/s]", throttle: "throttle" }[variable] ?? variable;
    let stepVal = base + amp;
    if (variable === "airspeed") stepVal = Math.min(Math.max(stepVal, num(p.airspeed_min_mps, -1e9)), num(p.airspeed_max_mps, 1e9));
    if (variable === "throttle") stepVal = Math.min(Math.max(stepVal, 0), 1);
    const Ts = num(p.step_duration_s, 6), rec = num(p.recovery_duration_s, 5);
    add("SETTLING", settle, base);
    add("STEP", Ts, stepVal);
    add("RECOVERY", rec, base);
    return { variable, segs, base, unit, yLabel, V, A: stepVal - base, Ts, rec, tTurn, settle };
  }

  function renderPreview() {
    if (activeTab !== "designer" || !paramsData) return;
    const p = values;
    const tl = buildTimeline(p);
    const pts = []; const bands = [];
    let t = 0;
    tl.segs.forEach((s) => { pts.push([t, s.value]); bands.push({ x0: t, x1: t + s.dur, label: s.label }); t += s.dur; });
    pts.push([t, tl.base]);
    const K = num(+$("#pv-k").value, 0);
    const isDoublet = tl.variable === "surface_doublet";
    $("#ts-title").textContent = `Entrada en el tiempo — ${tl.variable} (línea de tiempo estimada; la secuencia real la define el nodo)`;
    Charts.draw($("#chart-time"), {
      points: pts, step: true, bands, baseline: tl.base, xLabel: "t [s]", yLabel: tl.yLabel,
      xMin: 0, xMax: t, tip: $("#tip-time"),
      tipFmt: (x, y) => {
        const b = bands.find((b) => x >= b.x0 && x < b.x1);
        const deg = isDoublet && K ? ` (${Charts.fmt(y * K)}°)` : "";
        return `t = ${x.toFixed(2)} s · ${b ? b.label : ""}<br>${Charts.fmt(y)} ${tl.unit}${deg}`;
      },
    });

    // espectro
    const wsp = num(+$("#pv-wsp").value, 0);
    const wph = Math.SQRT2 * G / tl.V; // Lanchester
    const mag = isDoublet
      ? (w) => 4 * Math.abs(tl.A) * Math.pow(Math.sin(w * tl.T / 2), 2) / w
      : (w) => 2 * Math.abs(tl.A) * Math.abs(Math.sin(w * tl.Ts / 2)) / w;
    const ws = []; for (let i = 0; i <= 400; i++) ws.push(Math.pow(10, -1 + 2.7 * i / 400));
    const raw = ws.map((w) => [w, mag(w)]);
    const peak = Math.max(...raw.map((r) => r[1])) || 1;
    const spec = raw.map(([w, m]) => [w, m / peak]);
    const markers = [{ x: wph, label: `ω_ph ≈ ${wph.toFixed(2)}`, row: 0 }];
    if (wsp > 0) markers.push({ x: wsp, label: `ω_sp = ${wsp}`, row: 1 });
    Charts.draw($("#chart-freq"), {
      points: spec, xLog: true, xMin: 0.1, xMax: 50, yMin: 0, yMax: 1, markers,
      xLabel: "ω [rad/s]", yLabel: "|U| / |U|max", tip: $("#tip-freq"),
      tipFmt: (w, m) => `ω = ${w.toFixed(2)} rad/s (f = ${(w / 2 / Math.PI).toFixed(2)} Hz)<br>|U|/max = ${m.toFixed(2)}`,
    });

    // métricas y recomendaciones
    const rows = [];
    const advice = [];
    const Tph = 2 * Math.PI / wph;
    const rel = (w) => mag(w) / peak;
    if (isDoublet) {
      const wpk = 2.331 / tl.T;
      rows.push(["Duración del doublet 2·T½", `${(2 * tl.T).toFixed(2)} s`]);
      rows.push(["Pico espectral ω ≈ 2.33 / T½", `${wpk.toFixed(2)} rad/s (${(wpk / 2 / Math.PI).toFixed(2)} Hz)`]);
      if (K) rows.push(["Deflexión ±A·K", `±${(tl.A * K).toFixed(2)}°`]);
      const cal = calibration();
      if (cal.kp !== null && cal.km !== null)
        rows.push(["Deflexión calibrada +A / −A", `${(tl.A * cal.kp).toFixed(2)}° / ${(-tl.A * cal.km).toFixed(2)}°`]);
      if (wsp > 0) {
        const Topt = 2.331 / wsp;
        rows.push(["T½ óptimo para ω_sp", `${Topt.toFixed(2)} s`]);
        rows.push(["|U(ω_sp)| relativo", rel(wsp).toFixed(2)]);
        if (rel(wsp) < 0.6) advice.push(["warn", `El doublet excita poco el periodo corto (|U(ω_sp)| = ${rel(wsp).toFixed(2)}). Para centrarlo en ω_sp usa T½ ≈ ${Topt.toFixed(2)} s.`]);
      }
      if (K && Math.abs(tl.A * K) > 10) advice.push(["warn", `±${(tl.A * K).toFixed(1)}° es una perturbación grande: riesgo de no linealidad y de salir de la envolvente.`]);
    } else {
      rows.push(["Amplitud efectiva (tras saturación)", `${Charts.fmt(tl.A)} ${tl.unit}`]);
      rows.push(["Duración del escalón", `${tl.Ts.toFixed(1)} s`]);
    }
    rows.push(["Fugoide (Lanchester) ω_ph = √2·g/V", `${wph.toFixed(3)} rad/s`]);
    rows.push(["Periodo fugoide T_ph", `${Tph.toFixed(1)} s`]);
    rows.push(["|U(ω_ph)| relativo", rel(wph).toFixed(2)]);
    rows.push(["Recuperación / T_ph", (tl.rec / Tph).toFixed(2)]);
    if (tl.rec < 2 * Tph) advice.push(["warn", `Recuperación de ${tl.rec.toFixed(1)} s < 2·T_ph (${(2 * Tph).toFixed(1)} s): no se observan dos ciclos del fugoide. Para identificar el fugoide alarga la recuperación (o la recta).`]);
    if (isDoublet && rel(wph) < 0.3) advice.push(["", `El doublet casi no tiene energía en ω_ph (${rel(wph).toFixed(2)}): es adecuado para el periodo corto. El fugoide se observa sobre todo en la respuesta libre posterior; necesita una recuperación larga (≥ 2·T_ph) o un T½ mayor, a costa de excitar menos el periodo corto.`]);
    if (isDoublet && wsp > 0 && wph > 0) {
      const wpk = 2.331 / tl.T;
      if (wpk > 1.5 * wph && wpk < wsp / 1.5)
        advice.push(["", `El pico (${wpk.toFixed(2)} rad/s) queda entre ω_ph y ω_sp: compromiso entre ambos modos. Considera dos corridas: T½ ≈ ${(2.331 / wsp).toFixed(2)} s (periodo corto) y una con T½ largo y recuperación larga (fugoide).`]);
    }
    const cal = calibration();
    if (isDoublet && cal.n >= 2 && cal.asym !== null && Math.abs(cal.asym) > 15)
      advice.push(["warn", `Calibración asimétrica (${cal.asym.toFixed(0)} %): +A y −A no producen la misma deflexión; el doublet no tendrá media cero en grados.`]);
    if (tl.tTurn) {
      const R = num(p.oval_turn_radius_m, 60);
      const phi = Math.atan(tl.V * tl.V / (G * R));
      rows.push(["Alabeo en viraje φ = atan(V²/gR)", `${(phi * 180 / Math.PI).toFixed(1)}°`]);
      rows.push(["Factor de carga n = 1/cos φ", (1 / Math.cos(phi)).toFixed(3)]);
      rows.push(["Tiempo de viraje πR/V", `${tl.tTurn.toFixed(1)} s`]);
      // Fórmula de initializeTrajectory(): V₁ = max(V₀, V₀+|ΔV|), exc = duración de STEP_x_ACTIVE
      const V0 = Math.max(5, num(p.airspeed_baseline_mps, 15));
      const V1 = Math.max(V0, V0 + Math.abs(num(p.airspeed_step_amplitude_mps, 4)));
      const exc = isDoublet ? tl.exc : num(p.step_duration_s, 6);
      const d1 = V1 * (Math.max(0, tl.settle) + exc);
      const d2 = V1 * (Math.max(0, num(p.cruise_between_steps_s, 10)) + exc);
      const auto = p.auto_size_oval_straight !== false || num(p.oval_straight_length_m, 0) <= 0;
      const L = auto ? Math.max(d1, d2) + Math.max(0, num(p.oval_length_margin_m, 30)) : num(p.oval_straight_length_m, 0);
      rows.push([`Recta efectiva (${auto ? "auto: max(d₁,d₂)+margen" : "fija"})`, `${L.toFixed(0)} m`]);
      if (L < 20) advice.push(["err", `Recta efectiva ${L.toFixed(1)} m < 20 m: el nodo rechaza la geometría ("Recta efectiva demasiado corta").`]);
      if (phi * 180 / Math.PI > 35) advice.push(["err", `Alabeo de ${(phi * 180 / Math.PI).toFixed(0)}° en viraje: aumenta oval_turn_radius_m.`]);
      if (!auto && L < Math.max(d1, d2))
        advice.push(["warn", `oval_straight_length_m (${L} m) < ${Math.max(d1, d2).toFixed(0)} m que ocupa la secuencia en la recta.`]);
      // El dimensionado del código no incluye la espera de trim: el margen debe cubrirla
      if (tl.tHold > 0) {
        const dHold = V1 * tl.tHold;
        rows.push(["Recorrido durante trim_hold (V₁·t_hold)", `${dHold.toFixed(0)} m`]);
        if (auto && num(p.oval_length_margin_m, 30) < dHold)
          advice.push(["warn", `La recta automática no incluye la espera de trim: V₁·trim_hold_duration_s = ${dHold.toFixed(0)} m > oval_length_margin_m (${num(p.oval_length_margin_m, 30)} m). Si el trim tarda, la excitación puede no caber en la recta.`]);
      }
      const tTimeout = num(p.turn_timeout_s, 25);
      if (tTimeout < 1.3 * tl.tTurn)
        advice.push(["warn", `turn_timeout_s (${tTimeout} s) deja poco margen sobre πR/V = ${tl.tTurn.toFixed(1)} s: con viento puede abortar en el giro.`]);
    }
    if (p.airspeed_min_mps !== undefined && tl.V - (p.airspeed_min_mps || 0) < 2)
      advice.push(["warn", `V_trim (${tl.V} m/s) está a menos de 2 m/s de airspeed_min_mps.`]);
    if (paramsData.source_count) {
      const ignored = paramsData.fields.filter((f) => !f.in_code && (f.name in paramsData.values || dirty.has(f.name))).map((f) => f.name);
      if (ignored.length)
        advice.push(["err", `El código detectado no declara ${ignored.length} parámetro(s) del YAML (${ignored.join(", ")}): el nodo los ignorará. ¿Es la versión correcta del paquete?`]);
      if (p.step_variable === "surface_doublet" && !paramsData.fields.some((f) => f.name.startsWith("surface_doublet") && f.in_code))
        advice.push(["err", "step_variable = surface_doublet, pero el código no tiene parámetros de doublet: esta versión del nodo lo tratará como otra variable (p. ej. airspeed)."]);
    }
    if (p.enable_surface_doublet === true) advice.push(["warn", "enable_surface_doublet = true: el servo se moverá. En banco, hélice desmontada."]);
    if (p.enable_surface_doublet === false && isDoublet) advice.push(["", "enable_surface_doublet = false: modo de validación (sin excitación física)."]);

    $("#metrics").innerHTML = "";
    rows.forEach(([k, v]) => $("#metrics").append(el("tr", {}, el("td", {}, k), el("td", {}, v))));
    $("#advice").innerHTML = "";
    advice.forEach(([cls, text]) => $("#advice").append(el("li", { class: cls }, text)));
  }

  // ---- calibración del elevador δe[°] = f(Δu_servo)
  // Pares medidos en banco (hélice fuera): Δu respecto al trim y deflexión en grados.
  // Se ajusta una pendiente por lado (mínimos cuadrados por el origen): K± = Σuδ / Σu².
  const calKey = () => "fm_cal_" + profileId;
  function calibration() {
    const rows = store.get(calKey(), []).filter((r) => isFinite(r.u) && isFinite(r.d) && r.u !== 0);
    const slope = (rs) => {
      const suu = rs.reduce((s, r) => s + r.u * r.u, 0);
      return suu > 0 ? rs.reduce((s, r) => s + r.u * r.d, 0) / suu : null;
    };
    const kp = slope(rows.filter((r) => r.u > 0)), km = slope(rows.filter((r) => r.u < 0));
    const asym = kp !== null && km !== null ? 200 * (kp - km) / (Math.abs(kp) + Math.abs(km)) : null;
    return { n: rows.length, kp, km, asym, rows };
  }
  function renderCalibration() {
    const box = $("#cal-box");
    const rows = store.get(calKey(), []);
    const tbody = el("tbody");
    const save = () => { store.set(calKey(), rows); renderCalibration(); renderPreview(); };
    rows.forEach((r, i) => {
      const iu = el("input", { type: "number", step: "any", value: r.u });
      const id = el("input", { type: "number", step: "any", value: r.d });
      iu.addEventListener("change", () => { r.u = Number(iu.value); save(); });
      id.addEventListener("change", () => { r.d = Number(id.value); save(); });
      tbody.append(el("tr", {}, el("td", {}, iu), el("td", {}, id),
        el("td", {}, el("button", { class: "btn sm", onclick: () => { rows.splice(i, 1); save(); } }, "✕"))));
    });
    const c = calibration();
    const sign = c.kp !== null && c.km !== null && Math.sign(c.kp) !== Math.sign(c.km) ? " ⚠ signos opuestos: revisar sentido/reversa del servo" : "";
    box.innerHTML = "";
    box.append(
      el("table", { class: "cal-table" },
        el("thead", {}, el("tr", {}, el("th", {}, "Δu servo (norm.)"), el("th", {}, "δe medido [°]"), el("th", {}))),
        tbody),
      el("div", { class: "toolbar-actions" },
        el("button", { class: "btn sm", onclick: () => { rows.push({ u: 0.02, d: 0 }); save(); } }, "+ medición"),
        el("button", {
          class: "btn sm", disabled: c.kp === null && c.km === null,
          onclick: () => {
            const ks = [c.kp, c.km].filter((k) => k !== null);
            $("#pv-k").value = (ks.reduce((a, b) => a + b, 0) / ks.length).toFixed(2);
            store.set("fm#pv-k", $("#pv-k").value); renderPreview();
          },
        }, "Usar K medio")),
      el("div", { class: "muted cal-res" },
        c.n ? `K⁺ = ${c.kp === null ? "—" : c.kp.toFixed(1)} °/u · K⁻ = ${c.km === null ? "—" : c.km.toFixed(1)} °/u` +
          (c.asym !== null ? ` · asimetría ${c.asym.toFixed(1)} %` : "") + sign
          : "Sin mediciones. Δu positivo = +A del doublet; registra el sentido físico (borde de salida arriba/abajo)."));
  }

  // ---------------------------------------------------------------- diagnóstico
  async function loadDiag() {
    const list = $("#diag-list");
    list.innerHTML = "Comprobando…";
    let res;
    try { res = await api("GET", "/api/diagnostics/" + profileId); } catch (e) { list.textContent = e.message; return; }
    list.innerHTML = "";
    const ICON = { ok: "✓", warn: "!", fail: "✗" };
    res.forEach((d) => list.append(el("div", { class: "diag " + d.status },
      el("div", { class: "icon" }, ICON[d.status] || "?"),
      el("div", { class: "title" }, d.title),
      el("div", { class: "detail" }, d.detail || ""),
      d.hint ? el("div", { class: "hint" }, el("code", {}, d.hint),
        el("button", { class: "btn sm", onclick: () => navigator.clipboard?.writeText(d.hint) }, "Copiar")) : null)));
  }
  $("#btn-diag").addEventListener("click", loadDiag);

  // ---------------------------------------------------------------- checklist
  const ckKey = () => "fm_check_" + profileId;
  function buildChecklist() {
    const state = store.get(ckKey(), {});
    const ol = $("#checklist"); ol.innerHTML = "";
    profile.checklist.forEach((item) => {
      const cb = el("input", { type: "checkbox" });
      cb.checked = !!state[item];
      cb.addEventListener("change", () => { const s = store.get(ckKey(), {}); s[item] = cb.checked; store.set(ckKey(), s); });
      ol.append(el("li", {}, el("label", {}, cb, el("span", {}, item))));
    });
  }
  $("#btn-check-reset").addEventListener("click", () => { store.set(ckKey(), {}); buildChecklist(); });
  $("#btn-ensayo").addEventListener("click", async () => {
    try {
      const r = await api("POST", "/api/ensayo/" + profileId, { notes: $("#ensayo-notes").value, checklist: store.get(ckKey(), {}), ...clockFields() });
      setMsg($("#ensayo-msg"), "Ensayo registrado en " + r.dir + ". Tras el vuelo: pestaña Datos → «Procesar en» este ensayo.", "ok");
    } catch (e) { setMsg($("#ensayo-msg"), e.message, "err"); }
  });


  // ---------------------------------------------------------------- datos (ULog → ensayo → ZIP)
  const authUrl = (path) => path + (path.includes("?") ? "&" : "?") + "token=" + encodeURIComponent(token);
  const fmtW = (o) => o ? `ωn ${o.omega_n_rad_s} rad/s · ζ ${o.zeta}` : "— (<3 extremos)";
  let processing = false;

  async function loadData() {
    try {
      const [u, e] = await Promise.all([api("GET", "/api/ulogs/" + profileId), api("GET", "/api/ensayos/" + profileId)]);
      renderUlogs(u); renderEnsayos(e);
    } catch (err) { setMsg($("#ulog-msg"), err.message, "err"); }
  }

  function renderUlogs(u) {
    $("#ulog-dir").textContent = u.dir + (u.exists ? "" : "  (no existe todavía)");
    const tb = $("#ulog-table"); tb.innerHTML = "";
    if (!u.ulogs.length) { tb.append(el("tr", {}, el("td", { class: "muted" }, "Sin ULog. En SITL aparecen al armar; en hardware súbelos con «Subir .ulg»."))); return; }
    u.ulogs.forEach((x) => {
      const b = el("button", { class: "btn small", disabled: processing }, "Procesar");
      b.addEventListener("click", () => processUlog(x.name));
      const rv = el("button", { class: "btn small", disabled: processing, title: "Modos, RC, velocidad contra pérdida, actitud, detector de fallas" }, "Revisar vuelo");
      rv.addEventListener("click", () => triageUlog(x.name));
      const verdict = x.triage ? el("div", { class: "triage-verdict " + (x.triage.alertas ? "bad" : "good") }, x.triage.veredicto) : null;
      tb.append(el("tr", {}, el("td", { class: "name" }, x.name, verdict), el("td", { class: "num" }, x.size_mb + " MB"),
        el("td", { class: "num" }, x.mtime), el("td", { class: "actions" }, rv, b)));
    });
  }

  // revisión rápida del vuelo (triage)
  function showTriage(t) {
    const box = $("#triage-box"); box.innerHTML = ""; box.classList.remove("hidden");
    box.append(el("header", {}, el("h4", {}, "Revisión de " + t.ulog), el("button", { class: "btn small", onclick: () => box.classList.add("hidden") }, "Cerrar")),
      el("div", { class: "triage-verdict " + ((t.alertas || []).length ? "bad" : "good") }, t.veredicto));
    (t.alertas || []).forEach((a) => box.append(el("div", { class: "warn" }, "⚠ " + a)));
    const facts = [];
    (t.vuelos || []).forEach((v, i) => facts.push(`vuelo ${i + 1}: ${v.despegue_s}–${v.aterrizaje_s} s (${v.duracion_s} s)`));
    if (t.cas_aire) facts.push(`CAS en el aire: mín ${t.cas_aire.min} m/s (t ${t.cas_aire.t_min_s} s), mediana ${t.cas_aire.mediana} m/s; pérdida ${t.FW_AIRSPD_STALL ?? "?"} m/s`);
    if (t.actitud_aire) facts.push(`|alabeo| máx ${t.actitud_aire.roll_max_deg}° · |cabeceo| máx ${t.actitud_aire.pitch_max_deg}°`);
    if (t.rc) facts.push(`RC: ${t.rc.perdido ? "PERDIDO" : "sin pérdida"} · tramas perdidas ${t.rc.tramas_perdidas}/${t.rc.tramas_totales}`);
    if (t.bateria) facts.push(`batería ${t.bateria.v_max} → ${t.bateria.v_min} V, I máx ${t.bateria.i_max_a} A`);
    facts.push("modos: " + (t.modos || []).map((m) => `${m.t_s}s ${m.modo}${m.failsafe ? " FS" : ""}`).join(" → "));
    box.append(el("ul", { class: "triage-facts" }, facts.map((f) => el("li", {}, f))));
    if (t.figura) {
      const url = authUrl(`/api/ulogs/${profileId}/triage/${encodeURIComponent(t.figura)}`) + "&v=" + Date.now();
      box.append(el("a", { href: url, target: "_blank" }, el("img", { class: "triage-fig", src: url, alt: "figura del vuelo" })));
    }
    if ((t.mensajes || []).length) {
      const d = el("details", {}, el("summary", {}, `Mensajes de PX4 (${t.mensajes.length})`));
      t.mensajes.forEach((m) => d.append(el("div", { class: "mono small" }, `${m.t_s}s [${m.nivel}] ${m.texto}`)));
      box.append(d);
    }
  }
  async function triageUlog(name) {
    setMsg($("#ulog-msg"), `Revisando ${name}…`, "");
    try { const t = await api("POST", "/api/ulogs/" + profileId + "/triage", { ulog: name }); setMsg($("#ulog-msg"), t.veredicto, (t.alertas || []).length ? "warn" : "ok"); showTriage(t); loadData(); }
    catch (e) { setMsg($("#ulog-msg"), e.message, "err"); }
  }

  // ULogs directamente de la Pixhawk (MAVLink por USB a la Pi)
  let px4Timer = null;
  async function px4Poll() {
    clearTimeout(px4Timer);
    let s;
    try { s = await api("GET", "/api/px4logs/" + profileId); } catch (e) { return; }
    const msg = $("#px4-msg");
    if (s.error) setMsg(msg, s.error, "err");
    else if (s.busy && s.progress) setMsg(msg, `Descargando log ${s.progress.id}: ${s.progress.pct} % (${s.progress.kB_s} kB/s)…`, "");
    else if (s.busy) setMsg(msg, `${s.action === "listar" ? "Consultando" : "Descargando de"} la Pixhawk${s.dev ? " en " + s.dev : ""}…`, "");
    else if (s.saved.length && s.action === "descargar") setMsg(msg, "Guardado(s): " + s.saved.join(", ") + " — revisados automáticamente", "ok");
    else setMsg(msg, s.logs.length ? `${s.logs.length} log(s) en la Pixhawk (${s.dev})` : "", "");
    const tb = $("#px4-table"); tb.innerHTML = "";
    s.logs.slice().reverse().slice(0, 30).forEach((x) => {
      const b = el("button", { class: "btn small", disabled: s.busy }, "Descargar");
      b.addEventListener("click", async () => {
        try { await api("POST", `/api/px4logs/${profileId}/download`, { ids: [x.id] }); px4Poll(); } catch (e) { setMsg(msg, e.message, "err"); }
      });
      tb.append(el("tr", {}, el("td", {}, "id " + x.id), el("td", { class: "num" }, x.size_mb + " MB"),
        el("td", { class: "num" }, x.fecha_utc + " UTC"), el("td", {}, b)));
    });
    if (s.busy) px4Timer = setTimeout(px4Poll, 1000);
    else if (s.action === "descargar") loadData();
  }
  $("#btn-px4-list").addEventListener("click", async () => {
    try { await api("POST", `/api/px4logs/${profileId}/list`); px4Poll(); } catch (e) { setMsg($("#px4-msg"), e.message, "err"); }
  });

  function renderEnsayos(e) {
    $("#ensayos-dir").textContent = e.dir;
    const sel = $("#ulog-target"), keep = sel.value;
    sel.innerHTML = ""; sel.append(el("option", { value: "" }, "ensayo nuevo"));
    e.ensayos.forEach((x) => sel.append(el("option", { value: x.name }, x.name + (x.summary ? " (ya procesado)" : ""))));
    sel.value = keep;
    const box = $("#ensayos-list"); box.innerHTML = "";
    if (!e.ensayos.length) { box.append(el("p", { class: "muted" }, "Todavía no hay ensayos.")); return; }
    e.ensayos.forEach((x) => {
      const base = `/api/ensayos/${profileId}/${x.name}`;
      const s = x.summary;
      const card = el("div", { class: "ensayo-card" },
        el("header", {}, el("h4", {}, x.name, el("span", { class: "muted" }, "  " + x.mtime + (s ? " · " + s.ulog : ""))),
          el("a", { class: "btn primary small", href: authUrl(base + "/zip"), download: x.name + ".zip" },
            "Descargar ZIP" + (x.zip_mb ? ` (${x.zip_mb} MB)` : ""))));
      if (s) {
        (s.avisos || []).forEach((a) => card.append(el("div", { class: "warn" }, "⚠ " + a)));
        card.append(el("div", { class: "muted" }, `log ${s.duracion_log_s} s · StepTest ${s.ventanas_steptest_s.length} ventana(s) · SDLOG_PROFILE ${s.SDLOG_PROFILE ?? "?"} · ${s.doublets.length} doublet(s)`));
        if (s.doublets.length) {
          const t = el("table", {}, el("tr", {}, ...["#", "A± medida", "q pico [rad/s]", "Δθ máx [°]", "ΔV máx [m/s]", "periodo corto", "fugoide"].map((h) => el("th", {}, h))));
          s.doublets.forEach((d) => t.append(el("tr", {},
            el("td", {}, d.doublet), el("td", {}, (d.A_medida_norm || []).join(" / ")), el("td", {}, d.q_pico_rad_s),
            el("td", {}, d.dtheta_max_deg), el("td", {}, d.dV_max_m_s), el("td", {}, fmtW(d.periodo_corto_preliminar)),
            el("td", {}, fmtW(d.fugoide_preliminar)))));
          card.append(t);
        }
      } else card.append(el("div", { class: "muted" }, "Sin procesar: elige este ensayo en «Procesar en» y pulsa Procesar en un ULog."));
      if (x.figures.length) {
        const th = el("div", { class: "thumbs" });
        x.figures.forEach((f) => {
          const url = authUrl(`${base}/file/figures/${f}`);
          th.append(el("a", { href: url, target: "_blank", title: f }, el("img", { src: url, alt: f, loading: "lazy" })));
        });
        card.append(th);
      }
      box.append(card);
    });
  }

  async function processUlog(name) {
    processing = true;
    document.querySelectorAll("#ulog-table button").forEach((b) => (b.disabled = true));
    setMsg($("#ulog-msg"), `Procesando ${name}… (ULog grandes: hasta ~1 min)`, "");
    try {
      const body = { ulog: name, notes: $("#ensayo-notes").value, checklist: store.get(ckKey(), {}), ...clockFields() };
      if ($("#ulog-target").value) body.ensayo = $("#ulog-target").value;
      const r = await api("POST", "/api/ulogs/" + profileId + "/process", body);
      setMsg($("#ulog-msg"), `${r.ensayo}: ${r.doublets} doublet(s), ${r.segundos} s, ZIP ${r.zip_mb} MB` +
        (r.avisos.length ? ` · ${r.avisos.length} aviso(s)` : ""), r.avisos.length ? "" : "ok");
    } catch (e) { setMsg($("#ulog-msg"), e.message, "err"); }
    processing = false;
    loadData();
  }

  $("#btn-ulogs-reload").addEventListener("click", loadData);
  $("#ulog-upload").addEventListener("change", async (ev) => {
    const f = ev.target.files[0]; ev.target.value = "";
    if (!f) return;
    setMsg($("#ulog-msg"), `Subiendo ${f.name} (${(f.size / 1e6).toFixed(1)} MB)…`, "");
    try {
      const r = await fetch(`/api/ulogs/${profileId}/upload?name=${encodeURIComponent(f.name)}`,
        { method: "POST", headers: { "X-Token": token, "Content-Type": "application/octet-stream" }, body: f });
      const d = await r.json().catch(() => ({}));
      if (!r.ok) throw new Error(d.detail || r.statusText);
      setMsg($("#ulog-msg"), `Subido: ${d.name} (${d.size_mb} MB)`, "ok");
      loadData();
    } catch (e) { setMsg($("#ulog-msg"), e.message, "err"); }
  });

  // ---------------------------------------------------------------- perfiles
  async function loadProfilesRaw() {
    try {
      const r = await api("GET", "/api/profiles/raw");
      $("#profiles-text").value = r.text; $("#profiles-path").textContent = r.path;
      setMsg($("#profiles-msg"), "", "");
    } catch (e) { setMsg($("#profiles-msg"), e.message, "err"); }
  }
  $("#btn-profiles-reload").addEventListener("click", loadProfilesRaw);
  $("#btn-profiles-save").addEventListener("click", async () => {
    try {
      await api("PUT", "/api/profiles/raw", { text: $("#profiles-text").value });
      setMsg($("#profiles-msg"), "Guardado (copia en config/.flightmode_bak/). Las terminales en ejecución no se reinician.", "ok");
      const keepTab = activeTab; await init(); showTab(keepTab);
    } catch (e) { setMsg($("#profiles-msg"), e.message, "err"); }
  });

  init();
})();

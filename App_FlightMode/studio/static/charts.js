/* Gráficas mínimas en canvas: una serie, bandas de fase, marcadores verticales,
   eje x lineal o logarítmico, cursor con tooltip. Colores desde tokens CSS. */
(function () {
  const css = (name) => getComputedStyle(document.documentElement).getPropertyValue(name).trim();

  function niceTicks(min, max, count) {
    const span = max - min || 1;
    const step0 = span / count;
    const mag = Math.pow(10, Math.floor(Math.log10(step0)));
    const step = [1, 2, 2.5, 5, 10].map((m) => m * mag).find((s) => s >= step0);
    const ticks = [];
    for (let v = Math.ceil(min / step) * step; v <= max + step * 1e-9; v += step) ticks.push(+v.toFixed(10));
    return ticks;
  }

  function fmt(v) {
    const a = Math.abs(v);
    if (a !== 0 && (a < 0.01 || a >= 1e4)) return v.toExponential(1);
    return +v.toFixed(a < 1 ? 3 : a < 10 ? 2 : 1) + "";
  }

  /**
   * opts: { points:[[x,y]], step:bool, xLog:bool, xMin, xMax, yMin, yMax,
   *         xLabel, yLabel, bands:[{x0,x1,label}], markers:[{x,label}],
   *         baseline:number, tip:HTMLElement, tipFmt:(x,y)=>html, compact:bool }
   */
  function draw(canvas, opts) {
    const dpr = window.devicePixelRatio || 1;
    const W = canvas.clientWidth, H = canvas.clientHeight;
    if (!W || !H) return;
    canvas.width = W * dpr; canvas.height = H * dpr;
    const ctx = canvas.getContext("2d");
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.clearRect(0, 0, W, H);

    const pts = opts.points || [];
    const compact = !!opts.compact;
    const pad = compact ? { l: 2, r: 2, t: 4, b: 4 } : { l: 52, r: 12, t: opts.bands ? 18 : 8, b: 34 };
    const xs = pts.map((p) => p[0]), ys = pts.map((p) => p[1]);
    let xMin = opts.xMin ?? Math.min(...xs), xMax = opts.xMax ?? Math.max(...xs);
    let yMin = opts.yMin ?? Math.min(...ys, opts.baseline ?? Infinity);
    let yMax = opts.yMax ?? Math.max(...ys, opts.baseline ?? -Infinity);
    if (!isFinite(xMin) || !isFinite(xMax)) { xMin = 0; xMax = 1; }
    if (!isFinite(yMin) || !isFinite(yMax)) { yMin = 0; yMax = 1; }
    if (yMax - yMin < 1e-9) { yMin -= 1; yMax += 1; }
    const yPad = (yMax - yMin) * 0.12; yMin -= yPad; yMax += yPad;
    const lx = (x) => (opts.xLog ? Math.log10(x) : x);
    const X = (x) => pad.l + ((lx(x) - lx(xMin)) / (lx(xMax) - lx(xMin))) * (W - pad.l - pad.r);
    const Y = (y) => pad.t + (1 - (y - yMin) / (yMax - yMin)) * (H - pad.t - pad.b);
    const invX = (px) => {
      const f = (px - pad.l) / (W - pad.l - pad.r);
      const v = lx(xMin) + f * (lx(xMax) - lx(xMin));
      return opts.xLog ? Math.pow(10, v) : v;
    };

    const cGrid = css("--grid"), cMuted = css("--muted"), cText2 = css("--text-2"), cSurf2 = css("--surface-2");
    ctx.font = "11px " + css("--sans");

    // bandas de fase
    (opts.bands || []).forEach((b, i) => {
      const x0 = X(Math.max(b.x0, xMin)), x1 = X(Math.min(b.x1, xMax));
      if (x1 <= x0) return;
      if (i % 2 === 1) { ctx.fillStyle = cSurf2; ctx.fillRect(x0, pad.t, x1 - x0, H - pad.t - pad.b); }
      ctx.fillStyle = cText2; ctx.textAlign = "center";
      const label = b.label;
      if (ctx.measureText(label).width < x1 - x0 - 4) ctx.fillText(label, (x0 + x1) / 2, pad.t - 5);
    });

    if (!compact) {
      // rejilla y ejes
      ctx.strokeStyle = cGrid; ctx.lineWidth = 1; ctx.fillStyle = cMuted;
      ctx.textAlign = "right"; ctx.textBaseline = "middle";
      niceTicks(yMin, yMax, 4).forEach((v) => {
        const y = Math.round(Y(v)) + 0.5;
        ctx.beginPath(); ctx.moveTo(pad.l, y); ctx.lineTo(W - pad.r, y); ctx.stroke();
        ctx.fillText(fmt(v), pad.l - 6, y);
      });
      ctx.textAlign = "center"; ctx.textBaseline = "top";
      const xt = opts.xLog
        ? [0.1, 0.2, 0.5, 1, 2, 5, 10, 20, 50, 100].filter((v) => v >= xMin && v <= xMax)
        : niceTicks(xMin, xMax, 8);
      xt.forEach((v) => ctx.fillText(fmt(v), X(v), H - pad.b + 5));
      if (opts.xLabel) { ctx.fillStyle = cText2; ctx.fillText(opts.xLabel, (pad.l + W - pad.r) / 2, H - 14); }
      if (opts.yLabel) {
        ctx.save(); ctx.translate(11, (pad.t + H - pad.b) / 2); ctx.rotate(-Math.PI / 2);
        ctx.fillStyle = cText2; ctx.textBaseline = "middle"; ctx.fillText(opts.yLabel, 0, 0); ctx.restore();
      }
    }

    // línea base (trim)
    if (opts.baseline !== undefined) {
      ctx.strokeStyle = cMuted; ctx.setLineDash([4, 4]);
      ctx.beginPath(); ctx.moveTo(pad.l, Y(opts.baseline)); ctx.lineTo(W - pad.r, Y(opts.baseline)); ctx.stroke();
      ctx.setLineDash([]);
    }

    // marcadores verticales
    (opts.markers || []).forEach((m) => {
      if (m.x < xMin || m.x > xMax) return;
      const x = Math.round(X(m.x)) + 0.5;
      ctx.strokeStyle = cText2; ctx.setLineDash([2, 3]);
      ctx.beginPath(); ctx.moveTo(x, pad.t); ctx.lineTo(x, H - pad.b); ctx.stroke(); ctx.setLineDash([]);
      ctx.fillStyle = cText2; ctx.textAlign = x > W - 80 ? "right" : "left"; ctx.textBaseline = "top";
      ctx.fillText(m.label, x + (ctx.textAlign === "left" ? 4 : -4), pad.t + 2 + (m.row || 0) * 13);
    });

    // serie
    if (pts.length) {
      ctx.strokeStyle = css("--series-1"); ctx.lineWidth = 2; ctx.lineJoin = "round";
      ctx.beginPath();
      pts.forEach(([x, y], i) => {
        if (i === 0) ctx.moveTo(X(x), Y(y));
        else {
          if (opts.step) ctx.lineTo(X(x), Y(pts[i - 1][1]));
          ctx.lineTo(X(x), Y(y));
        }
      });
      ctx.stroke();
    }

    // cursor
    const tip = opts.tip;
    if (!tip || compact) return;
    const valueAt = (x) => {
      if (!pts.length) return null;
      if (opts.step) { let v = pts[0][1]; for (const p of pts) { if (p[0] <= x) v = p[1]; else break; } return v; }
      let best = pts[0];
      for (const p of pts) if (Math.abs(p[0] - x) < Math.abs(best[0] - x)) best = p;
      return best[1];
    };
    const base = ctx.getImageData(0, 0, canvas.width, canvas.height);
    canvas.onmousemove = (e) => {
      const r = canvas.getBoundingClientRect();
      const px = e.clientX - r.left;
      if (px < pad.l || px > W - pad.r) { canvas.onmouseleave(); return; }
      const x = invX(px), y = valueAt(x);
      ctx.putImageData(base, 0, 0);
      ctx.strokeStyle = cMuted; ctx.lineWidth = 1;
      ctx.beginPath(); ctx.moveTo(px, pad.t); ctx.lineTo(px, H - pad.b); ctx.stroke();
      if (y !== null) {
        ctx.fillStyle = css("--series-1"); ctx.strokeStyle = css("--surface"); ctx.lineWidth = 2;
        ctx.beginPath(); ctx.arc(px, Y(y), 4.5, 0, 2 * Math.PI); ctx.fill(); ctx.stroke();
      }
      tip.innerHTML = opts.tipFmt ? opts.tipFmt(x, y) : `${fmt(x)} · ${fmt(y)}`;
      tip.style.display = "block";
      const tw = tip.offsetWidth;
      tip.style.left = Math.min(Math.max(px + 12, 0), W - tw) + "px";
      tip.style.top = canvas.offsetTop + 6 + "px";
    };
    canvas.onmouseleave = () => { ctx.putImageData(base, 0, 0); tip.style.display = "none"; };
  }

  window.Charts = { draw, fmt };
})();

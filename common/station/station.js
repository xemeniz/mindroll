// ===== STATION SKIN · fondo vivo, reacción al audio y los dos interruptores de Settings =====
// Va en <head>, antes del script del plugin: así engancha los eventos del plugin sin tocar su código.
(function () {
  const C = window.STATION_CFG || {};
  const P = C.prefix;                      // 'mr', 'mk', 'mo'…
  const S = { anim: true, react: true };   // los guarda el plugin como ajuste global
  let E = 0, target = 0, raf = 0, hitIdx = -1, hits = [], total = 0, lastK = -1;

  // ---- engancha los eventos del plugin (el puente JUCE admite varios oyentes; así no cambia nada del plugin) ----
  const be = window.__JUCE__ && window.__JUCE__.backend;
  if (be && be.addEventListener && !be.__station) {
    const orig = be.addEventListener.bind(be);
    be.addEventListener = (ev, fn) => orig(ev, v => { try { hook(ev, v); } catch (_) {} return fn(v); });
    be.__station = true;
  }

  function hook(ev, v) {
    if (!v) return;
    if (ev === P + 'Settings') {
      if ('anim' in v) S.anim = !!v.anim;
      if ('react' in v) S.react = !!v.react;
      apply();
      return;
    }
    if (!S.react) return;
    if (C.react === 'rise' && ev === 'mrState') {
      const lv = Array.isArray(v.lv) ? Math.max(0, ...v.lv) : 0, r = +v.rise || 0;
      target = Math.min(1, r * 0.75 + lv * 0.35 * (r > 0.01 ? 1 : 0.4));
      kick();
    } else if (C.react === 'key' && ev === 'mkHeld') {
      if (Array.isArray(v.notes) && v.notes.length) { E = Math.max(E, 0.85); kick(); }
    } else if (C.react === 'roll') {
      if (ev === 'moPlan' && Array.isArray(v.hits)) { total = +v.total || 0; hits = v.hits.map(h => h[0]); hitIdx = -1; }
      if (ev === 'moState') {
        const playing = !!v.prev, pos = +v.pos || 0;
        target = playing ? pos * pos * 0.6 : 0;
        if (playing && total && hits.length) {
          const t = pos * total; let i = hitIdx;
          while (i + 1 < hits.length && hits[i + 1] <= t) i++;
          if (i > hitIdx) { E = Math.max(E, 0.45 + 0.5 * pos); hitIdx = i; }
        } else hitIdx = -1;
        kick();
      }
    } else if (C.react === 'breath' && ev === 'brState') {
      if (typeof v.gr === 'number') target = Math.min(1, v.gr * 0.7);
      if (typeof v.kicks === 'number') { if (lastK >= 0 && v.kicks > lastK) E = Math.max(E, 0.9); lastK = v.kicks; }
      kick();
    } else if (C.react === 'verse' && ev === 'mvState') {
      if (typeof v.swell === 'number') target = Math.min(1, v.swell);
      kick();
    }
  }

  // ---- energía suave: un solo bucle que se para solo cuando no hay nada que mover ----
  function kick() { if (!raf && !document.hidden) raf = requestAnimationFrame(step); }
  let last = 0;
  function step(ts) {
    raf = 0;
    if (ts - last >= 33) {            // máx. 30 fps
      last = ts;
      E = E > target ? E + (target - E) * 0.12 : E + (target - E) * 0.35;
      paint();
    }
    if (Math.abs(E - target) > 0.002 || target > 0.002) kick();
  }
  function paint() {
    const e = S.react ? E : 0;
    document.querySelectorAll('#st-bg .w').forEach((w, k) => {
      w.style.transform = 'scale(' + (1 + e * (0.22 - k * 0.05)).toFixed(3) + ')';
      w.style.opacity = (0.75 + e * 0.25).toFixed(3);
    });
  }

  function apply() {
    document.documentElement.classList.toggle('st-still', !S.anim || document.hidden);
    if (!S.react) { E = 0; target = 0; paint(); }
    paintRows();
  }
  document.addEventListener('visibilitychange', () => { apply(); if (!document.hidden) kick(); });

  // ---- Settings: dos interruptores (Animated background / React to audio) ----
  function emit(o) { try { be && be.emitEvent(P + 'Settings', o); } catch (_) {} }
  function paintRows() {
    [['anim', 'st-anim'], ['react', 'st-react']].forEach(([k, id]) => {
      const seg = document.getElementById(id); if (!seg) return;
      seg.querySelectorAll('button').forEach(b => b.classList.toggle('on', (b.dataset.v === '1') === S[k]));
    });
  }
  function build() {
    // fondo
    const bg = document.createElement('div'); bg.id = 'st-bg'; bg.setAttribute('aria-hidden', 'true');
    (C.blobs || []).forEach((b, k) => {
      const w = document.createElement('div'); w.className = 'w w' + (k + 1);
      Object.assign(w.style, { left: b[0], top: b[1], width: b[2], height: b[3] });
      w.appendChild(document.createElement('i')); bg.appendChild(w);
    });
    document.body.insertBefore(bg, document.body.firstChild);
    // filas de Settings, justo debajo del tema
    const theme = document.getElementById('theme'), row = theme && theme.closest('.seti');
    if (row) {
      const box = document.createElement('div');
      box.innerHTML = '<h3>BACKGROUND</h3>' +
        '<div class="st-row"><div class="seg" id="st-anim"><button data-v="1">ON</button><button data-v="0">OFF</button></div><span>Animated background</span></div>' +
        '<div class="st-row"><div class="seg" id="st-react"><button data-v="1">ON</button><button data-v="0">OFF</button></div><span>React to audio</span></div>';
      row.after(...box.childNodes);
      [['anim', 'st-anim'], ['react', 'st-react']].forEach(([k, id]) => document.getElementById(id).addEventListener('click', e => {
        const b = e.target.closest('button'); if (!b) return;
        S[k] = b.dataset.v === '1'; apply(); emit({ [k]: S[k] });
      }));
    }
    apply();
  }
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', build); else build();
})();

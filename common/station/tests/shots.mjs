// STATION · capturas y comprobaciones comunes de la skin: node shots.mjs PLUGIN ui/index.html OUT ALTO_WEB
import { chromium } from '/opt/npm-tools/node_modules/playwright/index.mjs';
import path from 'node:path';
const [plugin, file, out, hWeb] = process.argv.slice(2);
const P = { rise: 'mr', key: 'mk', roll: 'mo', breath: 'br', verse: 'mv' }[plugin];
let fails = 0; const ok = (c, m) => { if (!c) { fails++; console.log('  FALLO: ' + m); } else console.log('  ok: ' + m); };
const browser = await chromium.launch();
const page = await browser.newPage({ viewport: { width: 1038, height: +hWeb }, deviceScaleFactor: 2 });
const errors = []; page.on('pageerror', e => errors.push(e.message)); page.on('console', m => { if (m.type() === 'error') errors.push(m.text()); });
await page.addInitScript(() => {
  window.__sent = []; window.__ls = {};
  window.__JUCE__ = { backend: { emitEvent: (e, o) => window.__sent.push([e, JSON.parse(JSON.stringify(o || {}))]), addEventListener: (e, f) => { window.__ls[e] = f; } } };
  window.__fire = (e, v) => window.__ls[e] && window.__ls[e](v);
});
await page.goto('file://' + path.resolve(file)); await page.waitForTimeout(400);
const fire = (e, v) => page.evaluate(([e, v]) => window.__fire(e, v), [e, v]);
await fire(P + 'Settings', { theme: 'dark', anim: true, react: true });
if (plugin === 'key') {
  const wave = Array.from({ length: 300 }, (_, i) => Math.exp(-i / 70) * (0.4 + 0.6 * Math.abs(Math.sin(i * 0.7))));
  await fire('mkSample', { loaded: true, name: 'stab_kettama_04', wave, det: { kind: 2, pc: 6, cents: 4, conf: 0.9, chord: 'm' }, tune: { pc: 6, cents: 4, manual: false }, dur: 0.9 });
}
if (plugin === 'roll') {
  const hits = []; { let t = 0; while (t < 8) { const r = 0.5 * Math.pow(32, 0.2 + 0.65 * t / 8); const len = Math.min(1 / r, 8 - t); hits.push([t, len, 0.35 + 0.65 * t / 8, 5 * (t / 8) ** 2, 0, r]); t += len; } }
  await fire('moState', { p: { len: 2, sstart: 0, send: 1, gate0: 0.35, gate1: 1, pitch: 5, filter: 0.5, reverse: false, sbpm: 124 }, cap: 0, prev: 0, pos: 0, bpm: 126 });
  await fire('moPlan', { total: 8, bpm: 126, hits, use: 0.62, line: [[0, 0.2], [0.55, 0.36], [1, 0.85]] });
  await fire('moSource', { loaded: true, name: 'hey_chop', dur: 0.8, wave: Array.from({ length: 240 }, (_, i) => Math.min(1, i / 8) * Math.exp(-i / 120)) });
}
if (plugin === 'breath') {
  await fire('brCurveIn', { pts: [[0, 0, 0], [0.04, 0, -0.55], [0.6, 1, 0], [1, 1, 0]] });
  await fire('brState', { p: { mode: 0, depth: 1, auto: 1, len: 250, sens: 0.5, look: 0, smooth: 0.2, mix: 1, shape: 0, sbpm: 124 }, gr: 0.4, ph: 0.3, kicks: 3, sc: true, fb: false, bpm: 126,
    env: Array.from({ length: 192 }, (_, i) => Math.exp(-i / 18)), inst: [{ name: 'Bass', me: true, gr: 0.4, mode: 'Kick', depth: 100, sc: true }, { name: 'Pads', me: false, gr: 0.2, mode: '1/4', depth: 70, sc: false }] });
}
if (plugin === 'verse') {
  const fx = Array.from({ length: 480 }, (_, i) => { const t = i / 480; return t < 0.25 ? Math.pow(t / 0.25, 2) * 0.5 : 0.25 * Math.abs(Math.sin(i * 0.3)); });
  const vox = Array.from({ length: 480 }, (_, i) => { const t = i / 480; return t > 0.25 && t < 0.62 ? 0.5 + 0.5 * Math.abs(Math.sin(i * 0.21)) : 0; });
  await fire('mvSource', { loaded: true, name: 'vocal_take3', dur: 7.7, wave: [] });
  await fire('mvPlan', { ok: true, fx, vox, phrases: [[0.25, 0.62]], pre: 0.25, beats: 24, bpm: 124 });
  await fire('mvState', { p: { swell: 2, size: 0.7, tone: 0.5, width: 0.7, depth: 0.55, duck: 0.5, mix: 0.6, out: 0, verb: 1, echo: 1, chops: 0, shimmer: 0, preset: 0, sbpm: 124 }, cap: 0, prev: 0, pos: 0, bpm: 124, swell: 0 });
}
if (plugin === 'rise') {
  const p = { rise: 0.35, preset: 2, bypass: false, limiter: true, output: 0, loop: false, loopdiv: 3, pitch: false, pitchst: 0, stereo: true, stmin: 0.7 };
  ['hpf','dly','rvb','nse','ptc','shp','flg','pmp','chr'].forEach((m, k) => { p['on_' + m] = '111000000'[k] === '1'; p['pw_' + m] = 1; });
  await fire('mrState', { p, lv: [0.5, 0.8, 0.3, 0, 0, 0, 0, 0.2], rise: 0.35, looping: false, bpm: 126 });
}
await page.waitForTimeout(300);
// skin
const st = await page.evaluate(() => ({ bg: !!document.querySelector('#st-bg .w i'), logo: (document.querySelector('header .logo b') || {}).textContent,
  font: getComputedStyle(document.querySelector('header .logo b')).fontFamily, img: getComputedStyle(document.documentElement).backgroundImage }));
ok(st.bg, 'manchas del fondo');
ok(/^(RISE|KEY|ROLL|BREATH|VERSE)$/.test(st.logo), 'nombre STATION en el logo (' + st.logo + ')');
ok(st.font.includes('Unbounded'), 'logo en Unbounded');
ok(st.img.includes('station-bg.jpg'), 'fondo con el JPG de STATION');
const fontsOk = await page.evaluate(async () => { await document.fonts.ready; return ['800 20px Unbounded', '500 12px "JetBrains Mono"', '600 12px Nunito'].map(f => document.fonts.check(f)); });
ok(fontsOk.every(Boolean), 'fuentes embebidas cargadas ' + fontsOk);
await page.screenshot({ path: out + '-dark.png' });
// Settings: interruptores
await page.click('#gear'); await page.waitForTimeout(250);
ok(await page.isVisible('#st-anim') && await page.isVisible('#st-react'), 'Settings tiene Animated background y React to audio');
await page.screenshot({ path: out + '-settings.png' });
await page.evaluate(() => { window.__sent = []; });
await page.click('#st-anim button[data-v="0"]');
let s = await page.evaluate(() => window.__sent);
ok(s.some(([e, o]) => e === P + 'Settings' && o.anim === false), 'apagar el movimiento avisa al plugin');
ok(await page.evaluate(() => document.documentElement.classList.contains('st-still')), 'con el movimiento apagado las manchas se paran');
await page.click('#st-react button[data-v="0"]');
s = await page.evaluate(() => window.__sent);
ok(s.some(([e, o]) => e === P + 'Settings' && o.react === false), 'apagar la reacción avisa al plugin');
await fire(P + 'Settings', { anim: true, react: true });
ok(!(await page.evaluate(() => document.documentElement.classList.contains('st-still'))), 'el plugin vuelve a encender el movimiento');
ok((await page.locator('#st-react button.on').getAttribute('data-v')) === '1', 'el interruptor refleja lo guardado');
await page.keyboard.press('Escape'); await page.evaluate(() => { const m = document.getElementById('modal'); m && m.classList.remove('show'); });
// reacción
if (plugin === 'key') await fire('mkHeld', { notes: [60, 63, 67] });
if (plugin === 'rise') await fire('mrState', { lv: [1, 1, 1, 1, 0, 0, 0, 1], rise: 0.9, looping: false, bpm: 126 });
if (plugin === 'verse') { await fire('mvState', { cap: 0, prev: 1, pos: 0.3, bpm: 124, swell: 0.9 }); }
if (plugin === 'breath') { await fire('brState', { gr: 0.8, kicks: 4 }); await page.waitForTimeout(60); await fire('brState', { gr: 0.8, kicks: 5 }); }
if (plugin === 'roll') { for (const pos of [0.5, 0.7, 0.9]) { await fire('moState', { cap: 0, prev: 1, pos, bpm: 126 }); await page.waitForTimeout(60); } }
await page.waitForTimeout(250);
const sc = await page.evaluate(() => document.querySelector('#st-bg .w').style.transform);
ok(/scale\(1\.\d*[1-9]/.test(sc), 'el fondo reacciona al audio (' + sc + ')');
// tema claro
await fire(P + 'Settings', { theme: 'light' }); await page.waitForTimeout(200);
ok((await page.evaluate(() => getComputedStyle(document.documentElement).backgroundImage)).includes('station-bg-light.jpg'), 'tema claro con su fondo');
await page.screenshot({ path: out + '-light.png' });
ok(errors.length === 0, 'sin errores de JavaScript ' + JSON.stringify(errors));
await browser.close();
console.log(fails ? '\n' + fails + ' FALLOS' : '\nSTATION OK'); process.exit(fails ? 1 : 0);

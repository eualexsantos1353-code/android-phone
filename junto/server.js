// Lumen, "Assistir junto": salas na memoria. Guarda so o titulo, o ponto do filme e o nome de quem entrou.
// O video nao passa por aqui: cada celular toca pela propria fonte.
'use strict';
const http = require('http'), crypto = require('crypto');
const HOLD = +process.env.HOLD_MS || 20000, GONE = 45000, WAIT = 45000, WAIT_OPEN = 90000, EMPTY = 10 * 60000, OLD = 12 * 3600000;
const rooms = new Map(), hits = new Map();
const now = () => Date.now(), str = (s, n) => typeof s === 'string' ? s.replace(/[\u0000-\u001f]/g, ' ').trim().slice(0, n) : '';
const num = x => Number.isFinite(+x) ? Math.min(Math.max(+x, 0), 200000) : 0;
function limit(ip, what, max, ms) { const k = what + ip, t = now(), h = hits.get(k); if (!h || t > h.until) { hits.set(k, { n: 1, until: t + ms }); return true; } return ++h.n <= max; }
const cur = r => r.run ? r.pos + (now() - r.at) / 1000 : r.pos;
const place = (r, p) => { r.pos = p; r.at = now(); };
const holding = (r, t) => [...r.m.values()].filter(m => m.st === 'load' && t - m.since < m.max);
function settle(r) { const run = r.play && !!r.t && !holding(r, now()).length; if (run !== r.run) { place(r, cur(r)); r.run = run; return true; } return false; }
function wake(r) { r.v++; for (const w of [...r.w]) w(); }
function event(r, kind, m) { r.ev = { n: r.ev.n + 1, kind, name: m.name, id: m.id }; }
function view(r, me) { const t = now(); return { v: r.v, room: r.code, t: r.t, play: r.play, run: r.run, pos: cur(r), ev: { n: r.ev.n, kind: r.ev.kind, name: r.ev.name, mine: r.ev.id === me }, m: [...r.m.values()].map(m => ({ name: m.name, st: m.st === 'load' && t - m.since >= m.max ? 'slow' : m.st, me: m.id === me })) }; }
function drop(r, id) { const m = r.m.get(id); if (!m) return; r.m.delete(id); event(r, 'leave', m); if (!r.m.size) r.emptyAt = now(); settle(r); wake(r); }
function add(r, b) { let m = r.m.get(b.me); if (!m) { if (r.m.size >= 12) return null; m = { id: b.me, name: str(b.name, 32) || 'Alguém', st: r.t ? 'load' : 'out', since: now(), max: WAIT_OPEN, seen: now(), q: 0 }; r.m.set(b.me, m); event(r, 'join', m); settle(r); wake(r); } m.seen = now(); return m; }
function act(r, m, b) {
  if (b.q !== undefined) { if (+b.q <= m.q) return; m.q = +b.q || 0; }
  const p = num(b.pos);
  if (b.do === 'st') { const st = ['ok', 'load', 'out'].includes(b.st) ? b.st : 'out'; if (st === m.st) return; if (st === 'load') { m.since = now(); m.max = m.st === 'out' ? WAIT_OPEN : WAIT; } m.st = st; settle(r); wake(r); return; }
  if (b.do === 'title') { const t = b.t || {}, n = { type: str(t.type, 15), id: str(t.id, 100), vid: str(t.vid, 140), name: str(t.name, 120), line: str(t.line, 80) }; if (!n.id || !n.type) return;
    if (r.t && r.t.id === n.id && r.t.vid === n.vid) return; r.t = n; r.play = b.play !== false; place(r, p); m.st = 'ok'; const t0 = now(); for (const o of r.m.values()) if (o !== m) { o.st = 'load'; o.since = t0; o.max = WAIT_OPEN; } r.run = false; settle(r); event(r, 'title', m); wake(r); return; }
  if (!r.t) return;
  if (b.do === 'play' || b.do === 'pause') { const on = b.do === 'play'; place(r, p); r.play = on; r.run = on && r.run; settle(r); event(r, b.do, m); wake(r); }
  else if (b.do === 'seek') { place(r, p); event(r, 'seek', m); wake(r); } }
setInterval(() => { const t = now(); for (const r of rooms.values()) { for (const m of [...r.m.values()]) if (t - m.seen > GONE) drop(r, m.id); if (settle(r)) wake(r); if ((!r.m.size && t - r.emptyAt > EMPTY) || t - r.born > OLD) { rooms.delete(r.code); wake(r); } } if (hits.size > 5000) for (const [k, h] of hits) if (t > h.until) hits.delete(k); }, 1000);
const esc = s => s.replace(/[&<>"']/g, c => '&#' + c.charCodeAt(0) + ';');
function page(code, r) { const link = 'intent://junto/' + code + '#Intent;scheme=lumen;package=app.lumen.phone;end'; return `<!doctype html><html lang="pt-BR"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Assistir junto no Lumen</title><style>body{margin:0;min-height:100vh;display:flex;flex-direction:column;align-items:center;justify-content:center;background:#0c0b11;color:#fff;font:17px/1.5 system-ui,sans-serif;text-align:center;padding:24px;box-sizing:border-box}h1{font-size:28px;margin:0 0 8px}p{color:#bdb8cc;margin:0 0 24px;max-width:22em}b{display:block;font-size:44px;letter-spacing:6px;margin:8px 0 28px}a{background:#fff;color:#0e0c14;font-weight:700;text-decoration:none;padding:16px 34px;border-radius:40px}</style><h1>Assistir junto</h1>` + (r ? `<p>${r.t ? esc(r.t.name) : 'A sala está aberta, esperando o filme'}</p><b>${code}</b><a href="${link}">Abrir no Lumen</a><p style="margin-top:28px">Se não abrir, entre no Lumen, toque em Buscar, depois em Entrar numa sala, e digite o código.</p>` : '<p>Essa sala não existe mais. Peça um convite novo.</p>') + '</html>'; }
http.createServer((q, s) => {
  const u = new URL(q.url, 'http://x'), ip = String(q.headers['x-forwarded-for'] || q.socket.remoteAddress).split(',')[0].trim();
  const out = (st, o) => { if (s.writableEnded) return; const b = typeof o === 'string' ? o : JSON.stringify(o); s.writeHead(st, { 'Content-Type': typeof o === 'string' ? 'text/html; charset=utf-8' : 'application/json', 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff', 'Referrer-Policy': 'no-referrer' }); s.end(b); };
  const find = code => { const r = rooms.get(code); if (!r && !limit(ip, 'miss', 30, 600000)) { out(429, { e: 'many' }); return null; } if (!r) out(404, { e: 'none' }); return r; };
  if (u.pathname === '/ok' || u.pathname === '/') return out(200, { ok: 1 });
  let k = u.pathname.match(/^\/(\d{6})$/); if (k && q.method === 'GET') { const r = rooms.get(k[1]); if (!r && !limit(ip, 'miss', 30, 600000)) return out(429, 'Muitas tentativas'); return out(r ? 200 : 404, page(k[1], r)); }
  k = u.pathname.match(/^\/r\/(\d{6})\/w$/);
  if (k && q.method === 'GET') { const r = find(k[1]); if (!r) return; const me = u.searchParams.get('me') || '', m = r.m.get(me), since = +u.searchParams.get('since') || 0; if (!m) return out(410, { e: 'out' }); m.seen = now(); if (r.v > since) return out(200, view(r, me));
    let t; const done = () => { clearTimeout(t); r.w.delete(done); m.seen = now(); rooms.has(r.code) ? out(200, view(r, me)) : out(404, { e: 'none' }); }; t = setTimeout(done, HOLD); r.w.add(done); s.on('close', () => { clearTimeout(t); r.w.delete(done); }); return; }
  if (q.method !== 'POST') return out(404, { e: 'none' });
  let body = '', big = false; q.on('data', d => { body += d; if (body.length > 4096 && !big) { big = true; out(413, { e: 'big' }); q.destroy(); } }); q.on('end', () => { if (big) return; let b; try { b = JSON.parse(body); } catch { return out(400, { e: 'json' }); } if (!b || typeof b.me !== 'string' || !/^[0-9a-f]{16}$/.test(b.me)) return out(400, { e: 'me' });
    if (u.pathname === '/new') { if (!limit(ip, 'new', 30, 3600000)) return out(429, { e: 'many' }); if (rooms.size >= 500) return out(503, { e: 'full' }); let code; do code = String(crypto.randomInt(100000, 1000000)); while (rooms.has(code)); const r = { code, v: 1, t: null, play: false, run: false, pos: 0, at: now(), ev: { n: 0, kind: '', name: '', id: '' }, m: new Map(), w: new Set(), born: now(), emptyAt: now() }; rooms.set(code, r); add(r, b); return out(200, view(r, b.me)); }
    const k = u.pathname.match(/^\/r\/(\d{6})$/); if (!k) return out(404, { e: 'none' }); const r = find(k[1]); if (!r) return;
    if (b.do === 'leave') { drop(r, b.me); return out(200, { ok: 1 }); }
    if (b.do !== 'join' && !r.m.has(b.me)) return out(410, { e: 'out' }); const m = add(r, b); if (!m) return out(409, { e: 'full' }); if (b.do !== 'join') act(r, m, b); out(200, view(r, b.me)); });
}).listen(process.env.PORT || 10000, '0.0.0.0', () => console.log('lumen-junto no ar'));

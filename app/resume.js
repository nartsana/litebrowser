// Long videos go on from where they were left. Kept only on this computer, the last 200 of them.
(() => {
  const LONG = 300, tried = new Set();
  const key = () => {
    const u = new URL(location.href), v = /(^|\.)youtube(-nocookie)?\.com$/.test(u.hostname) && (u.searchParams.get('v') || (u.pathname.match(/^\/embed\/([\w-]{11})/) || [])[1]);
    if (v) return 'yt:' + v;
    for (const k of [...u.searchParams.keys()]) if (/^(utm_|fbclid|yclid|gclid|t$|start$)/.test(k)) u.searchParams.delete(k);
    return (u.host + u.pathname + u.search).slice(0, 300);
  };
  const good = v => v.duration > LONG && isFinite(v.duration);
  const get = () => new Promise(r => chrome.storage.local.get({ resume: true, pos: {} }, r));
  const clock = s => { s = Math.floor(s); const h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60, p = n => String(n).padStart(2, '0'); return (h ? h + ':' + p(m) : m) + ':' + p(s % 60); };
  let last = 0;
  const save = async v => {
    if (!chrome.runtime?.id || !good(v) || v.currentTime < 60) return;
    const k = key(), t = Math.floor(v.currentTime), d = Math.round(v.duration), s = await get();
    if (!s.resume) return;
    if (d - t < 60) { if (!s.pos[k]) return; delete s.pos[k]; } else s.pos[k] = { t, d, at: Date.now() };
    const all = Object.keys(s.pos);
    if (all.length > 200) all.sort((a, b) => s.pos[a].at - s.pos[b].at).slice(0, all.length - 200).forEach(x => delete s.pos[x]);
    chrome.storage.local.set({ pos: s.pos });
  };
  const toast = (v, t) => {
    const b = document.createElement('div'); b.style.cssText = 'all:initial;position:fixed;left:16px;top:16px;z-index:2147483646';
    const r = b.attachShadow({ mode: 'closed' });
    r.innerHTML = '<style>div{display:flex;gap:14px;align-items:center;padding:11px 15px;border-radius:9px;background:#171c19;color:#e8ece8;font:15px "Segoe UI",Tahoma,sans-serif;box-shadow:0 2px 12px rgba(0,0,0,.35)}button{border:0;background:none;color:#6cc39a;font:inherit;text-decoration:underline;cursor:pointer}</style><div><span></span><button>С начала</button></div>';
    r.querySelector('span').textContent = 'Продолжаем с ' + clock(t);
    r.querySelector('button').onclick = e => { e.stopPropagation(); v.currentTime = 0; b.remove(); };
    const fs = document.fullscreenElement; (fs && fs.tagName !== 'VIDEO' ? fs : document.documentElement).append(b);
    setTimeout(() => b.remove(), 8000);
  };
  // media events do not bubble, but they can be caught on the way down
  document.addEventListener('playing', async e => {
    const v = e.target, k = key(), id = k + '|' + Math.round(v.duration);
    if (!(v instanceof HTMLVideoElement) || !good(v) || tried.has(id)) return;
    tried.add(id);
    if (v.currentTime > 15 || /[?&#](t|start)=/.test(location.href)) return;   // the site or the link has chosen the place
    const s = await get(), p = s.resume && s.pos[k];
    if (p && Math.abs(p.d - v.duration) < 3 && v.currentTime < 20) { v.currentTime = Math.max(0, p.t - 5); toast(v, Math.max(0, p.t - 5)); }
  }, true);
  document.addEventListener('timeupdate', e => { const n = Date.now(); if (n - last > 20000 && e.target instanceof HTMLVideoElement && !e.target.paused) { last = n; save(e.target); } }, true);
  document.addEventListener('pause', e => { if (e.target instanceof HTMLVideoElement) save(e.target); }, true);
})();

// Break reminder: counts how long videos have been playing (on any site) and stops for a rest.
(() => {
  if (window === top) LB.get().then(s => { if (s.zoomed) chrome.runtime.sendMessage('zoom').catch(() => {}); });
  const STEP = 20000, GAP = 5 * 60000, MIN = 60000;
  let box = null, video = null, timer = 0;
  const playing = () => [...document.querySelectorAll('video')].find(v => !v.paused && !v.ended && !v.muted && v.volume > 0 && v.readyState > 2 && !(v.duration < 60));
  const words = min => {
    const pl = (n, a, b, c) => n + ' ' + (n % 10 === 1 && n % 100 !== 11 ? a : n % 10 >= 2 && n % 10 <= 4 && (n % 100 < 12 || n % 100 > 14) ? b : c);
    const h = Math.floor(min / 60), m = min % 60;
    return [h && pl(h, 'час', 'часа', 'часов'), (m || !h) && pl(m, 'минуту', 'минуты', 'минут')].filter(Boolean).join(' ');
  };
  const put = o => { try { chrome.storage.local.set(o); } catch {} };

  const tick = async () => {
    if (box) return;
    const v = playing();
    if (!v || !chrome.runtime?.id) return;
    const s = await new Promise(r => chrome.storage.local.get({ ...LB.def, watch: { ms: 0, total: 0, last: 0 } }, r));
    const rest = s.restOn ? +s.rest : 0, now = Date.now(); let w = s.watch;
    if (!rest) return;
    if (now - w.last > GAP || now < w.last) w = { ms: 0, total: 0, last: now - STEP };  // a rest has already happened
    const add = Math.min(now - w.last, STEP * 1.5);
    if (add < STEP * 0.7) return;                                                    // another tab has just counted
    w = { ms: w.ms + add, total: w.total + add, last: now };
    if (w.ms >= rest * MIN) { w.ms = 0; put({ watch: w }); show(v, Math.round(w.total / MIN)); }
    else put({ watch: w });
  };

  const close = play => {
    clearInterval(timer); if (box) box.remove(); box = null;
    if (play && video) video.play().catch(() => {});
  };
  const show = (v, min) => {
    video = v; v.pause();
    const fs = document.fullscreenElement;
    if (fs && fs.tagName === 'VIDEO') document.exitFullscreen().catch(() => {});
    box = document.createElement('div');
    box.style.cssText = 'all:initial;position:fixed;inset:0;z-index:2147483647';
    const r = box.attachShadow({ mode: 'closed' });
    r.innerHTML = `<style>
      .b{position:fixed;inset:0;display:flex;align-items:center;justify-content:center;padding:16px;background:rgba(15,20,17,.82);font:17px/1.45 "Segoe UI",Tahoma,sans-serif;color:#1f2a24}
      .c{width:440px;max-width:100%;box-sizing:border-box;padding:28px;border-radius:12px;background:#fff;text-align:center}
      h1{margin:0 0 10px;font-size:24px;line-height:1.25}p{margin:0 0 22px;color:#4d5a52}
      button{display:block;width:100%;margin-top:10px;padding:13px;border:1px solid #c9d0c7;border-radius:8px;background:#fff;color:#1f2a24;font:inherit;cursor:pointer}
      button:last-child:not(.m){border:0;margin-top:6px;padding:8px;color:#5d6a62;font-size:15px;text-decoration:underline}button.m{border-color:#1d6b4a;background:#1d6b4a;color:#fff}button:focus-visible{outline:3px solid #6cc39a}
      </style><div class="b"><div class="c" role="dialog" aria-modal="true" aria-labelledby="h"><h1 id="h"></h1><p></p><div class="k"></div></div></div>`;
    const $ = q => r.querySelector(q);
    const buttons = list => { $('.k').textContent = ''; list.forEach(([t, f], i) => { const b = document.createElement('button'); b.textContent = t; b.onclick = f; if (!i) b.className = 'm'; $('.k').append(b); if (!i) b.focus(); }); };
    // keys must not reach the player behind the card
    for (const e of ['keydown', 'keyup', 'keypress', 'click', 'dblclick', 'mousedown']) box.addEventListener(e, x => x.stopPropagation());
    $('h1').textContent = 'Пора сделать перерыв';
    $('p').textContent = `Вы смотрите уже ${words(min)}. Видео на паузе. Встаньте, пройдитесь и дайте глазам отдохнуть.`;
    buttons([
      ['Отдохнуть 5 минут', () => {
        let left = 300; const end = Date.now() + left * 1000;
        $('h1').textContent = 'Отдыхаем';
        const draw = () => {
          left = Math.max(0, Math.round((end - Date.now()) / 1000));
          $('p').textContent = left ? `Осталось ${Math.floor(left / 60)}:${String(left % 60).padStart(2, '0')}` : 'Перерыв закончился, можно смотреть дальше.';
          if (!left) { clearInterval(timer); put({ watch: { ms: 0, total: 0, last: 0 } }); }
        };
        draw(); timer = setInterval(draw, 1000);
        buttons([['Продолжить видео', () => close(true)]]);
      }],
      ['Напомнить через 10 минут', async () => {
        const s = await LB.get();
        chrome.storage.local.get('watch', x => put({ watch: { ...x.watch, ms: Math.max(0, s.rest - 10) * MIN, last: Date.now() } }));
        close(true);
      }],
      ['Смотреть дальше', () => close(true)],
      ['Больше не напоминать', () => { put({ restOn: false }); close(true); }],
    ]);
    (fs && fs.tagName !== 'VIDEO' ? fs : document.documentElement).append(box);
    $('button').focus();
  };
  setInterval(tick, STEP);
})();

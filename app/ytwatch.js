// Watches whether the video really plays. If it hangs: first the page without our changes, then the other ways one by one.
(() => {
  if (window !== top) return;
  const WAYS = 14, KEY = 'lb-watch';
  const read = () => { try { return JSON.parse(sessionStorage.getItem(KEY)) || { step: 0 }; } catch { return { step: 0 }; } };
  const write = s => { try { sessionStorage.setItem(KEY, JSON.stringify(s)); } catch {} };
  const ask = m => new Promise(r => { try { chrome.runtime.sendMessage(m, x => r(chrome.runtime.lastError ? 0 : x)); } catch { r(0); } });
  const isPlain = () => { try { return Date.now() - localStorage.getItem('lb-plain') < 7 * 864e5; } catch { return false; } };
  if (isPlain()) ask('plain');

  let bar = null, wait = 0, good = 0, last = 0, busy = false, id = '';
  const show = (text, ...b) => {
    if (bar) bar.remove();
    bar = document.createElement('div'); bar.style.cssText = 'all:initial;position:fixed;left:50%;bottom:24px;transform:translateX(-50%);z-index:2147483646;max-width:92vw';
    const r = bar.attachShadow({ mode: 'closed' });
    r.innerHTML = '<style>div{display:flex;flex-wrap:wrap;gap:6px 18px;align-items:center;max-width:640px;padding:13px 18px;border-radius:10px;background:#171c19;color:#e8ece8;font:15px/1.4 "Segoe UI",Tahoma,sans-serif;box-shadow:0 2px 14px rgba(0,0,0,.4)}span{overflow-wrap:anywhere}button{border:0;padding:0;background:none;color:#6cc39a;font:inherit;text-decoration:underline;cursor:pointer}</style><div role="status"><span></span></div>';
    r.querySelector('span').textContent = text;
    for (const [t, f] of b) { const e = document.createElement('button'); e.textContent = t; e.onclick = f; r.querySelector('div').append(e); }
    document.documentElement.append(bar);
  };
  const hide = () => { if (bar) bar.remove(); bar = null; };
  const stop = () => { write({ step: 0, off: true }); hide(); };
  const server = () => { const l = performance.getEntriesByType('resource').filter(e => /googlevideo\.com\/videoplayback/.test(e.name)).pop(); try { return new URL(l.name).hostname; } catch { return 'нет запросов к видеосерверу'; } };

  const stuck = async () => {
    const s = read();
    if (s.off || busy) return;
    busy = true;
    if (s.step === 0) {
      write({ step: 1 });
      if (!isPlain() && !document.documentElement.hasAttribute('data-lb-nofilter')) {
        show('Видео не загружается. Пробую без фильтра рекламы…', ['Остановить', stop]);
        try { localStorage.setItem('lb-plain', Date.now()); } catch {}
        await ask('plain');
        return setTimeout(() => { if (!read().off) location.reload(); }, 1200);
      }
      s.step = 1;
    }
    if (s.step > WAYS) {
      write({ step: 0, off: true });
      return show('Видео не загрузилось ни одним способом. Сфотографируйте это сообщение: ' + server() + ', состояние ' + (document.querySelector('#movie_player video') || {}).readyState + '.',
        ['Начать заново', () => { write({ step: 0 }); location.reload(); }], ['Закрыть', hide]);
    }
    show(`Видео не загружается. Пробую способ ${s.step} из ${WAYS}…`, ['Остановить', stop]);
    if (await ask('next') === 'vpn') {
      write({ step: 0, off: true });
      return show('Видео не загружается, а подключением управляет плагин VPN. Смените в нём страну или выключите плагин и обновите страницу: тогда браузер подберёт способ сам.', ['Закрыть', hide]);
    }
    if (read().off) return;
    write({ step: s.step + 1 }); location.reload();
  };
  const works = () => {
    const s = read();
    if (s.step > 1) { try { localStorage.removeItem('lb-plain'); } catch {} ask('filter'); }   // the filter was not the reason
    if (s.step) { write({ step: 0 }); show(s.step > 1 ? 'Видео пошло. Способ запомнен.' : 'Видео пошло без фильтра рекламы. На YouTube он отключён на неделю.'); setTimeout(hide, 7000); }
  };

  setInterval(() => {
    if (busy) return;
    const v = document.querySelector('#movie_player video'), now = new URL(location.href).searchParams.get('v') || '';
    if (now !== id) { id = now; wait = good = 0; }
    if (location.pathname !== '/watch' || !v || document.hidden || !navigator.onLine) { wait = 0; return; }
    const err = document.querySelector('#movie_player .ytp-error'), broken = err && /ID воспроизведения|Playback ID|Произошла ошибка|error occurred/i.test(err.textContent);
    if (err && !broken) { wait = 0; return; }                         // the video itself is not available
    if (v.readyState >= 3) { wait = 0; if (v.currentTime > last && ++good === 3) works(); last = v.currentTime; return; }
    good = 0; last = v.currentTime;
    if (!broken && !v.currentSrc && !v.src) return;                    // not started by the user yet
    const s = read(), limit = s.step === 0 ? 14 : 20;
    if (++wait >= limit) { wait = 0; stuck(); }
  }, 1000);
})();

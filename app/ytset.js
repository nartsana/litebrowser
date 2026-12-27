// Hands the settings over to the page part (yt.js) and to yt.css through attributes of <html>.
(() => {
  const apply = s => {
    const h = document.documentElement, off = LB.isOff(s.off, location.hostname);
    let plain = false; try { plain = Date.now() - localStorage.getItem('lb-plain') < 7 * 864e5; } catch {}
    const set = (k, v) => v ? h.setAttribute(k, v) : h.removeAttribute(k);
    const weak = (navigator.hardwareConcurrency || 2) <= 2 || (navigator.deviceMemory || 2) <= 2;
    set('data-lb-quality', s.audio ? 'audio' : s.quality === 'smart' ? (weak ? '480' : 'auto') : s.quality);
    set('data-lb-audio', s.audio && '1');
    set('data-lb-clean', s.clean && '1');
    set('data-lb-nofilter', (off || plain) && '1');
    // yt.js needs this one before the settings can be read
    try { off ? localStorage.setItem('lb-off', '1') : localStorage.removeItem('lb-off'); } catch {}
    shorts(s.clean);
  };
  const shorts = on => {
    const m = on && window === top && location.pathname.match(/^\/shorts\/([\w-]+)/);
    if (m) location.replace('/watch?v=' + m[1]);
  };
  const load = () => LB.get().then(apply);
  load();
  chrome.storage.onChanged.addListener(c => { if (Object.keys(c).some(k => k !== 'watch' && k !== 'pos')) load(); });
  document.addEventListener('yt-navigate-finish', load);
  document.addEventListener('lb-show-video', () => LB.set({ audio: false }));
})();

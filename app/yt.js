// Runs inside YouTube pages: ads, light video format, quality, sound-only mode.
(() => {
  const root = document.documentElement;
  let noFilter = false; try { noFilter = localStorage.getItem('lb-off') === '1'; } catch {}

  // "plain": the page is left as it is, because a video did not start with our changes (see ytwatch.js)
  let plain = false; try { plain = Date.now() - localStorage.getItem('lb-plain') < 7 * 864e5; } catch {}

  if (!noFilter && !plain) {
    const KEYS = ['adPlacements', 'adSlots', 'playerAds', 'adBreakHeartbeatParams'];
    const clean = o => {
      if (!o || typeof o !== 'object') return o;
      for (const t of [o, o.playerResponse, ...(Array.isArray(o) ? o.map(x => x && x.playerResponse) : [])])
        if (t && typeof t === 'object') for (const k of KEYS) if (k in t) delete t[k];
      return o;
    };
    const parse = JSON.parse;
    JSON.parse = function (...a) { return clean(parse.apply(this, a)); };
    const json = Response.prototype.json;
    Response.prototype.json = function () { return json.call(this).then(clean); };
    let first;
    Object.defineProperty(window, 'ytInitialPlayerResponse', { configurable: true, get: () => first, set: v => { first = clean(v); } });
  }

  // H.264 is what old PCs decode most easily.
  if (window.MediaSource && !plain) {
    const ok = MediaSource.isTypeSupported.bind(MediaSource);
    if (ok('video/mp4; codecs="avc1.4d401e"'))
      MediaSource.isTypeSupported = t => /vp0?9|av01/i.test(t) ? false : ok(t);
  }

  const NAME = { 144: 'tiny', 240: 'small', 360: 'medium', 480: 'large', 720: 'hd720', 1080: 'hd1080', audio: 'tiny' };
  let done = '';
  const quality = p => {
    const q = root.getAttribute('data-lb-quality');
    if (!q || !p.setPlaybackQualityRange || !p.getVideoData) return;
    const id = (p.getVideoData() || {}).video_id, key = id + ' ' + q;
    if (!id || key === done) return;              // once per video: a choice made by hand stays
    if (plain && q !== 'audio') { done = key; return; }
    if (NAME[q]) p.setPlaybackQualityRange(NAME[q], NAME[q]);
    else if (done.startsWith(id + ' ')) p.setPlaybackQualityRange('auto', 'auto');
    done = key;
  };
  const sound = p => {
    const on = root.hasAttribute('data-lb-audio');
    let c = p.querySelector('#lb-audio');
    if (!on) { if (c) c.remove(); return; }
    if (c) return;
    c = document.createElement('div'); c.id = 'lb-audio';
    const t = document.createElement('div'); t.textContent = 'Только звук';
    const b = document.createElement('button'); b.textContent = 'Показать видео';
    b.onclick = e => { e.stopPropagation(); document.dispatchEvent(new CustomEvent('lb-show-video')); };
    c.append(t, b); p.append(c);
  };

  setInterval(() => {
    const p = document.querySelector('#movie_player, .html5-video-player');
    if (!p) return;
    try { quality(p); sound(p); } catch {}
    if (noFilter || plain || !p.classList.contains('ad-showing')) return;
    const b = p.querySelector('.ytp-ad-skip-button, .ytp-ad-skip-button-modern, .ytp-skip-ad-button');
    if (b) b.click();
    const v = p.querySelector('video');
    if (v && isFinite(v.duration) && v.duration > 0 && v.currentTime < v.duration - 0.2) v.currentTime = v.duration;
  }, 500);
})();

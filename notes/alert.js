const q = new URLSearchParams(location.search), $ = i => document.getElementById(i), at = +q.get('at');
$('h').textContent = q.get('text');
const late = Date.now() - at > 120000;
$('t').textContent = (late ? 'Пропущено: ' : '') + new Date(at).toLocaleString('ru-RU', late ? { day: 'numeric', month: 'long', hour: '2-digit', minute: '2-digit' } : { hour: '2-digit', minute: '2-digit' });
$('ok').onclick = () => window.close();
$('later').onclick = async () => {
  const { rem = [] } = await chrome.storage.local.get('rem');
  rem.push({ id: Date.now(), at: Date.now() + 600000, text: q.get('text') });
  await chrome.storage.local.set({ rem }); window.close();
};
$('ok').focus();
try {   // two soft notes
  const c = new AudioContext();
  [[660, 0], [880, 0.25], [660, 1], [880, 1.25]].forEach(([f, t]) => {
    const o = c.createOscillator(), g = c.createGain(); o.frequency.value = f; o.connect(g).connect(c.destination);
    g.gain.setValueAtTime(0, c.currentTime + t); g.gain.linearRampToValueAtTime(0.25, c.currentTime + t + 0.03); g.gain.exponentialRampToValueAtTime(0.001, c.currentTime + t + 0.6);
    o.start(c.currentTime + t); o.stop(c.currentTime + t + 0.65);
  });
} catch {}

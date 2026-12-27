const $ = i => document.getElementById(i);
const load = (k, d) => { try { return JSON.parse(localStorage.getItem(k)) ?? d; } catch { return d; } };
const save = (k, v) => { try { localStorage.setItem(k, JSON.stringify(v)); } catch {} };
const el = (t, p, ...c) => { const e = Object.assign(document.createElement(t), p); e.append(...c); return e; };

/* search */
const FIND = { g: 'https://www.google.com/search?q=', y: 'https://yandex.ru/search/?text=', t: 'https://www.youtube.com/results?search_query=' };
const address = s => {
  s = s.trim();
  if (/^https?:\/\//i.test(s)) return s;
  if (/\s/.test(s) || !/^[^\/?#]+\.[a-zа-яё]{2,}(:\d+)?([\/?#].*)?$/i.test(s)) return null;
  return 'https://' + s;
};
$('e').value = load('find', 'g');
$('e').onchange = () => { save('find', $('e').value); $('q').focus(); };
$('f').onsubmit = ev => {
  ev.preventDefault();
  const s = $('q').value.trim();
  if (s) location.href = address(s) || FIND[$('e').value] + encodeURIComponent(s);
};

/* tiles */
let sites = load('sites', [['YouTube', 'https://www.youtube.com/'], ['Google', 'https://www.google.com/'], ['Яндекс', 'https://ya.ru/'],
  ['Telegram', 'https://web.telegram.org/'], ['Почта Gmail', 'https://mail.google.com/'], ['Переводчик', 'https://translate.google.com/'], ['Википедия', 'https://ru.wikipedia.org/']]);
let edit = false, from = -1;
const move = (a, b) => { if (b < 0 || b >= sites.length || a === b) return; sites.splice(b, 0, sites.splice(a, 1)[0]); save('sites', sites); draw(); };
function draw() {
  const box = $('sites'); box.textContent = ''; box.className = edit ? 'edit' : '';
  sites.forEach(([name, url], i) => {
    const a = el('a', { href: url, title: url, draggable: false }, el('span', { textContent: name }));
    if (edit) a.onclick = e => { e.preventDefault(); rename(); };
    const btn = (t, title, f, dis) => el('button', { textContent: t, title, disabled: !!dis, onclick: f, ariaLabel: title + ': ' + name });
    const d = el('div', { className: 's', draggable: edit }, a, el('div', { className: 't' },
      btn('◄', 'Левее', () => move(i, i - 1), !i), btn('Имя', 'Переименовать', () => rename()),
      btn('×', 'Убрать', () => { sites.splice(i, 1); save('sites', sites); draw(); }), btn('►', 'Правее', () => move(i, i + 1), i === sites.length - 1)));
    const rename = () => {
      const n = el('input', { value: name, maxLength: 40, ariaLabel: 'Новое имя' }); let done = false;
      const ok = keep => { if (done) return; done = true; if (keep && n.value.trim()) { sites[i][0] = n.value.trim(); save('sites', sites); } draw(); };
      n.onkeydown = e => { if (e.key === 'Enter') ok(true); if (e.key === 'Escape') ok(false); };
      n.onblur = () => ok(true); d.draggable = false; a.replaceWith(n); n.focus(); n.select();
    };
    d.ondragstart = () => { from = i; d.classList.add('drag'); };
    d.ondragend = () => { from = -1; d.classList.remove('drag'); };
    d.ondragover = e => { if (from >= 0) e.preventDefault(); };
    d.ondrop = e => { e.preventDefault(); if (from >= 0) move(from, i); };
    box.append(d);
  });
  $('ed').textContent = edit ? 'Готово' : 'Изменить плитки';
}
$('ed').onclick = () => { edit = !edit; draw(); };
$('add').onclick = () => { $('new').style.display = 'flex'; $('u').focus(); };
$('new').onsubmit = ev => {
  ev.preventDefault();
  const u = address($('u').value);
  if (!u) { $('u').select(); return; }
  let name = u; try { name = $('u').value.trim().replace(/^https?:\/\/(www\.)?/i, '').split(/[\/?#]/)[0] || new URL(u).hostname; } catch {}
  sites.push([name, u]); save('sites', sites);
  $('u').value = ''; $('new').style.display = 'none'; draw();
};
draw();

/* settings */
$('so').onclick = () => { const on = $('set').style.display !== 'block'; $('set').style.display = on ? 'block' : 'none'; $('so').setAttribute('aria-expanded', on); };
async function sync() {
  const s = await LB.get();
  document.body.style.zoom = s.zoom;
  const o = $('off'); o.textContent = 'Реклама не фильтруется на сайтах: ';
  s.off.forEach(h => o.append(el('span', {}, h, el('button', { textContent: '×', title: 'Снова фильтровать', onclick: () => LB.filter(s.off.filter(x => x !== h)) }))));
  if (!s.off.length) o.append('таких нет');
  o.append(el('br'), el('button', { className: 'link', textContent: 'Добавить сайт', onclick: () => {
    const h = address(prompt('Сайт, который ломается из-за фильтра рекламы:') || '');
    if (h) try { const d = LB.host(new URL(h).hostname); if (!s.off.includes(d)) LB.filter([...s.off, d]); } catch {}
  } }));
}
panel($('p')); sync();
UP.block($('ver'), true);
UP.look(false).then(i => { if (i) { $('up').hidden = false; UP.block($('up')); } });
chrome.storage.onChanged.addListener(c => { if (c.off || c.zoom) sync(); });

/* is YouTube open? */
const ping = (u, ms) => fetch(u, { mode: 'no-cors', cache: 'no-store', credentials: 'omit', signal: AbortSignal.timeout(ms) }).then(() => true, () => false);
const say = (cls, head, text, ...b) => { $('yt').className = cls; $('yt').replaceChildren(el('b', { textContent: head })); if (text) $('yt').append(el('p', { textContent: text })); $('yt').append(...b.map(([t, f]) => el('button', { className: 'link', textContent: t, onclick: f }))); };
let run = 0;
async function check(force) {
  const me = ++run, last = load('yt', 0);
  if (!force && Date.now() - last < 600000 && Date.now() >= last) return say('ok', 'YouTube открывается');
  if (!navigator.onLine) return say('bad', 'Нет интернета', 'Проверьте подключение.', ['Проверить ещё раз', () => check(true)]);
  say('ok', 'YouTube: проверяю…');
  const slow = setTimeout(() => me === run && say('', 'YouTube: подбираю способ…', 'Это может занять до минуты. Другие сайты уже можно открывать.'), 4000);
  const site = await ping('https://www.youtube.com/generate_204', 45000);
  const video = site && await ping('https://redirector.googlevideo.com/generate_204', 45000);
  clearTimeout(slow);
  if (me !== run) return;
  if (site && video) { save('yt', Date.now()); return say('ok', 'YouTube открывается', '', ['Видео не идёт? Другой способ', other]); }
  save('yt', 0);
  const b = [['Попробовать другой способ', other], ['Проверить ещё раз', () => check(true)]];
  if (site) say('bad', 'Сайт YouTube открывается, а видео нет', 'Попробуйте другой способ. Их четырнадцать, подойти может не первый.', ...b);
  else say('bad', 'YouTube не открывается', 'Попробуйте другой способ. Если включён VPN, выключите его.', ...b);
}
async function other() {
  ++run; save('yt', 0);
  say('', 'YouTube: переключаю способ…');
  await ping('https://next.litebrowser.invalid/', 3000);   // caught by the helper inside this computer
  await new Promise(r => setTimeout(r, 2500));
  check(true);
}
check(false);

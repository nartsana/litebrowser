const $ = i => document.getElementById(i), store = chrome.storage.local;
const el = (t, p, ...c) => { const e = Object.assign(document.createElement(t), p); e.append(...c.filter(Boolean)); return e; };
const link = (t, f) => el('button', { className: 'link', textContent: t, onclick: f });
const stamp = (t, o) => new Date(t).toLocaleString('ru-RU', o || { day: 'numeric', month: 'long', year: 'numeric', hour: '2-digit', minute: '2-digit' });
const tab = n => { for (const i of [1, 2]) { $('s' + i).hidden = i !== n; $('t' + i).setAttribute('aria-selected', i === n); } };
$('t1').onclick = () => tab(1); $('t2').onclick = () => tab(2);

/* notes: one record each, so saving one never rewrites the rest */
let notes = [], limit = 50, gone = null, timer = 0;
const open = new Set();
const headline = s => { const l = s.trim().split('\n')[0]; return l.length > 70 ? l.slice(0, 70).replace(/\s+\S*$/, '') + '…' : l; };
const put = n => store.set({ ['n:' + n.at]: n });
async function read() {
  const all = await store.get(null);
  notes = Object.keys(all).filter(k => k.startsWith('n:')).map(k => all[k]).sort((a, b) => b.at - a.at);
  draw();
}
async function add(text) {
  text = text.trim(); if (!text) return false;
  await put({ at: Date.now(), title: headline(text), text }); return true;
}
function row(n) {
  const is = open.has(n.at), long = n.text.length > 110 || n.text.trim().includes('\n');
  const flip = () => { is ? open.delete(n.at) : open.add(n.at); draw(); };
  const x = el('div', { className: 'x', textContent: is ? n.text : n.text.slice(0, 400) });
  const h = el('h2', { textContent: n.title || headline(n.text), onclick: flip });
  const d = el('article', { className: 'n' + (is ? ' open' : '') }, h, el('time', { textContent: stamp(n.at) }), !is && n.text.trim() === h.textContent ? null : x);
  const k = el('div', { className: 'k' });
  k.append(long || is ? link(is ? 'Свернуть' : 'Развернуть', flip) : '',
    link('Копировать', async e => { const b = e.target; await navigator.clipboard.writeText(n.text); b.textContent = 'Скопировано'; setTimeout(() => { b.textContent = 'Копировать'; }, 1500); }),
    link('Изменить', () => {
      const t = el('input', { type: 'text', value: h.textContent, maxLength: 120, ariaLabel: 'Название' }), a = el('textarea', { value: n.text, ariaLabel: 'Текст' });
      const s = el('button', { className: 'btn main', textContent: 'Сохранить', onclick: () => { if (a.value.trim()) put({ ...n, title: t.value.trim() || headline(a.value), text: a.value.trim() }); } });
      d.className = 'n open'; d.replaceChildren(t, a, el('div', { className: 'act' }, s, el('button', { className: 'btn', textContent: 'Отмена', onclick: draw }))); a.focus();
    }),
    /^https?:/.test(n.url || '') ? link('Открыть сайт', () => chrome.tabs.create({ url: n.url })) : '',
    link('Удалить', async () => { gone = n; await store.remove('n:' + n.at); $('undo').hidden = false; clearTimeout(timer); timer = setTimeout(() => { $('undo').hidden = true; }, 8000); }));
  d.append(k);
  return d;
}
function draw() {
  const q = $('find').value.trim().toLowerCase();
  const f = q ? notes.filter(n => (n.title + '\n' + n.text).toLowerCase().includes(q)) : notes;
  $('list').replaceChildren(...f.slice(0, limit).map(row));
  if (!f.length) $('list').append(el('div', { className: 'empty', textContent: q ? 'Ничего не нашлось.' : 'Пока пусто. На любом сайте выделите текст, нажмите правую кнопку мыши и выберите «Сохранить в блокнот».' }));
  $('more').hidden = f.length <= limit; $('find').hidden = notes.length < 6 && !q; $('file').hidden = !notes.length;
}
$('undo').lastChild.onclick = () => { if (gone) put(gone); gone = null; $('undo').hidden = true; };
$('more').onclick = () => { limit += 50; draw(); };
$('find').oninput = () => { limit = 50; draw(); };
$('save').onclick = async () => { if (await add($('text').value)) $('text').value = ''; $('text').focus(); };
$('text').onkeydown = e => { if (e.key === 'Enter' && e.ctrlKey) $('save').click(); };
$('paste').onclick = async () => { let t = ''; try { t = await navigator.clipboard.readText(); } catch {} if (!await add(t)) { $('text').placeholder = 'Скопированного текста нет. Напишите или вставьте его сюда'; $('text').focus(); } };
$('file').onclick = () => {
  const s = notes.map(n => [n.title, stamp(n.at), n.url, '', n.text].filter(x => x !== undefined).join('\r\n')).join('\r\n\r\n--------------------\r\n\r\n');
  const a = el('a', { href: URL.createObjectURL(new Blob(['\ufeff' + s], { type: 'text/plain' })), download: 'Заметки.txt' }); a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
};

/* reminders */
const near = t => { const d = new Date(t), n = new Date(), day = x => new Date(x.getFullYear(), x.getMonth(), x.getDate()), k = Math.round((day(d) - day(n)) / 864e5), h = stamp(t, { hour: '2-digit', minute: '2-digit' });
  return (k === 0 ? 'сегодня' : k === 1 ? 'завтра' : stamp(t, { day: 'numeric', month: 'long' })) + ' в ' + h; };
const rems = async () => (await store.get('rem')).rem || [];
async function remind(at, daily) {
  const text = $('what').value.trim();
  if (!text) { $('err').textContent = 'Напишите, о чём напомнить.'; return $('what').focus(); }
  const l = (await rems()).filter(r => !r.shown); l.push({ id: Date.now(), at, text, daily: !!daily });
  await store.set({ rem: l }); $('what').value = ''; $('err').textContent = '';
}
$('quick').onclick = e => { const m = +e.target.dataset.m; if (m) remind(Date.now() + m * 60000); };
$('day').onchange = () => { $('date').hidden = $('day').value !== 'p'; };
$('set').onclick = () => {
  const [h, m] = $('time').value.split(':'), v = $('day').value, d = new Date();
  if (m === undefined) { $('err').textContent = 'Укажите время.'; return $('time').focus(); }
  if (v === 'p') { if (!$('date').value) { $('err').textContent = 'Укажите дату.'; return; } const [y, mo, da] = $('date').value.split('-'); d.setFullYear(+y, mo - 1, +da); }
  if (v === '1') d.setDate(d.getDate() + 1);
  d.setHours(+h, +m, 0, 0);
  if (d <= Date.now()) { if (v === 'd') d.setDate(d.getDate() + 1); else { $('err').textContent = 'Это время уже прошло. Выберите «завтра» или другое время.'; return; } }
  remind(+d, v === 'd');
};
$('what').onkeydown = e => { if (e.key === 'Enter' && $('time').value) $('set').click(); };
async function drawRem() {
  const l = (await rems()).filter(r => !r.shown).sort((a, b) => a.at - b.at);
  $('rlist').replaceChildren(...l.map(r => el('article', { className: 'n' }, el('h2', { textContent: r.text, style: 'cursor:auto' }),
    el('time', { textContent: r.daily ? 'каждый день в ' + stamp(r.at, { hour: '2-digit', minute: '2-digit' }) : near(r.at) }),
    el('div', { className: 'k' }, link('Удалить', async () => store.set({ rem: (await rems()).filter(x => x.id !== r.id) }))))));
}
chrome.storage.onChanged.addListener(c => { if (Object.keys(c).some(k => k.startsWith('n:'))) read(); if (c.rem) drawRem(); });
read(); drawRem();

// Updates: looks once a day, downloads only when the button is pressed.
var UP = {
  base: 'https://raw.githubusercontent.com/nartsana/litebrowser/main/',
  engine: '150.0.7871.289',
  full: 'https://github.com/nartsana/litebrowser/raw/main/LiteBrowser-Setup.exe',
  mine: () => chrome.runtime.getManifest().version,
  newer: (a, b) => { const x = a.split('.').map(Number), y = b.split('.').map(Number); for (let i = 0; i < 4; i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) > (y[i] || 0); return false; },
  ask: (what, body) => fetch('http://ask.litebrowser.invalid/' + what, { method: 'POST', body, signal: AbortSignal.timeout(30000) }).then(r => r.text()).then(t => t === 'ok', () => false),
  // null: could not look; false: nothing new; otherwise the description of the new version
  async look(force) {
    const { up } = await new Promise(r => chrome.storage.local.get({ up: { at: 0, info: null } }, r));
    let info = up.info;
    if (force || Date.now() - up.at > 864e5 || Date.now() < up.at) {
      try { info = await (await fetch(UP.base + 'update/update.json', { cache: 'no-store', signal: AbortSignal.timeout(15000) })).json(); }
      catch { return force ? null : false; }
      if (!/^[\d.]+$/.test(info.version) || !/^[\w.-]+\.bin$/.test(info.file)) return force ? null : false;
      chrome.storage.local.set({ up: { at: Date.now(), info } });
    }
    return info && UP.newer(info.version, UP.mine()) ? info : false;
  },
  async get(info) {
    if (!await UP.ask('hello', 'x')) throw 'helper';
    const r = await fetch(UP.base + 'update/' + info.file, { cache: 'no-store', signal: AbortSignal.timeout(180000) });
    if (!r.ok) throw 'net';
    const b = await r.arrayBuffer(), h = [...new Uint8Array(await crypto.subtle.digest('SHA-256', b))].map(x => x.toString(16).padStart(2, '0')).join('');
    if (h !== info.sha256) throw 'broken';
    if (!await UP.ask('update', b)) throw 'write';
  },
  async restart() {
    await UP.ask('restart', 'x');
    for (const w of await chrome.windows.getAll()) chrome.windows.remove(w.id);
  },
  // the block on the start page and in the button menu
  async block(box, always) {
    const el = (t, c, x) => { const e = document.createElement(t); e.className = c; e.textContent = x; return e; };
    const say = (head, text, ...b) => { box.className = 'up'; box.replaceChildren(el('b', '', head)); if (text) box.append(el('p', '', text)); for (const [t, f] of b) { const e = el('button', 'link', t); e.onclick = f; box.append(e); } };
    const plain = t => { box.className = 'up quiet'; box.replaceChildren(el('span', '', (t || 'Версия ' + UP.mine()) + ' ')); const e = el('button', 'link', 'Проверить обновления'); e.onclick = async () => { box.textContent = 'Проверяю…'; show(await UP.look(true)); }; box.append(e); };
    const load = async info => {
      say('Скачиваю версию ' + info.version + '…');
      try { await UP.get(info); }
      catch (e) {
        const why = { helper: 'Не отвечает помощник браузера: возможно, его закрыл антивирус.', net: 'Не удалось скачать. Проверьте интернет.', broken: 'Файл скачался с ошибкой.', write: 'Не удалось записать файлы на диск.' }[e] || 'Не удалось скачать. Проверьте интернет.';
        return say('Обновление не установилось', why + ' Браузер остался прежним.', ['Попробовать ещё раз', () => load(info)], ['Скачать установщик', () => chrome.tabs.create({ url: UP.full })]);
      }
      say('Обновление готово', 'Браузер закроется и откроется снова с теми же вкладками.', ['Перезапустить сейчас', UP.restart], ['Позже', () => say('Обновление готово', 'Оно включится, когда вы закроете браузер.')]);
    };
    const show = info => {
      if (info === null) return plain('Не удалось проверить: нет связи с сервером обновлений.');
      if (!info) return always || box.textContent ? plain(box.textContent ? 'У вас последняя версия, ' + UP.mine() + '.' : '') : 0;
      if (info.engine !== UP.engine) return say('Вышла версия ' + info.version, info.news + ' В ней новый движок, поэтому нужен полный установщик. Закладки сохранятся.', ['Скачать', () => chrome.tabs.create({ url: UP.full })]);
      say('Вышла версия ' + info.version, info.news, ['Обновить', () => load(info)]);
    };
    show(await UP.look(false));
  },
};

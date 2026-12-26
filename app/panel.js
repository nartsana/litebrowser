// The switches: the same block is used on the start page and in the button menu.
async function panel(box) {
  await LB.upgrade();
  const s = await LB.get();
  const row = (label, hint, ctl) => {
    const l = document.createElement('label'), t = document.createElement('span'); t.textContent = label;
    if (hint) { const h = document.createElement('small'); h.textContent = hint; t.append(h); }
    l.className = 'row'; l.append(t, ctl); box.append(l);
  };
  const pick = (key, list) => {
    const e = document.createElement('select'); e.id = 'set-' + key;
    for (const [v, t] of list) e.add(new Option(t, v));
    e.value = String(s[key]); e.onchange = () => LB.set({ [key]: key === 'rest' ? +e.value : e.value });
    return e;
  };
  const check = (key, f) => {
    const e = document.createElement('input'); e.type = 'checkbox'; e.id = 'set-' + key; e.checked = !!s[key];
    e.onchange = () => (f || (v => LB.set({ [key]: v })))(e.checked);
    return e;
  };
  box.textContent = '';
  const every = pick('rest', [[15, '15 минут'], [30, '30 минут'], [45, '45 минут'], [60, '1 час']]);
  row('Напоминать о перерыве', 'Долгое видео встанет на паузу', check('restOn', v => { LB.set({ restOn: v }); every.parentNode.hidden = !v; }));
  row('Через сколько напоминать', '', every);
  every.parentNode.hidden = !s.restOn;
  row('Качество YouTube', '', pick('quality', [['smart', 'По компьютеру'], ['auto', 'Выбирает YouTube'], ['240', '240p'], ['360', '360p'], ['480', '480p'], ['720', '720p'], ['1080', '1080p']]));
  row('Продолжать видео с того же места', 'На всех сайтах, для видео от 5 минут', check('resume', v => LB.set(v ? { resume: true } : { resume: false, pos: {} })));
  row('YouTube: только звук', 'Картинка скрыта, трафика меньше', check('audio'));
  row('YouTube без рекомендаций и Shorts', '', check('clean'));
  /* scale */
  const z = document.createElement('div'); z.className = 'zoom';
  z.innerHTML = '<div><span>Масштаб сайтов</span> <b></b><button class="link">Стандартный</button></div><div><button aria-label="Мельче">−</button><input type="range" min="70" max="200" step="10" aria-label="Масштаб сайтов"><button aria-label="Крупнее">+</button></div>';
  const [std, minus, plus] = z.querySelectorAll('button'), bar = z.querySelector('input'), num = z.querySelector('b');
  const draw = v => { bar.value = v; num.textContent = v + '%'; std.disabled = +v === 100; minus.disabled = v <= 70; plus.disabled = v >= 200; };
  const go = v => { draw(v); LB.zoom(v / 100); };
  draw(Math.round(s.zoom * 100));
  bar.oninput = () => draw(+bar.value);         // the number follows the hand, the sites change on release
  bar.onchange = () => go(+bar.value);
  std.onclick = () => go(100); minus.onclick = () => go(+bar.value - 10); plus.onclick = () => go(+bar.value + 10);
  box.prepend(z);
}

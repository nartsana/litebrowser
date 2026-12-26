// Sleeps until something is clicked or a reminder is due.
const store = chrome.storage.local;
const hasPanel = !!chrome.sidePanel;
const openWindow = () => chrome.windows.create({ url: 'panel.html', type: 'popup', width: 440, height: 720 });
if (hasPanel) chrome.sidePanel.setPanelBehavior({ openPanelOnActionClick: true }).catch(() => {});
chrome.action.onClicked.addListener(openWindow);   // only when there is no side panel

chrome.runtime.onInstalled.addListener(() => {
  chrome.contextMenus.removeAll(() => {
    chrome.contextMenus.create({ id: 'sel', title: 'Сохранить в блокнот', contexts: ['selection'] });
    chrome.contextMenus.create({ id: 'page', title: 'Сохранить статью в блокнот', contexts: ['page'], documentUrlPatterns: ['http://*/*', 'https://*/*'] });
  });
  plan();
});
chrome.runtime.onStartup.addListener(plan);

function grab(whole) {
  if (!whole) return String(getSelection());
  const size = e => [...e.querySelectorAll('p,li,h2,h3,blockquote')].reduce((n, p) => n + (p.offsetParent ? p.innerText.length : 0), 0);
  let best = document.querySelector('article, [itemprop=articleBody], main, [role=main]');
  if (!best || size(best) < 300) {
    let top = 0; best = document.body;
    for (const e of new Set([...document.querySelectorAll('p')].map(p => p.parentElement))) {
      const n = [...e.children].reduce((s, c) => s + (c.tagName === 'P' ? c.innerText.length : 0), 0);
      if (n > top) { top = n; best = e; }
    }
  }
  return best.innerText.replace(/\n{3,}/g, '\n\n').trim();
}
const badge = async (t, c) => {
  await chrome.action.setBadgeBackgroundColor({ color: c }); await chrome.action.setBadgeText({ text: t });
  setTimeout(() => chrome.action.setBadgeText({ text: '' }), 2500);
};
chrome.contextMenus.onClicked.addListener(async (i, tab) => {
  let text = i.selectionText || '';
  try {
    const [r] = await chrome.scripting.executeScript({ target: { tabId: tab.id, frameIds: [i.frameId || 0] }, func: grab, args: [i.menuItemId === 'page'] });
    if (r && r.result) text = r.result;
  } catch {}
  text = text.trim();
  if (!text) return badge('!', '#a33a1f');
  const at = Date.now();
  await store.set({ ['n:' + at]: { at, title: (tab.title || '').slice(0, 120), text, url: tab.url || i.pageUrl } });
  badge('✓', '#1d6b4a');
});

/* reminders: { id, at, text, daily } */
async function plan() {
  const { rem = [] } = await store.get('rem');
  await chrome.alarms.clearAll();
  for (const r of rem) if (!r.shown) chrome.alarms.create('r:' + r.id, { when: Math.max(r.at, Date.now() + 500) });
}
chrome.storage.onChanged.addListener(c => { if (c.rem && c.rem.newValue) plan(); });
let line = Promise.resolve();   // two reminders at the same minute must not overwrite each other
chrome.alarms.onAlarm.addListener(a => (line = line.then(() => fire(a)).catch(() => {})));
async function fire(a) {
  const { rem = [] } = await store.get('rem'), r = rem.find(x => 'r:' + x.id === a.name);
  if (!r || r.shown || r.at > Date.now() + 1000) return;
  const q = new URLSearchParams({ id: r.id, text: r.text, at: r.at });
  if (r.daily) { const d = new Date(r.at); do d.setDate(d.getDate() + 1); while (d <= Date.now()); r.at = +d; }
  else r.shown = true;
  await store.set({ rem });
  chrome.windows.create({ url: 'alert.html?' + q, type: 'popup', width: 440, height: 330, focused: true });
}

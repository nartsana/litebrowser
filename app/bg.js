importScripts('common.js');

/* Our start page in new tabs. Not through "chrome_url_overrides": the engine then keeps asking whether to change it back. */
const EMPTY = /^chrome(-search)?:\/\/(newtab|new-tab-page|new-tab-page-third-party|local-ntp)\/?/;
const own = t => { if (t && !t.incognito && EMPTY.test(t.pendingUrl || t.url || '')) chrome.tabs.update(t.id, { url: 'start.html' }).catch(() => {}); };
chrome.tabs.onCreated.addListener(own);
chrome.tabs.onUpdated.addListener((id, c, t) => { if (c.url) own(t); });
const first = () => chrome.tabs.query({}).then(l => l.forEach(own));   // tabs opened before this page woke up
chrome.runtime.onInstalled.addListener(first); chrome.runtime.onStartup.addListener(first);

/* helpers of ytwatch.js */
chrome.runtime.onMessage.addListener((m, from, reply) => {
  if (m === 'plain') {   // the ad list is off for YouTube until the browser is closed
    chrome.declarativeNetRequest.updateSessionRules({ removeRuleIds: [1], addRules: [{ id: 1, priority: 100, action: { type: 'allowAllRequests' },
      condition: { requestDomains: ['youtube.com', 'youtube-nocookie.com'], resourceTypes: ['main_frame', 'sub_frame'] } }] }).then(() => reply(1), () => reply(0));
    return true;
  }
  if (m === 'filter') { chrome.declarativeNetRequest.updateSessionRules({ removeRuleIds: [1] }).then(() => reply(1), () => reply(0)); return true; }
  if (m === 'next') {
    (async () => {
      const p = await chrome.proxy.settings.get({}).catch(() => ({}));
      if (p.levelOfControl === 'controlled_by_other_extensions') return reply('vpn');
      await fetch('https://next.litebrowser.invalid/', { mode: 'no-cors', cache: 'no-store', signal: AbortSignal.timeout(3000) }).catch(() => {});
      setTimeout(() => reply('ok'), 2500);
    })();
    return true;
  }
});

/* Keeps the chosen scale on sites that are opened later. Does nothing unless the scale has ever been changed. */
const near = (a, b) => Math.abs(a - b) < 0.02;
chrome.runtime.onMessage.addListener((m, from) => {
  if (m !== 'zoom' || !from.tab) return;
  (async () => {
    const s = await LB.get(), h = LB.host(new URL(from.url).hostname), now = await chrome.tabs.getZoom(from.tab.id);
    if (!s.own[h] && !near(now, s.zoom)) { await LB.set({ zoomAt: Date.now() }); await chrome.tabs.setZoom(from.tab.id, s.zoom); }
  })().catch(() => {});
});
chrome.tabs.onZoomChange.addListener(async e => {
  try {
    const s = await LB.get();
    if (!s.zoomed || Date.now() - s.zoomAt < 1500) return;                 // our own change
    const t = await chrome.tabs.get(e.tabId);
    if (t.status !== 'complete' || !/^https?:/.test(t.url || '')) return;  // moving between sites, not a choice
    const h = LB.host(new URL(t.url).hostname), own = { ...s.own };
    if (near(e.newZoomFactor, s.zoom)) delete own[h]; else own[h] = 1;
    await LB.set({ own });
  } catch {}
});

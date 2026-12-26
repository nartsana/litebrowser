// Keeps the chosen scale on sites that are opened later. Sleeps unless the scale has ever been changed.
importScripts('common.js');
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

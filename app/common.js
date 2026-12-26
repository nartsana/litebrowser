// Settings shared by the start page, the button menu and the pages.
var LB = {
  def: { quality: 'smart', audio: false, clean: false, zoom: 1, zoomed: false, zoomAt: 0, own: {}, resume: true, restOn: true, rest: 30, off: [] },
  get: () => new Promise(r => chrome.storage.local.get(LB.def, v => r(chrome.runtime.lastError ? LB.def : v))),
  set: o => new Promise(r => chrome.storage.local.set(o, r)),
  host: h => String(h || '').toLowerCase().replace(/^www\./, '').replace(/^m\.(?=youtube\.com$)/, ''),
  isOff: (list, h) => { h = LB.host(h); return list.some(d => h === d || h.endsWith('.' + d)); },
  // Sites from the "do not filter" list: everything they load is let through.
  async filter(list) {
    await LB.set({ off: list });
    const old = await chrome.declarativeNetRequest.getDynamicRules();
    await chrome.declarativeNetRequest.updateDynamicRules({
      removeRuleIds: old.map(r => r.id),
      addRules: list.length ? [{ id: 1, priority: 100, action: { type: 'allowAllRequests' },
        condition: { requestDomains: list, resourceTypes: ['main_frame', 'sub_frame'] } }] : [],
    });
  },
  // One scale for all sites. A scale set on one site with Ctrl and + is kept until this one is changed.
  async zoom(z) {
    z = Math.min(2, Math.max(0.7, Math.round(z * 10) / 10));
    await LB.set({ zoom: z, zoomed: true, zoomAt: Date.now(), own: {} });
    for (const t of await chrome.tabs.query({})) if (/^https?:/.test(t.url || '')) chrome.tabs.setZoom(t.id, z).catch(() => {});
  },
  // settings of version 2.0
  async upgrade() {
    const o = await new Promise(r => chrome.storage.local.get(['big', 'rest'], r));
    if (o.rest === 0) await LB.set({ rest: 30, restOn: false });
    if (o.big !== undefined) {
      chrome.fontSettings.clearDefaultFontSize(); chrome.fontSettings.clearMinimumFontSize();
      await new Promise(r => chrome.storage.local.remove('big', r));
      if (o.big) await LB.zoom(1.3);
    }
  },
};

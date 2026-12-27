panel(document.getElementById('p')).then(() => UP.block(document.getElementById('ver'), true));
chrome.tabs.query({ active: true, currentWindow: true }, async ([tab]) => {
  let u; try { u = new URL(tab.url); } catch { return; }
  if (!/^https?:$/.test(u.protocol)) return;
  const h = LB.host(u.hostname), { off } = await LB.get(), was = LB.isOff(off, h), b = document.getElementById('site');
  b.textContent = was ? 'Снова убирать рекламу на ' + h : 'Не фильтровать ' + h;
  b.style.display = 'block';
  b.onclick = async () => {
    await LB.filter(was ? off.filter(d => !(h === d || h.endsWith('.' + d))) : [...off, h]);
    setTimeout(() => { chrome.tabs.reload(tab.id); window.close(); }, 200);
  };
});

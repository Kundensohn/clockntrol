// Übersetzt die deutschen Seiten der Uhr im Browser ins Englische.
// Schlüssel sind die deutschen Texte (Elemente mit Auszeichnung als HTML, sonst reiner Text).
(function () {
  var h = document.documentElement;
  var en = h.hasAttribute('data-srv') ? h.lang === 'en' : /(?:^|;\s*)lang=en/.test(document.cookie);
  if (!en) return;
  h.lang = 'en';
  var D = /*DICT*/{}, R = /*RULES*/[];
  var norm = function (s) { return s.replace(/\s+/g, ' ').trim(); };
  var M = new Map(), tmp = document.createElement('div');
  Object.keys(D).forEach(function (k) { tmp.innerHTML = k; M.set(norm(tmp.innerHTML), D[k]); });
  var RX = R.map(function (r) { return [new RegExp('^' + r[0] + '$'), r[1]]; });
  function tr(s) {
    var k = norm(s);
    if (!k) return null;
    if (M.has(k)) return M.get(k);
    for (var i = 0; i < RX.length; i++) if (RX[i][0].test(k)) return k.replace(RX[i][0], RX[i][1]);
    return null;
  }
  var SKIP = { SCRIPT: 1, STYLE: 1, CODE: 1, PRE: 1, TEXTAREA: 1 };
  function walk(n) {
    if (n.nodeType === 3) {
      var t = n.nodeValue, r = tr(t);
      if (r != null) n.nodeValue = t.slice(0, t.length - t.trimStart().length) + r + t.slice(t.trimEnd().length);
    } else if (n.nodeType === 1 && !SKIP[n.tagName] && !n.hasAttribute('data-i18n-skip')) {
      if (n.children.length) {
        var k = norm(n.innerHTML);
        if (M.has(k)) { n.innerHTML = M.get(k); return; }
      }
      ['placeholder', 'title', 'aria-label', 'label'].forEach(function (a) {
        if (n.hasAttribute(a)) { var r = tr(n.getAttribute(a)); if (r != null) n.setAttribute(a, r); }
      });
      for (var c = n.firstChild; c; c = c.nextSibling) walk(c);
    }
  }
  var mo = new MutationObserver(function (ms) {
    mo.disconnect();
    ms.forEach(function (m) {
      if (m.type === 'characterData') walk(m.target);
      else m.addedNodes.forEach(walk);
    });
    start();
  });
  function start() { mo.observe(document.documentElement, { childList: true, subtree: true, characterData: true }); }
  var oc = window.confirm, oa = window.alert;
  window.confirm = function (m) { var r = tr(String(m)); return oc.call(window, r != null ? r : m); };
  window.alert = function (m) { var r = tr(String(m)); return oa.call(window, r != null ? r : m); };
  walk(document.body);
  if (document.title) { var tt = tr(document.title); if (tt != null) document.title = tt; }
  start();
})();

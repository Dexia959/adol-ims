import io, sys, hashlib

SRC = sys.argv[1]
DST = sys.argv[2]

WIDGET = r'''<script>
(function () {
  if (window.__adolSysinfo) return;
  window.__adolSysinfo = 1;
  var SCOPE = 'data-v-a8fd520c';
  var memTile = null, storeTile = null;
  var timer = null, observer = null;

  function api() { return 'http://' + location.hostname + ':18765'; }
  function mk(tag, cls, style, text) {
    var e = document.createElement(tag);
    if (cls) e.className = cls;
    if (cls) e.setAttribute(SCOPE, '');
    if (style) e.setAttribute('style', style);
    if (text != null) e.textContent = text;
    return e;
  }
  function makeTile(label) {
    var d = mk('div', 'bento-tile', null, null);
    d.setAttribute('data-adol-sys', '1');
    var head = mk('div', 'tile-hdr', null, null);
    head.appendChild(mk('span', 'tile-k', null, label));
    var content = mk('div', 'tile-content', null, null);
    var val = mk('span', null, 'font-size:15px;font-weight:800;color:var(--c-text-1);white-space:nowrap;', '\u2014');
    var track = mk('div', null, 'height:4px;border-radius:2px;background:var(--c-line,#e5e7eb);overflow:hidden;margin-top:5px;', null);
    var fill = mk('div', null, 'height:100%;width:0;border-radius:2px;background:var(--c-primary-400,#16a34a);transition:width .4s;', null);
    track.appendChild(fill);
    var note = mk('span', null, 'display:block;font-size:10px;color:var(--c-text-3,#9ca3af);white-space:nowrap;overflow:hidden;text-overflow:ellipsis;margin-top:3px;', '\u2014');
    content.appendChild(val);
    content.appendChild(track);
    content.appendChild(note);
    d.appendChild(head);
    d.appendChild(content);
    return { el: d, val: val, fill: fill, note: note };
  }
  function setTile(t, text, note, pct) {
    if (!t) return;
    t.val.textContent = text;
    t.note.textContent = note;
    if (pct == null) { t.fill.style.width = '0'; return; }
    pct = Math.max(0, Math.min(100, pct));
    t.fill.style.width = pct.toFixed(1) + '%';
    t.fill.style.background = pct > 85 ? '#dc2626' : (pct > 70 ? '#f59e0b' : 'var(--c-primary-400,#16a34a)');
  }
  function mount() {
    var row = document.querySelector('.bento-row');
    if (!row) return false;
    if (!memTile) memTile = makeTile('\u5185\u5b58');
    if (!storeTile) storeTile = makeTile('\u7528\u6237\u533a\u5b58\u50a8');
    if (!memTile.el.parentNode) row.appendChild(memTile.el);
    if (!storeTile.el.parentNode) row.appendChild(storeTile.el);
    return true;
  }
  function mb(kb) { return (kb / 1024).toFixed(1); }
  function update() {
    if (!mount()) return;
    fetch(api() + '/sysinfo', { cache: 'no-store' }).then(function (r) {
      if (!r.ok) throw new Error('HTTP ' + r.status);
      return r.json();
    }).then(function (d) {
      var mt = d.mem_total_kb || 0, ma = d.mem_avail_kb || 0, mu = Math.max(0, mt - ma);
      setTile(memTile, mb(mu) + ' / ' + mb(mt) + ' MB', '\u53ef\u7528 ' + mb(ma) + ' MB', mt ? mu * 100 / mt : 0);
      var ft = d.data_total_kb || 0, ff = d.data_free_kb || 0, fu = Math.max(0, ft - ff);
      var sms = (d.sms_db_bytes ? (d.sms_db_bytes / 1024).toFixed(0) + ' KB' : '\u2014') +
                ' \u00b7 ' + (typeof d.sms_count === 'number' ? d.sms_count : '\u2014') + ' \u6761';
      setTile(storeTile, mb(fu) + ' / ' + mb(ft) + ' MB', '\u77ed\u4fe1\u5e93 ' + sms, ft ? fu * 100 / ft : 0);
    }).catch(function () {
      setTile(memTile, '\u8bfb\u53d6\u5931\u8d25', '\u68c0\u67e5 IMS \u670d\u52a1', null);
      setTile(storeTile, '\u2014', '\u2014', null);
    });
  }
  function start() {
    update();
    if (timer) clearInterval(timer);
    timer = setInterval(function () {
      if (document.hidden) return;
      if (!document.querySelector('.bento-row')) return;
      if (!document.querySelector('[data-adol-sys]')) mount();
      update();
    }, 10000);
    if (window.MutationObserver) {
      observer = new MutationObserver(function () {
        if (document.querySelector('.bento-row') && !document.querySelector('[data-adol-sys]')) mount();
      });
      observer.observe(document.body, { childList: true, subtree: true });
    }
  }
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', start);
  else start();
})();
</script>
'''

html = io.open(SRC, 'r', encoding='utf-8').read()
idx = html.rfind('</body>')
if idx < 0:
    print('ERROR: no </body>', file=sys.stderr)
    sys.exit(1)
html = html[:idx] + WIDGET + html[idx:]
io.open(DST, 'w', encoding='utf-8', newline='\n').write(html)
print('ok', len(html))
print('md5', hashlib.md5(html.encode('utf-8')).hexdigest())

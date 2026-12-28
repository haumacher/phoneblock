// Checks the split of the web UI (main/web/index.html) into a start page
// (#/) and a settings page (#/settings, #844): which sections each page
// shows, page switches through the address bar and the browser history
// keeping the DOM, the login on both pages with the return to the page asked
// for, the setup steps and the problems on the start page, and the status
// poll on either page. Also the levels of the access protection (#890): the
// start page without a login, the selection of the level, and what a visitor
// sees when an action is refused. Runs the page's whole script against a small stub DOM
// that also applies the page rules of the <page-css> block. Run by
// `make test` when node is on PATH.
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');
const html = fs.readFileSync(path.join(__dirname, '../main/web/index.html'), 'utf8');

// --- selectors: compound (tag, #id, .class, [attr], [attr=v], :not(…)),
// descendant combinator, comma lists. Enough for the page and its rules.
function parseCompound(src){
  const c = {tag: null, id: null, cls: [], attrs: [], not: []};
  let i = 0;
  const ident = () => { const m = /^[\w-]+/.exec(src.slice(i)); i += m[0].length; return m[0]; };
  if (/^[\w-]/.test(src)) c.tag = ident().toLowerCase();
  while (i < src.length){
    const ch = src[i++];
    if (ch === '#') c.id = ident();
    else if (ch === '.') c.cls.push(ident());
    else if (ch === '['){
      const end = src.indexOf(']', i);
      const [k, v] = src.slice(i, end).split('=');
      c.attrs.push([k, v === undefined ? null : v.replace(/^["']|["']$/g, '')]);
      i = end + 1;
    } else if (src.startsWith('not(', i)){
      const end = src.indexOf(')', i);
      c.not.push(parseCompound(src.slice(i + 4, end)));
      i = end + 1;
    } else throw new Error('selector not supported: ' + src);
  }
  return c;
}
function matchCompound(el, c){
  if (c.tag && el.tagName !== c.tag) return false;
  if (c.id && el.id !== c.id) return false;
  for (const k of c.cls) if (!el.classList.contains(k)) return false;
  for (const [k, v] of c.attrs){
    if (!(k in el.attrs)) return false;
    if (v !== null && el.attrs[k] !== v) return false;
  }
  for (const n of c.not) if (matchCompound(el, n)) return false;
  return true;
}
function matches(el, sel){
  return sel.split(',').some(alt => {
    const parts = alt.trim().split(/\s+/).map(parseCompound);
    if (!matchCompound(el, parts[parts.length - 1])) return false;
    let k = parts.length - 2;
    for (let p = el.parentNode; p && k >= 0; p = p.parentNode)
      if (p.tagName && matchCompound(p, parts[k])) k--;
    return k < 0;
  });
}

// --- stub DOM -----------------------------------------------------------
const VOID = new Set(['input', 'br', 'img', 'meta', 'link', 'hr', 'source']);
class El {
  constructor(tag){
    this.tagName = tag.toLowerCase();
    this.attrs = {};
    this.children = [];
    this.parentNode = null;
    this.style = {};
    this.dataset = {};
    this.listeners = {};
    this._text = '';
    this.value = '';
    this.checked = false;
    this.disabled = false;
    const self = this;
    this.classList = {
      contains: (k) => self.className.split(/\s+/).includes(k),
      add: (...ks) => { for (const k of ks) if (!self.classList.contains(k)) self.className = (self.className + ' ' + k).trim(); },
      remove: (...ks) => { self.className = self.className.split(/\s+/).filter(x => x && !ks.includes(x)).join(' '); },
      toggle: (k, on) => {
        if (on === undefined) on = !self.classList.contains(k);
        on ? self.classList.add(k) : self.classList.remove(k);
        return on;
      },
    };
  }
  get id(){ return this.attrs.id || ''; }
  set id(v){ this.attrs.id = v; }
  get className(){ return this.attrs.class || ''; }
  set className(v){ this.attrs.class = v; }
  get href(){ return this.attrs.href || ''; }
  set href(v){ this.attrs.href = v; }
  get type(){ return this.attrs.type || ''; }
  get title(){ return this.attrs.title || ''; }
  set title(v){ this.attrs.title = v; }
  get options(){ return this.children.filter(c => c.tagName === 'option'); }
  get files(){ return []; }
  get textContent(){ return this._text + this.children.map(c => c.textContent).join(''); }
  set textContent(v){ this.children = []; this._text = String(v); }
  get innerHTML(){ return this._html || ''; }
  set innerHTML(v){
    this.children = [];
    this._text = '';
    this._html = String(v);
    parseInto(this, this._html);
  }
  getAttribute(k){ return k in this.attrs ? this.attrs[k] : null; }
  setAttribute(k, v){
    this.attrs[k] = String(v);
    if (k === 'style') this.style = parseStyle(v);
  }
  removeAttribute(k){ delete this.attrs[k]; }
  hasAttribute(k){ return k in this.attrs; }
  appendChild(c){ if (c.parentNode) c.remove(); c.parentNode = this; this.children.push(c); return c; }
  append(...cs){ for (const c of cs) if (c instanceof El) this.appendChild(c); else this._text += c; }
  remove(){
    if (!this.parentNode) return;
    const sib = this.parentNode.children;
    sib.splice(sib.indexOf(this), 1);
    this.parentNode = null;
  }
  addEventListener(type, f){ (this.listeners[type] = this.listeners[type] || []).push(f); }
  removeEventListener(type, f){
    const l = this.listeners[type] || [];
    if (l.indexOf(f) >= 0) l.splice(l.indexOf(f), 1);
  }
  focus(){}
  click(){ if (this.onclick) return this.onclick({preventDefault(){}, target: this}); }
  closest(sel){ for (let e = this; e && e.tagName; e = e.parentNode) if (matches(e, sel)) return e; return null; }
  querySelectorAll(sel){
    const out = [];
    const walk = (e) => { for (const c of e.children){ if (matches(c, sel)) out.push(c); walk(c); } };
    walk(this);
    return out;
  }
  querySelector(sel){ return this.querySelectorAll(sel)[0] || null; }
  getElementById(id){
    for (const c of this.children){
      if (c.id === id) return c;
      const r = c.getElementById(id);
      if (r) return r;
    }
    return null;
  }
}
function parseStyle(s){
  const st = {};
  for (const decl of String(s).split(';')){
    const i = decl.indexOf(':');
    if (i > 0) st[decl.slice(0, i).trim().replace(/-(\w)/g, (_, c) => c.toUpperCase())] = decl.slice(i + 1).trim();
  }
  return st;
}
function parseInto(root, src){
  const re = /<!--[\s\S]*?-->|<\/([\w-]+)\s*>|<([\w-]+)((?:\s+[^\s=>\/]+(?:\s*=\s*(?:"[^"]*"|'[^']*'|[^\s>]+))?)*)\s*(\/?)>|([^<]+)/g;
  let cur = root, m;
  while ((m = re.exec(src))){
    if (m[1]){
      const tag = m[1].toLowerCase();
      for (let e = cur; e !== root; e = e.parentNode)
        if (e.tagName === tag){ cur = e.parentNode; break; }
    } else if (m[2]){
      const el = new El(m[2]);
      const are = /([^\s=>\/]+)(?:\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s>]+)))?/g;
      let a;
      while ((a = are.exec(m[3] || ''))){
        const v = a[2] !== undefined ? a[2] : a[3] !== undefined ? a[3] : a[4] !== undefined ? a[4] : '';
        el.setAttribute(a[1], v);
      }
      if ('value' in el.attrs) el.value = el.attrs.value;
      if ('checked' in el.attrs) el.checked = true;
      if ('disabled' in el.attrs) el.disabled = true;
      cur.appendChild(el);
      if (!m[4] && !VOID.has(el.tagName)) cur = el;
    } else if (m[5] && !m[0].startsWith('<!--')){
      if (cur.children.length === 0) cur._text += m[5];
    }
  }
}

// The page rules: only "display:none!important" rules, as the page promises.
const cssBlock = html.match(/<page-css> \*\/([\s\S]*?)\/\* <\/page-css> \*\//);
if (!cssBlock) throw new Error('no <page-css> block in index.html');
const pageRules = [];
for (const r of cssBlock[1].matchAll(/([^{}]+)\{([^}]*)\}/g)){
  if (!/^display:none!important$/.test(r[2].trim())) throw new Error('page rule does more than hide: ' + r[0]);
  pageRules.push(r[1].replace(/\s+/g, ' ').trim());
}
const visible = (el) => {
  if (!el) return false;
  for (let e = el; e && e.tagName; e = e.parentNode){
    if (e.style.display === 'none' || e.hasAttribute('hidden')) return false;
    if (pageRules.some(r => matches(e, r))) return false;
  }
  return true;
};

// --- the page's environment ---------------------------------------------
const body = html.match(/<body>([\s\S]*?)<script>/)[1];
const script = html.match(/<\/footer>\s*<script>([\s\S]*)<\/script>\s*<\/body>/)[1];

function boot(opts){
  const doc = new El('#document');
  const htmlEl = doc.appendChild(new El('html'));
  const bodyEl = htmlEl.appendChild(new El('body'));
  bodyEl.innerHTML = body;
  doc.documentElement = htmlEl;
  doc.body = bodyEl;
  doc.head = new El('head');
  doc.hidden = false;
  doc.createElement = (t) => new El(t);
  const loc = {pathname: '/', search: opts.search || '', hash: opts.hash || ''};
  const winListeners = {};
  const navigated = [];
  const env = {
    status: opts.status,           // null: /api/status answers the login gate's 401
    calls: opts.calls || [{ts: Date.now() / 1000, number: '+4930123', label: 'SPAM', votes: 9}],
    requests: [],                  // [url, method, body]
    answers: {},                   // url: [status, body], instead of the default
    alerts: [],
  };
  const setHash = (h) => {
    const before = loc.hash;
    loc.hash = h === '#' ? '' : h;
    if (loc.hash !== before) env.pendingHashchange = true;
  };
  const location = {
    get hash(){ return loc.hash; },
    set hash(h){ setHash(h.startsWith('#') ? h : '#' + h); },
    get pathname(){ return loc.pathname; },
    get search(){ return loc.search; },
    get href(){ return loc.pathname + loc.search + loc.hash; },
    set href(u){ navigated.push(u); },
  };
  const history = {
    replaceState(_s, _t, url){
      const m = /^([^?#]*)(\?[^#]*)?(#.*)?$/.exec(url);
      loc.pathname = m[1]; loc.search = m[2] || ''; loc.hash = m[3] || '';
    },
  };
  const json = (status, obj) => ({
    ok: status >= 200 && status < 300, status,
    json: async () => obj, text: async () => JSON.stringify(obj),
  });
  const fetch = async (url, init) => {
    env.requests.push([url, init && init.method || 'GET', init && init.body]);
    if (env.answers[url]) return json(...env.answers[url]);
    if (url === 'api/status')
      return env.status ? json(200, env.status) : json(401, {ok: false, reason: 'login_required'});
    if (env.status === null) return json(401, {ok: false, reason: 'login_required'});
    if (url.startsWith('api/calls?') || url === 'api/calls')
      return json(200, {calls: env.calls, total: env.calls.length});
    if (url === 'api/errors') return json(200, {errors: []});
    if (url.startsWith('api/i18n/ui')) return json(200, {'@@locale': 'de'});
    return json(200, {ok: true});
  };
  const storage = () => {
    const m = new Map();
    return {getItem: (k) => m.has(k) ? m.get(k) : null, setItem: (k, v) => m.set(k, String(v)),
            removeItem: (k) => m.delete(k)};
  };
  const sandbox = {
    document: doc, location, history, fetch, console,
    navigator: {language: 'de-DE', languages: ['de-DE']},
    localStorage: storage(), sessionStorage: opts.sessionStorage || storage(),
    setTimeout: () => 0, clearTimeout: () => {},
    setInterval: () => 1, clearInterval: () => {},
    URLSearchParams, URL, TextDecoder, TextEncoder, Blob, AbortController,
    alert: (m) => env.alerts.push(m), confirm: () => true,
    addEventListener: (t, f) => (winListeners[t] = winListeners[t] || []).push(f),
    open: () => null,
  };
  doc.addEventListener = () => {};
  sandbox.window = sandbox;
  vm.createContext(sandbox);
  vm.runInContext(script + '\n;this.__pb = {route, refreshAll};', sandbox, {filename: 'index.html'});
  const page = {
    env, doc, sandbox, navigated, loc,
    $: (id) => doc.getElementById(id),
    shown: (id) => visible(doc.getElementById(id)),
    // A hash change from the address bar or the browser's back button.
    async go(h){
      setHash(h);
      if (env.pendingHashchange){
        env.pendingHashchange = false;
        for (const f of winListeners.hashchange || []) f({});
      }
      await settle();
    },
    async poll(){ await sandbox.__pb.refreshAll(); },
  };
  return page;
}
const settle = () => new Promise((r) => setTimeout(r, 20));

const status = (o) => Object.assign({
  ui_lang: 'de', ui_lang_set: true,
  i18n: {have_ui_pack: true, ever_ran: true, running: false, sync_lang: 'de'},
  sip: {host: 'fritz.box', user: 'pb', registered: true, registered_for_s: 60},
  phoneblock: {token_set: true, token_ok: true},
  counters: {total: 3, spam_blocked: 1, legitimate: 2, errors: 0},
  calls: {log_known: true},
  auth: {enabled: false},
  uptime_s: 100, firmware_version: '2.0.3', ip_address: '192.0.2.1',
}, o || {});

let fail = 0;
const check = (ok, what) => { if (!ok){ fail++; console.error('FAIL ' + what); } };
const START = ['statusSection', 'callsSection', 'callsClear'];
const SETTINGS = ['regionSection', 'callsCfgSection', 'countersReset', 'callsLogKnown',
  'thresholdsSection', 'errorsSection', 'annSection', 'authSection', 'fwSection'];
const onlyStart = (p, what) => {
  for (const id of START) check(p.shown(id), what + ': ' + id + ' shown');
  for (const id of SETTINGS) check(!p.shown(id), what + ': ' + id + ' hidden');
};
const onlySettings = (p, what) => {
  for (const id of START) check(!p.shown(id), what + ': ' + id + ' hidden');
  for (const id of SETTINGS) check(p.shown(id), what + ': ' + id + ' shown');
};

process.on('unhandledRejection', (e) => { fail++; console.error('FAIL unhandled: ' + (e && e.stack || e)); });

(async () => {
  // Start page, then the settings through the header link, then back.
  {
    const p = boot({status: status()});
    await settle();
    onlyStart(p, 'start page');
    check(p.$('settingsLink').textContent === 'Einstellungen' || p.$('settingsLink').textContent === 'nav.settings',
      'the start page links to the settings');
    check(p.$('settingsLink').attrs.href === '#/settings', 'the settings link targets #/settings');
    check(p.$('homeLink').textContent === '', 'no back link on the start page');
    check(p.$('countersReset').closest('#callsCfgSection'), '"reset counters" is in the settings section');
    check(p.$('callsLogKnown').closest('#callsCfgSection'), '"log known callers" is in the settings section');
    check(p.$('callsClear').closest('#callsSection'), '"clear list" is in the call list');

    const status0 = p.$('statusSection');
    p.$('mailHost').value = 'typed, not saved';
    await p.go('#/settings');
    onlySettings(p, 'settings page');
    check(p.$('settingsLink').textContent === '', 'no settings link on the settings page');
    check(p.$('homeLink').textContent !== '', 'the settings page links back');
    check(p.$('statusSection') === status0, 'the page switch keeps the DOM');
    check(p.$('mailHost').value === 'typed, not saved', 'unsaved input survives the switch');
    await p.poll();
    check(p.$('mailHost').value === 'typed, not saved', 'unsaved input survives a poll');
    onlySettings(p, 'settings page after a poll');

    // Browser back.
    await p.go('#/');
    onlyStart(p, 'back to the start page');
    check(p.$('statusSection') === status0, 'back keeps the DOM');
    await p.poll();
    onlyStart(p, 'start page after a poll');

    // Through a setup page and back: rebuilt, start page again.
    await p.go('#/setup/token');
    check(!p.$('statusSection'), 'a setup page replaces the dashboard');
    check(p.$('settingsLink').textContent === '', 'no settings link on a setup page');
    await p.go('#/settings');
    onlySettings(p, 'settings after a setup page');
  }

  // Opening #/settings directly, and reloading it.
  for (const what of ['opened directly', 'reloaded']){
    const p = boot({status: status(), hash: '#/settings'});
    await settle();
    onlySettings(p, 'settings ' + what);
  }

  // Login on both pages, and back to the page asked for after the sign-in.
  for (const hash of ['#/', '#/settings']){
    const ss = (() => { const m = new Map(); return {getItem: (k) => m.has(k) ? m.get(k) : null,
      setItem: (k, v) => m.set(k, String(v)), removeItem: (k) => m.delete(k)}; })();
    const p = boot({status: null, hash, sessionStorage: ss});
    await settle();
    check(p.shown('loginSection'), hash + ': the login shows');
    for (const id of START.concat(SETTINGS)) check(!p.shown(id), hash + ': ' + id + ' hidden behind the login');
    await p.poll();
    check(p.shown('loginSection'), hash + ': the login stays after a poll');
    p.$('loginButton').click();
    check(p.navigated[p.navigated.length - 1] === 'auth/start', hash + ': the login button signs in');
    // The callback lands on "/" (web_auth.c): a fresh page without the hash.
    const q = boot({status: status(), hash: '', sessionStorage: ss});
    await settle();
    check((q.loc.hash || '#/') === hash, hash + ': back on the page asked for after the sign-in');
    check(!q.shown('loginSection'), hash + ': no login after the sign-in');
    if (hash === '#/') onlyStart(q, 'start page after the sign-in');
    else onlySettings(q, 'settings after the sign-in');
    const r = boot({status: status(), hash: '', sessionStorage: ss});
    await settle();
    check((r.loc.hash || '#/') === '#/', hash + ': the return applies once');
  }
  // A session ending while on the settings page shows the login there.
  {
    const p = boot({status: status(), hash: '#/settings'});
    await settle();
    p.env.status = null;
    await p.poll();
    check(p.shown('loginSection'), 'expired session on the settings page: the login shows');
    for (const id of SETTINGS) check(!p.shown(id), 'expired session: ' + id + ' hidden');
  }

  // Incomplete setup: the setup steps on the start page, language and
  // country reachable there (#505).
  {
    const p = boot({status: status({sip: {host: '', user: ''}, phoneblock: {token_set: false}})});
    await settle();
    check(p.shown('heroSlot') && p.$('heroSlot').querySelector('.hero'), 'setup: the steps show on the start page');
    check(p.shown('regionSection'), 'setup: language and country on the start page');
    for (const id of ['statusSection', 'callsSection', 'callsCfgSection', 'thresholdsSection'])
      check(!p.shown(id), 'setup: ' + id + ' hidden');
    await p.go('#/settings');
    check(!p.shown('heroSlot'), 'setup: no setup steps on the settings page');
    check(p.shown('regionSection'), 'setup: language and country on the settings page');
    // Setup finished: the region section leaves the start page.
    p.env.status = status();
    await p.go('#/');
    onlyStart(p, 'setup finished');
  }

  // Problems stay on the start page with their repair buttons.
  {
    const p = boot({status: status({sip: {host: 'fritz.box', user: 'pb', registered: false},
                                    phoneblock: {token_set: true, token_ok: false}})});
    await settle();
    check(p.shown('statusSection'), 'problem: status on the start page');
    check(p.$('sipPill').className.includes('warn'), 'problem: registration not reached');
    check(p.shown('sipCta') && p.$('sipCta').attrs.href === '#/setup/sip', 'problem: the SIP repair button shows');
    check(p.$('tokenPill').className.includes('bad'), 'problem: token rejected');
    check(p.shown('tokenRenew'), 'problem: the token repair button shows');
  }

  // "Settings only" without a login (#890): the fields web.c sends then.
  const guestStatus = (readonly, o) => Object.assign({
    firmware_version: '2.0.3', uptime_s: 100, ip_address: '192.0.2.1', ui_lang: 'de',
    i18n: {have_ui_pack: true, running: false, ever_ran: true, sync_lang: 'de'},
    sip: {registered: true, registered_for_s: 60},
    phoneblock: {token_ok: true, last_api_ms: 120, last_api_failed: false},
    phonebook: {available: true},
    counters: {total: 3, spam_blocked: 1, legitimate: 2, errors: 0},
    recording: {available: false},
    auth: {enabled: true, level: 'settings', readonly, logged_in: false},
  }, o || {});
  const rows = [
    {age_s: 5, number: '+4930001', label: '(DE) 030 001', assessment: 'unknown'},
    {age_s: 6, number: '+4930002', assessment: 'spam', direct_votes: 9},
    {age_s: 7, number: '+4930003', assessment: 'name_pattern', display: 'Umfrage'},
  ];
  // The user's own number that was called (#916): under the caller's number,
  // escaped, and nothing where it is not known.
  {
    const p = boot({status: guestStatus(false), calls: [
      Object.assign({called: '+493012345601'}, rows[0]),
      Object.assign({called: '<b>1</b>'}, rows[1]), rows[2]]});
    await settle();
    await p.poll();
    const cells = p.$('callsBody').children.map(tr => tr.children[1]);
    check(cells[0].textContent.includes('030 001') && cells[0].textContent.includes('→ +493012345601'),
      'called number: shown under the caller\'s number');
    // (The stub DOM keeps entities as they are.)
    check(cells[1].textContent.includes('&lt;b&gt;1&lt;/b&gt;') && cells[1].querySelectorAll('b').length === 0,
      'called number: escaped');
    check(cells[2].textContent === '+4930003', 'called number: nothing when not known');
  }
  const asked = (p, url) => p.env.requests.some(r => r[0] === url);
  const buttons = (p, attr) => p.$('callsBody').querySelectorAll('button[' + attr + ']').length;
  {
    const p = boot({status: guestStatus(false), calls: rows});
    await settle();
    await p.poll();
    onlyStart(p, 'guest');
    check(!p.shown('loginSection'), 'guest: no login on the start page');
    check(p.$('callsBody').children.length === 3, 'guest: the call list shows');
    check(p.$('callsBody').querySelectorAll('a').length === 0, 'guest: numbers are no links');
    check(p.$('callsBody').textContent.includes('030 001') && p.$('callsBody').textContent.includes('+4930002'),
      'guest: the numbers show');
    check(buttons(p, 'data-spamnum') === 1 && buttons(p, 'data-pbnum') === 2 && buttons(p, 'data-wlnum') === 1,
      'guest: the call actions show');
    check(!asked(p, 'api/errors'), 'guest: the log is not polled');
    for (const id of ['sipCta', 'tokenTest', 'tokenRenew', 'tokenCta', 'langSelect'])
      check(!p.shown(id), 'guest: ' + id + ' hidden');
    check(!/undefined|NaN/.test(p.$('statusSection').textContent), 'guest: no gaps in the status');
    check(!p.env.requests.some(r => r[1] !== 'GET'), 'guest: the page changes nothing by itself');
    check(p.$('mailHost').value === '' && !asked(p, 'api/phonebooks'), 'guest: no settings loaded');

    // The header link to the settings: the login, and back from it.
    check(p.$('settingsLink').attrs.href === '#/settings', 'guest: the header links to the settings');
    await p.go('#/settings');
    check(p.shown('loginSection'), 'guest: the settings show the login');
    for (const id of START.concat(SETTINGS)) check(!p.shown(id), 'guest, settings: ' + id + ' hidden');
    p.$('loginButton').click();
    check(p.navigated.pop() === 'auth/start', 'guest: the login button signs in');
    await p.go('#/');
    onlyStart(p, 'guest, back from the login');
    check(!p.shown('loginSection'), 'guest: back on the start page without the login');
    const full = status({auth: {enabled: true, level: 'settings', readonly: false, logged_in: true, user: 'owner'},
      mail: {host: 'mail.example'}});
    const q = boot({status: full, calls: rows, sessionStorage: p.sandbox.sessionStorage});
    await settle();
    check(q.loc.hash === '#/settings', 'guest: back in the settings after the sign-in');
    onlySettings(q, 'signed in');
    check(q.$('mailHost').value === 'mail.example', 'signed in: the forms are filled');
    await q.go('#/');
    check(q.$('callsBody').querySelectorAll('a').length === 3, 'signed in: the numbers are links');
    check(asked(q, 'api/errors'), 'signed in: the log is polled');
    for (const id of ['sipCta', 'tokenTest', 'tokenRenew', 'langSelect'])
      check(q.shown(id), 'signed in: ' + id + ' shown');

    // Signed in in another tab: the forms are filled with the real values.
    p.env.status = full;
    await p.poll();
    await p.go('#/settings');
    onlySettings(p, 'signed in in another tab');
    check(p.$('mailHost').value === 'mail.example', 'signed in in another tab: the forms are filled');
  }
  // A failed sign-in from the settings does not lock the start page.
  {
    const p = boot({status: guestStatus(false), search: '?login_error=mismatch', hash: '#/settings'});
    await settle();
    check(p.shown('loginSection') && p.shown('loginError'), 'failed sign-in: the reason shows');
    await p.go('#/');
    onlyStart(p, 'after a failed sign-in');
  }
  // Read-only without a login: no actions, the rest stays.
  {
    const p = boot({status: guestStatus(true), calls: rows});
    await settle();
    check(p.shown('statusSection') && p.shown('callsSection'), 'read-only: status and calls show');
    check(p.$('callsBody').children.length === 3, 'read-only: the call list shows');
    check(p.$('callsBody').querySelectorAll('button').length === 0, 'read-only: no call actions');
    check(!p.shown('callsClear'), 'read-only: no "clear list"');
  }
  // Refused actions say why: the page was open before the level changed.
  {
    const p = boot({status: guestStatus(false), calls: rows});
    await settle();
    const refusal = [401, {ok: false, reason: 'login_required'}];
    const needsLogin = (text) => text === 'login.required';
    p.env.answers['api/calls/clear'] = refusal;
    await p.$('callsClear').click();
    check(p.env.alerts.length === 1 && needsLogin(p.env.alerts[0]), 'refused "clear list": the reason shows');
    const click = (attr) => p.$('callsBody').onclick({target: p.$('callsBody').querySelector('button[' + attr + ']')});
    for (const [attr, url, save, msg] of [['data-spamnum', 'api/rate', 'pbSpamSave', 'pbSpamMsg'],
                                          ['data-wlnum', 'api/whitelist', 'pbWlSave', 'pbWlMsg'],
                                          ['data-pbnum', 'api/phonebook/add', 'pbSave', 'pbDlgMsg']]){
      p.env.answers[url] = refusal;
      click(attr);
      if (p.$('pbName')) p.$('pbName').value = 'Jane';
      await p.$(save).click();
      check(needsLogin(p.$(msg).textContent), 'refused ' + url + ': the reason shows in the dialog');
    }
    // No (or no longer existing) phone book: said, not asked.
    for (const code of ['no_phonebook', 'phonebook_moved', 'not_writable']){
      p.env.answers['api/phonebook/add'] = [409, {ok: false, code}];
      click('data-pbnum');
      p.$('pbName').value = 'Jane';
      await p.$('pbSave').click();
      check(p.$('pbDlgMsg').textContent === 'pb.dialog.error.login', code + ' without a login: the dialog says so');
      check(!p.shown('pbBookRow') && !asked(p, 'api/phonebooks'), code + ' without a login: no choice offered');
    }
  }
  // A caller added to an existing contact (#918).
  {
    const p = boot({status: status({phonebook: {available: true}}), calls: rows});
    await settle();
    const msg = () => p.$('pbDlgMsg').textContent;
    const posted = () => p.env.requests.filter(r => r[0] === 'api/phonebook/add').map(r => String(r[2])).pop();
    const option = (o) => p.$('pbContact').options.map(o);
    const book = p.$('callsBody');
    const add = book.querySelector('button[data-pbnum]');
    add.dataset.pbnum = add.attrs['data-pbnum'];   // the stub DOM does not
    book.onclick({target: add});
    check(p.$('pbMode').value === 'new' && p.shown('pbNameRow') && p.shown('pbVipRow')
      && !p.shown('pbFindRow') && !p.shown('pbContactRow'), 'dialog: a new contact by default');
    p.$('pbMode').value = 'existing';
    p.$('pbMode').onchange();
    check(!p.shown('pbNameRow') && !p.shown('pbVipRow') && p.shown('pbFindRow') && !p.shown('pbContactRow')
      && p.shown('pbType'), 'existing contact: search and number type');
    check(p.$('pbTitle').textContent === 'pb.dialog.title.existing'
      && p.$('pbSave').textContent === 'pb.dialog.add', 'existing contact: title and button');
    await p.$('pbSave').click();
    check(msg() === 'pb.dialog.error.contact' && !posted(), 'nothing chosen: nothing sent');
    p.$('pbQuery').value = '  ';
    await p.$('pbFind').click();
    check(msg() === 'pb.dialog.error.query' && !p.env.requests.some(r => r[0].startsWith('api/phonebook/')),
      'empty search text: nothing sent');
    // No phone book chosen yet: asked for, and used for both requests.
    p.$('pbQuery').value = 'Jä & <b>';
    const url = 'api/phonebook/search?q=J%C3%A4+%26+%3Cb%3E';
    p.env.answers[url] = [409, {ok: false, code: 'no_phonebook'}];
    p.env.answers['api/phonebooks'] = [200, {ok: true, selected: '', phonebooks: [
      {id: 1, name: 'Familie', writable: true}, {id: 2, name: 'Google', writable: false}]}];
    await p.$('pbFind').click();
    check(p.shown('pbBookRow') && msg() === 'pb.dialog.pick.existing', 'no phone book: asked for');
    p.$('pbBook').value = '1';
    p.$('pbBook').selectedIndex = 0;
    p.env.answers[url + '&phonebook_id=1'] = [200, {ok: true, more: true,
      contacts: [{uid: '7', name: 'Jä & <b>x</b>'}, {uid: '9', name: 'Jä & <b>'}]}];
    let prevented = false;
    await p.$('pbQuery').onkeydown({key: 'Enter', preventDefault(){ prevented = true; }});
    check(prevented && p.shown('pbContactRow') && String(option(o => o.value)) === '7,9'
      && option(o => o.textContent)[0] === 'Jä & <b>x</b>' && !p.$('pbFind').disabled, 'the contacts found are listed');
    check(msg() === 'pb.dialog.search.more', 'more matches: said');
    p.$('pbContact').value = '9';
    p.$('pbType').value = 'mobile';
    for (const [code, want] of [['has_number', 'has_number'], ['no_contact', 'no_contact'],
                                ['contact_too_large', 'too_large'], ['box_login', 'box_login']]){
      p.env.answers['api/phonebook/add'] = [409, {ok: false, code}];
      await p.$('pbSave').click();
      check(msg() === 'pb.dialog.error.' + want && !p.$('pbSave').disabled, code + ': the dialog says so');
    }
    p.env.answers['api/phonebook/add'] = [200, {ok: true, name: 'Jä'}];
    await p.$('pbSave').click();
    check(msg() === 'pb.dialog.added', 'added: the dialog says so');
    check(posted() === 'number=%2B4930001&type=mobile&uid=9&phonebook_id=1&phonebook_name=Familie',
      'the contact, type and phone book are sent: ' + posted());
    // Another phone book has other contacts.
    p.$('pbBook').onchange();
    check(!p.shown('pbContactRow') && !p.$('pbContact').options.length, 'other phone book: the contacts are gone');
    p.env.answers[url + '&phonebook_id=1'] = [200, {ok: true, more: false, contacts: []}];
    await p.$('pbFind').click();
    check(msg() === 'pb.dialog.search.none' && !p.shown('pbContactRow'), 'no match: said');
    // Without a login there is no choice of a phone book.
    p.env.status = guestStatus(false);
    await p.poll();
    book.onclick({target: book.querySelector('button[data-pbnum]')});
    p.$('pbMode').value = 'existing';
    p.$('pbMode').onchange();
    p.$('pbQuery').value = 'Jä & <b>';
    await p.$('pbFind').click();
    check(msg() === 'pb.dialog.error.login' && !p.shown('pbBookRow'), 'search without a login and phone book: said');
  }
  // Access protection section: the three levels.
  {
    const p = boot({status: status({auth: {enabled: false, level: 'off', readonly: false, logged_in: false}}),
                    hash: '#/settings'});
    await settle();
    const sel = p.$('authLevel');
    check(sel.value === 'off' && p.shown('authLevel') && !p.shown('authReadonly') && !p.shown('authLogout'),
      'level off: only the selection');
    for (const l of ['settings', 'all']){
      sel.value = l;
      sel.onchange();
      check(p.navigated.pop() === 'auth/start?activate=1&level=' + l, 'off -> ' + l + ' goes through the sign-in');
    }
    const on = (level, readonly) => status({auth: {enabled: true, level, readonly, logged_in: true, user: 'owner'}});
    const posted = () => p.env.requests.filter(r => r[1] === 'POST').map(r => [r[0], String(r[2] || '')]).pop();
    p.env.status = on('all', false);
    await p.poll();
    check(sel.value === 'all' && !p.shown('authReadonly') && p.shown('authLogout'), 'level everything shown');
    sel.value = 'settings';
    sel.onchange();
    await settle();
    check(String(posted()) === 'api/config,auth_level=settings&auth_readonly=0', 'all -> settings is saved');
    p.env.status = on('settings', false);
    await p.poll();
    const ro = p.$('authReadonly');
    check(sel.value === 'settings' && p.shown('authReadonly') && !ro.checked, 'level settings shown with its option');
    ro.checked = true;
    ro.onchange();
    await settle();
    check(String(posted()) === 'api/config,auth_readonly=1', 'the read-only option is saved');
    // A refused change is undone and said.
    p.env.answers['api/config'] = [401, {ok: false, reason: 'login_required'}];
    sel.value = 'all';
    sel.onchange();
    await settle();
    check(sel.value === 'settings' && p.env.alerts.length === 1, 'a refused level change is undone and said');
    sel.value = 'off';
    sel.onchange();
    await settle();
    check(posted()[0] === 'auth/disable', '-> off disables the protection');
    // Home Assistant's own login protects the page there (#845).
    const q = boot({status: status({phoneblock: {token_set: true, token_ok: true, token_signin: false},
      auth: {enabled: false, level: 'off'}}), hash: '#/settings'});
    await settle();
    check(!q.shown('authSection'), 'behind ingress the section stays hidden');
  }

  // The poll on either page, the sections of the other page hidden.
  {
    const p = boot({status: status()});
    await settle();
    for (const h of ['#/settings', '#/']){
      await p.go(h);
      let err = null;
      try { await p.poll(); } catch (e){ err = e; }
      check(!err, 'poll on ' + h + ' does not throw' + (err ? ': ' + err.stack : ''));
    }
  }

  if (fail){ console.error('page_split_js_check: ' + fail + ' failure(s)'); process.exit(1); }
  console.log('page_split_js_check: all checks passed');
})();

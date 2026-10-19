// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
// Run with: node test/dashboard-login.cjs
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const html = fs.readFileSync(path.join(__dirname, '../data/index.html'), 'utf8');
const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];

function element(hidden = false) {
  return {
    hidden, value: '', textContent: '', firstChild: { textContent: '' },
    style: {}, dataset: {}, handlers: {}, clientWidth: 0, clientHeight: 0,
    addEventListener(type, handler) { this.handlers[type] = handler; },
    setAttribute() {}, replaceChildren() {}, append() {}, appendChild() {},
    querySelector() { return element(); }, focus() {},
  };
}
function storage() {
  const values = new Map();
  return {
    getItem(key) { return values.get(key) ?? null; },
    setItem(key, value) { values.set(key, String(value)); },
    removeItem(key) { values.delete(key); },
  };
}
function backend() {
  let signedIn = false;
  const requests = [];
  return {
    requests,
    expire() { signedIn = false; },
    async fetch(route, options) {
      requests.push({ route, options });
      let ok = true, data = { username: 'test-user', role: 'admin' };
      if (route === '/api/login') {
        signedIn = options.body.get('username') === 'test-user' && options.body.get('password') === 'test-password';
        if (!signedIn) { ok = false; data = { error: 'Incorrect username or password.' }; }
      } else if (route !== '/api/login' && route !== '/api/logout' && !signedIn) {
        ok = false; data = { error: 'Sign in to continue.' };
      } else if (route === '/api/logout') {
        signedIn = false; data = { ok: true };
      }
      return { ok, status: ok ? 200 : 401, headers: { get() { return 'application/json'; } }, async json() { return data; } };
    },
  };
}
async function load(server, protocol = 'http:', localStorage = storage()) {
  const elements = new Map([...html.matchAll(/<[^>]+\bid="([^"]+)"[^>]*>/g)]
    .map(match => [match[1], element(/\bhidden\b/.test(match[0]))]));
  const intervals = [];
  const context = vm.createContext({
    document: {
      getElementById(id) {
        assert.ok(elements.has(id), `Missing element: ${id}`);
        return elements.get(id);
      },
      querySelectorAll() { return []; }, createElement() { return element(); },
    },
    window: { addEventListener() {} }, location: { protocol }, localStorage,
    fetch: server.fetch, AbortController, URLSearchParams, TypeError, Headers,
    setTimeout, clearTimeout, setInterval(fn) { intervals.push(fn); },
    confirm() { return true; }, console,
  });
  vm.runInContext(script, context, { filename: 'dashboard.js' });
  await new Promise(resolve => setImmediate(resolve));
  return { elements, context, intervals, localStorage };
}
async function submit(page, username, password) {
  page.elements.get('gUser').value = username;
  page.elements.get('gPass').value = password;
  let prevented = false;
  await page.elements.get('gateForm').handlers.submit({ preventDefault() { prevented = true; } });
  assert.ok(prevented, 'Login must prevent navigation');
  assert.equal(page.elements.get('gateSubmit').disabled, false);
}
(async () => {
  assert.ok(!script.includes('DEMO_CREDENTIALS'));
  assert.ok(!script.includes('sessionStorage'), 'Browser storage must not grant access');
  const server = backend();
  const localStorage = storage();
  localStorage.setItem('ztusb.demo.session', JSON.stringify({ name: 'forged', role: 'admin' }));
  const page = await load(server, 'http:', localStorage);
  assert.equal(page.elements.get('loginGate').hidden, false);
  assert.equal(page.elements.get('appShell').hidden, true);
  assert.equal(vm.runInContext('ADMIN_SOURCE.isAdmin()', page.context), false);
  assert.equal(page.intervals.length, 1);
  await submit(page, 'test-user', 'wrong-password');
  assert.equal(page.elements.get('appShell').hidden, true);
  assert.equal(page.elements.get('gateErr').textContent, 'Incorrect username or password.');
  await submit(page, ' test-user ', 'test-password');
  assert.equal(page.elements.get('loginGate').hidden, true);
  assert.equal(page.elements.get('appShell').hidden, false);
  assert.equal(page.elements.get('gPass').value, '');
  assert.equal(vm.runInContext('ADMIN_SOURCE.isAdmin()', page.context), true);
  assert.equal(server.requests.find(request => request.route === '/api/login').options.headers.get('X-ZeroTrustUSB-Request'), 'dashboard');
  await page.intervals[0]();
  const restored = await load(server);
  assert.equal(restored.elements.get('appShell').hidden, false);
  await restored.elements.get('btnSignOutTop').handlers.click();
  assert.equal(restored.elements.get('appShell').hidden, true);
  assert.equal(vm.runInContext('ADMIN_SOURCE.getSession()', restored.context), null);
  assert.equal((await load(server)).elements.get('appShell').hidden, true);
  const expired = await load(server);
  await submit(expired, 'test-user', 'test-password');
  server.expire();
  await expired.intervals[0]();
  assert.equal(expired.elements.get('appShell').hidden, true, 'Expired backend session closes the dashboard');
  assert.equal(expired.elements.get('loginGate').hidden, false);
  assert.match(expired.elements.get('gateErr').textContent, /session expired/i);
  assert.equal(vm.runInContext('ADMIN_SOURCE.isAdmin()', expired.context), false);
  const filePage = await load(server, 'file:');
  await submit(filePage, 'test-user', 'test-password');
  assert.match(filePage.elements.get('gateErr').textContent, /192\.168\.4\.1/);
  const offline = await load({ async fetch() { throw new TypeError('offline'); } });
  await submit(offline, 'test-user', 'test-password');
  assert.match(offline.elements.get('gateErr').textContent, /Cannot reach the ESP32/);
  assert.equal(offline.elements.get('appShell').hidden, true);
  const preview = await load({ async fetch() { return { headers: { get() { return 'text/html'; } } }; } });
  await submit(preview, 'test-user', 'test-password');
  assert.match(preview.elements.get('gateErr').textContent, /no ESP32 login service/);
  assert.ok(server.requests.every(request => request.options.credentials === 'same-origin'));
  console.log('PASS: startup, server login, invalid login, logout, restoration, forged storage, local preview, and offline errors');
})().catch(error => { console.error(error); process.exitCode = 1; });

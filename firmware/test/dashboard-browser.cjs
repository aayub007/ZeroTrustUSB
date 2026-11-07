// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
// Browser smoke test with a mock ESP32 API; requires Chrome and Node 22.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const http = require('node:http');
const zlib = require('node:zlib');
const crypto = require('node:crypto');
const os = require('node:os');
const path = require('node:path');
const { spawn } = require('node:child_process');
const root = path.join(__dirname, '..');
const live = process.env.LIVE_ESP32 === '1';
function credential(name) {
  const source = fs.readFileSync(path.join(root, 'include/secrets.h'), 'utf8');
  const match = source.match(new RegExp('(?:#define\\s+' + name + '\\s+|' + name + '\\s*=\\s*)("(?:[^"\\\\]|\\\\.)*")'));
  assert.ok(match, `Missing credential setting: ${name}`);
  return JSON.parse(match[1]);
}
const username = live ? credential('DASHBOARD_USERNAME') : 'test-user';
const password = live ? credential('DASHBOARD_PASSWORD') : 'test-password';
const errors = [];
const sessions = new Set();
let registry = [{uid:'63 DE 5E F6',name:'admin-Aayush',role:'Admin',enabled:true},{uid:'83 96 62 19',name:'Shreya',role:'Employee',enabled:true}];
let registryRevision=1;
const hardwareState = {
  bootId:'browser-test', uptimeMs:123000, demo:{blinkEnabled:false},
  reader:{ready:true,version:0x92},
  card:{sequence:1,uid:'63 DE 5E F6',name:'admin-Aayush',role:'Admin',result:'admin_recognized',scannedAtMs:100000,colour:'BLUE'},
  rgb:{colour:'BLUE',ledCount:16,pin:42,reason:'Admin recognized'},
  usb:{state:'none',requestId:1,switchInserted:false},
  log:[{id:1,atMs:100000,kind:'rfid',message:'63 DE 5E F6 | admin-Aayush | Admin | admin_recognized'}]
};
const server = http.createServer(async (req, res) => {
  if (!req.url.startsWith('/api/')) {
    const html = fs.readFileSync(path.join(root, 'data/index.html'));
    const inlineScript=html.toString('utf8').replace(/\r\n?/g,'\n').match(/<script>([\s\S]*?)<\/script>/)[1];
    const digest=crypto.createHash('sha256').update(inlineScript).digest('base64');
    res.setHeader('Content-Security-Policy',`default-src 'self'; script-src 'sha256-${digest}'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; connect-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'`);
    res.setHeader('X-Content-Type-Options','nosniff');
    if ((req.headers['accept-encoding'] || '').includes('gzip')) {
      res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8', 'Content-Encoding': 'gzip' });
      res.end(zlib.gzipSync(html));
    } else {
      res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' });
      res.end(html);
    }
    return;
  }
  res.setHeader('Content-Type', 'application/json');
  res.setHeader('Cache-Control', 'no-store');
  const signedIn = sessions.has(req.headers.cookie);
  if(req.method==='POST' && req.headers['x-zerotrustusb-request']!=='dashboard') {res.writeHead(403);res.end('{"error":"Dashboard request header required"}');return;}
  if (req.url === '/api/login') {
    let body = '';
    for await (const chunk of req) body += chunk;
    const params = new URLSearchParams(body);
    if (params.get('username') !== 'test-user' || params.get('password') !== 'test-password') {
      res.writeHead(401); res.end(JSON.stringify({ error: 'Incorrect username or password.' })); return;
    }
    sessions.add('ztusb_session=browser-test');
    res.setHeader('Set-Cookie', 'ztusb_session=browser-test; Path=/; HttpOnly; SameSite=Strict');
  } else if (req.url === '/api/logout') {
    sessions.delete(req.headers.cookie);
    res.setHeader('Set-Cookie', 'ztusb_session=; Path=/; Max-Age=0');
    res.end('{"ok":true}'); return;
  } else if (!signedIn) {
    res.writeHead(401); res.end('{"error":"Sign in to continue."}'); return;
  }
  if (req.url === '/api/cards') {
    res.end(JSON.stringify({editable:true,revision:registryRevision,cards:registry})); return;
  }
  if (req.url === '/api/state') { res.end(JSON.stringify({...hardwareState,registryRevision})); return; }
  if(['/api/inspection/start','/api/inspection/stop'].includes(req.url)) {
    assert.equal(req.method,'POST');
    let body='';for await(const chunk of req) body+=chunk;
    const p=hardwareState.inspection;
    if(req.url.endsWith('/start')) {
      assert.equal(new URLSearchParams(body).get('bootId'),hardwareState.bootId);
      if(p.limiterReadbackMatched) {
        p.active=true;p.state='checking_power';p.reason='Checking VBUS design thresholds';p.enLow=false;p.oeHigh=true;
        res.writeHead(202);res.end('{"ok":true}');return;
      }
      p.state='blocked_configuration';
      p.reason='No verified current-limit configuration or validated INA219 output-voltage range exists. Inspection blocked.';
      res.writeHead(409);res.end(JSON.stringify({error:p.reason}));return;
    }
    p.active=false;p.state='stopped';p.reason='Inspection stopped; USB data disconnected, load disabled.';
    p.oeHigh=true;p.enLow=true;p.selectLow=true;
    res.end('{"ok":true}');return;
  }
  if (hardwareState.authorization && ['/api/usb/approve','/api/usb/reject','/api/usb/session/revoke'].includes(req.url)) {
    let body='';for await(const chunk of req)body+=chunk;
    const p=hardwareState.authorization,args=new URLSearchParams(body);
    if(args.get('insertion')!==p.insertion) {res.writeHead(409);res.end('{"error":"USB insertion changed; refresh and retry"}');return;}
    if(p.fault || req.url==='/api/usb/approve' && p.state!=='pending_admin') {res.writeHead(409);res.end('{"error":"Authorization not permitted"}');return;}
    if(req.url==='/api/usb/approve') {p.state='admin_ack';p.colour='BLUE';p.granted=true;p.authorizingRole='Dashboard administrator';p.authorizingId='test-user';p.reason='Admin approved; authorization granted';}
    else {p.state='denied';p.colour='RED';p.granted=false;p.reason='Rejected by administrator';}
    p.requiredAction=p.reason;res.end('{"ok":true}');return;
  }
  if (req.url === '/api/audio/control' && req.method==='POST') {
    let body=''; for await(const chunk of req) body+=chunk;
    const action=new URLSearchParams(body).get('action');
    if(!['tone','fah','nope','approved','stop'].includes(action)) {res.writeHead(400);res.end('{"error":"Unknown audio action"}');return;}
    const audio=hardwareState.speaker;
    if(!audio?.pwmReady) {res.writeHead(503);res.end('{"error":"Audio worker unavailable"}');return;}
    audio.state=action==='stop'?'stopped':'playing';audio.playing=action!=='stop';audio.busy=audio.playing;
    if(action!=='stop') audio.selected=action==='tone'?'tone:1000Hz/200ms':`/audio/${action}.wav`;
    res.writeHead(202);res.end(JSON.stringify({ok:true,speaker:audio}));return;
  }
  if (req.url.startsWith('/api/cards/')) {
    let body='';for await (const chunk of req) body+=chunk;
    const args=new URLSearchParams(body),uid=args.get('uid').trim().replace(/[:-]/g,' ').toUpperCase();
    const card=registry.find(c=>c.uid===uid);
    if(req.url==='/api/cards/add'){
      if(card){res.writeHead(409);res.end('{"error":"Card already registered"}');return;}
      registry.push({uid,name:args.get('name'),role:args.get('role')==='admin'?'Admin':'Employee',enabled:true});
    }else if(req.url==='/api/cards/remove'){registry=registry.filter(c=>c.uid!==uid);}
    else if(req.url==='/api/cards/update'){
      if(args.has('name'))card.name=args.get('name');if(args.has('enabled'))card.enabled=args.get('enabled')==='true';
    }
    ++registryRevision;res.end(JSON.stringify({editable:true,revision:registryRevision,cards:registry}));return;
  }
  if (req.url === '/api/demo/stop') {hardwareState.demo.blinkEnabled=false;res.end('{"ok":true}');return;}
  if (req.url === '/api/usb/simulation/request') {
    if(hardwareState.tamper?.latched || !hardwareState.sensors?.lightConnected || hardwareState.sensors.lux<5) {
      res.writeHead(409);res.end('{"error":"Restore valid light before requesting a simulated device."}');return;
    }
    ++hardwareState.usb.requestId;hardwareState.usb.state='awaiting_approval';
    hardwareState.rgb.colour='YELLOW';hardwareState.rgb.reason='Awaiting admin device approval';
    hardwareState.usbSimulation={hardwareControlled:false,dataConnected:false,powerOn:false};
    res.end('{"ok":true}');return;
  }
  if (req.url === '/api/usb/simulation/start') {
    if(hardwareState.tamper?.latched || !hardwareState.sensors?.lightConnected || hardwareState.sensors.lux<5) {
      res.writeHead(409);res.end('{"error":"Clear tamper and restore a valid reading of at least 5.00 lux before starting the simulation."}');return;
    }
    let body='';for await(const chunk of req)body+=chunk;
    if(hardwareState.usb.state!=='awaiting_approval' || new URLSearchParams(body).get('requestId')!==String(hardwareState.usb.requestId)) {
      res.writeHead(409);res.end('{"error":"Request changed."}');return;
    }
    hardwareState.usb.state='none';hardwareState.rgb.colour=hardwareState.card.colour;
    hardwareState.rgb.reason='Admin recognized';
    hardwareState.usbSimulation={hardwareControlled:false,dataConnected:true,powerOn:true};
    res.end('{"ok":true}');return;
  }
  if (req.url === '/api/usb/simulation/stop') {
    hardwareState.usb.state='denied';hardwareState.rgb.colour='RED';hardwareState.rgb.reason='Device request denied';
    hardwareState.usbSimulation={hardwareControlled:false,dataConnected:false,powerOn:false};
    res.end('{"ok":true}');return;
  }
  if(req.url==='/api/usb/reject') {
    let body='';for await(const chunk of req)body+=chunk;
    if(hardwareState.usb.state!=='awaiting_approval' || new URLSearchParams(body).get('requestId')!==String(hardwareState.usb.requestId)) {
      res.writeHead(409);res.end('{"error":"Request changed."}');return;
    }
    hardwareState.usb.state='denied';hardwareState.rgb.colour='RED';hardwareState.rgb.reason='Device request denied';
    hardwareState.usbSimulation={hardwareControlled:false,dataConnected:false,powerOn:false};
    res.end('{"ok":true}');return;
  }
  if (req.url === '/api/tamper/reset') {
    if (!hardwareState.sensors?.lightConnected || !Number.isFinite(hardwareState.sensors.lux) || hardwareState.sensors.lux<5) {
      res.writeHead(409);res.end('{"error":"Restore a valid enclosure light reading of at least 5.00 lux before clearing tamper."}');return;
    }
    hardwareState.tamper.latched=false;hardwareState.tamper.usbPolicyBlocked=false;
    hardwareState.usbSimulation={hardwareControlled:false,dataConnected:false,powerOn:false};
    hardwareState.usb.state='denied';hardwareState.rgb.colour='BLUE';
    res.end('{"ok":true}');return;
  }
  if (req.url === '/api/card/reset') {hardwareState.card={sequence:hardwareState.card.sequence,uid:'',name:'',role:'None',result:'no_scan',scannedAtMs:null,colour:'RED'};hardwareState.rgb.colour='RED';hardwareState.rgb.reason='No card scanned';res.end('{"ok":true}');return;}
  res.end('{"username":"test-user","role":"admin"}');
});
let browser, socket;
(async () => {
  if (!live) await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
  const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'ztusb-browser-'));
  browser = spawn('C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    ['--headless=new', '--disable-gpu', '--no-first-run', '--no-default-browser-check',
      '--remote-debugging-port=0', `--user-data-dir=${profile}`, 'about:blank'], { windowsHide: true });
  const endpoint = await new Promise((resolve, reject) => {
    let output = '';
    const timeout = setTimeout(() => reject(new Error('Browser startup timed out')), 20000);
    browser.on('error', reject);
    browser.stderr.on('data', chunk => {
      output += chunk;
      const match = output.match(/DevTools listening on (ws:\/\/[^\s]+)/);
      if (match) { clearTimeout(timeout); resolve(match[1]); }
    });
  });
  const tabs = await (await fetch(endpoint.replace('ws:', 'http:').replace(/\/devtools\/browser\/.*/, '/json/list'))).json();
  socket = new WebSocket(tabs.find(tab => tab.type === 'page').webSocketDebuggerUrl);
  await new Promise(resolve => socket.addEventListener('open', resolve, { once: true }));
  let nextId = 0;
  const pending = new Map();
  socket.addEventListener('message', event => {
    const message = JSON.parse(event.data);
    if (message.method === 'Runtime.exceptionThrown') errors.push(message.params.exceptionDetails);
    if (message.id) {
      const entry = pending.get(message.id);
      if (entry) { clearTimeout(entry.timeout); pending.delete(message.id); message.error ? entry.reject(message.error) : entry.resolve(message.result); }
    }
  });
  function cdp(method, params = {}) {
    return new Promise((resolve, reject) => {
      const id = ++nextId;
      const timeout = setTimeout(() => { pending.delete(id); reject(new Error(`CDP timed out: ${method}`)); }, 15000);
      pending.set(id, { resolve, reject, timeout });
      socket.send(JSON.stringify({ id, method, params }));
    });
  }
  async function evaluate(expression) {
    const result = await cdp('Runtime.evaluate', { expression, returnByValue: true, awaitPromise: true });
    if (result.exceptionDetails) throw new Error(JSON.stringify(result.exceptionDetails));
    return result.result.value;
  }
  async function until(expression) {
    for (let count = 0; count < 50; count++) {
      if (await evaluate(expression)) return;
      await new Promise(resolve => setTimeout(resolve, 100));
    }
    throw new Error(`Condition timed out: ${expression}`);
  }
  await cdp('Runtime.enable');
  await cdp('Page.enable');
  await cdp('Emulation.setDeviceMetricsOverride', { width: 1440, height: 1000, deviceScaleFactor: 1, mobile: false });
  await cdp('Page.navigate', { url: live ? 'http://192.168.4.1/' : `http://127.0.0.1:${server.address().port}` });
  await until('document.readyState === "complete" && typeof authenticatedSession !== "undefined"');
  assert.equal(await evaluate('document.getElementById("appShell").hidden'), true);
  if (!live) {
    assert.equal(await evaluate('fetch("/api/cards/add",{method:"POST",headers:{"X-ZeroTrustUSB-Request":"dashboard"},body:new URLSearchParams({uid:"AA BB CC DD",name:"Unsigned",role:"employee"})}).then(r=>r.status)'),401,'Unsigned browser must not change cards');
    assert.equal(await evaluate('fetch("/api/state").then(r=>r.status)'),401,'Telemetry must require a login');
    assert.equal(await evaluate('fetch("/api/audio/control",{method:"POST",headers:{"X-ZeroTrustUSB-Request":"dashboard"},body:"action=tone"}).then(r=>r.status)'),401,'Unsigned browser cannot play physical audio');
    assert.equal(await evaluate('fetch("/api/login",{method:"POST",body:new URLSearchParams({username:"test-user",password:"test-password"})}).then(r=>r.status)'),403,'Login requires the browser request header');
  }
  fs.mkdirSync(path.join(root, '.pio'), { recursive: true });
  fs.writeFileSync(path.join(root, '.pio/dashboard-signin.png'), Buffer.from((await cdp('Page.captureScreenshot')).data, 'base64'));
  await evaluate(`document.getElementById("gUser").value=${JSON.stringify(username)}; document.getElementById("gPass").value="incorrect"; document.getElementById("gateForm").requestSubmit()`);
  await until('document.getElementById("gateErr").textContent.includes("Incorrect")');
  await evaluate(`document.getElementById("gPass").value=${JSON.stringify(password)}; document.getElementById("gateForm").requestSubmit()`);
  await until('!document.getElementById("appShell").hidden');
  assert.equal(await evaluate('document.getElementById("hardwareDetails").open'),false,'Unavailable hardware details start collapsed');
  await evaluate('document.getElementById("btnAppearance").click()');
  assert.equal(await evaluate('document.documentElement.dataset.theme'),'light');
  assert.equal(await evaluate('document.getElementById("appShell").hidden'),false,'Appearance changes preserve the authenticated session');
  await until('liveHardware !== null && getComputedStyle(document.querySelector(".summary-card:last-child")).opacity === "1"');
  fs.writeFileSync(path.join(root,'.pio/dashboard-daylight.png'),Buffer.from((await cdp('Page.captureScreenshot')).data,'base64'));
  await evaluate('document.getElementById("btnMotion").click()');
  assert.equal(await evaluate('document.body.classList.contains("motion-off")'),true);
  assert.equal(await evaluate('getComputedStyle(document.querySelector(".summary-card")).animationName'),'none');
  await evaluate('document.getElementById("btnMotion").click(); document.getElementById("btnAppearance").click()');
  assert.equal(await evaluate('document.querySelector("main>.grid").firstElementChild.getAttribute("aria-labelledby")'),'h-rfid');
  if (!live) {
    await until('document.getElementById("audioTone").disabled');
    hardwareState.speaker={pwmReady:true,busy:false,playing:false,state:'idle',selected:'',error:'',carrierHz:78000,
      files:['fah','nope','approved'].map(name=>({path:`/audio/${name}.wav`,available:true,error:''}))};
    await until('!document.getElementById("audioTone").disabled');
    const beforeAudio=JSON.stringify({usb:hardwareState.usb,usbHost:hardwareState.usbHost,rgb:hardwareState.rgb});
    for(const [id,selected] of [['audioTone','tone:1000Hz/200ms'],['audioFah','/audio/fah.wav'],['audioNope','/audio/nope.wav'],['audioApproved','/audio/approved.wav']]) {
      await evaluate(`document.getElementById(${JSON.stringify(id)}).click()`);
      await until(`document.getElementById('audioSelected').textContent===${JSON.stringify(selected)}`);
    }
    await evaluate('document.getElementById("audioStop").click()');
    await until('document.getElementById("audioState").textContent==="stopped"');
    assert.equal(JSON.stringify({usb:hardwareState.usb,usbHost:hardwareState.usbHost,rgb:hardwareState.rgb}),beforeAudio,'Audio controls must preserve access and USB/ring state');
    hardwareState.speaker.files[0]={path:'/audio/fah.wav',available:false,error:'File missing; upload updated LittleFS'};
    hardwareState.speaker.state='error';hardwareState.speaker.error='Unsupported WAV: require mono 16000 Hz signed PCM16';
    await until('document.getElementById("audioFiles").textContent.includes("File missing")');
    assert.equal(await evaluate('document.getElementById("audioFah").disabled'),true);
    assert.equal(await evaluate('document.getElementById("audioTone").disabled'),false,'Tone remains available without files');
    assert.match(await evaluate('document.getElementById("audioError").textContent'),/Unsupported WAV/);
    hardwareState.speaker.files[0].available=true;hardwareState.speaker.files[0].error='';hardwareState.speaker.error='';hardwareState.speaker.state='idle';
    await until('document.getElementById("liveRgb").textContent === "BLUE"');
    assert.equal(await evaluate('document.getElementById("usbHostReady").textContent'),'MAX3421E unavailable');
    assert.equal(await evaluate('document.getElementById("summaryReader").textContent'),'RFID ready','RFID readiness must not imply that the USB host or TFT works');
    hardwareState.usbHost={ready:false,controllerConnected:true,revision:0x13,enumerated:false,
      present:false,identified:false,approved:false,accessGranted:false,identity:'',status:'Host initialization unavailable'};
    await until('document.getElementById("usbHostDiagnostics").textContent.includes("revision 0x13")');
    assert.match(await evaluate('document.getElementById("usbHostDiagnostics").textContent'),/enumeration: not completed.*VBUS: unverified/,'SPI communication is separate from enumeration and VBUS');
    hardwareState.usbHost={ready:true,controllerConnected:true,revision:0x13,enumerated:true,present:true,identified:true,approved:false,accessGranted:false,vid:0x1234,pid:0x5678,
      identity:'USB 1234:5678',status:'New USB: admin approval required',feedback:'waiting'};
    hardwareState.rgb.colour='YELLOW';
    await until('document.getElementById("usbHostIdentity").textContent === "USB 1234:5678"');
    assert.match(await evaluate('document.getElementById("usbHostDiagnostics").textContent'),/enumeration: completed.*VBUS: unverified/,'Enumeration does not claim a VBUS measurement');
    assert.match(await evaluate('document.getElementById("usbHostApproval").textContent'),/only an admin card/);
    assert.equal(await evaluate('document.getElementById("liveRgb").textContent'),'YELLOW');
    hardwareState.usbHost.status='Denied: admin rights required';
    hardwareState.usbHost.feedback='denied'; hardwareState.rgb.colour='RED';
    await until('document.getElementById("usbHostDecision").textContent.startsWith("Denied")');
    assert.match(await evaluate('document.getElementById("usbHostDecision").textContent'),/admin rights required/);
    assert.equal(await evaluate('document.getElementById("liveRgb").textContent'),'RED');
    hardwareState.usbHost.approved=true;
    hardwareState.usbHost.accessGranted=true; hardwareState.usbHost.feedback='admin';
    hardwareState.usbHost.status='Admin approved: access simulated'; hardwareState.rgb.colour='BLUE';
    await until('document.getElementById("usbHostDecision").textContent.startsWith("Admin approved")');
    assert.equal(await evaluate('document.getElementById("liveRgb").textContent'),'BLUE');
    // Unplug the enrolled USB, then reinsert it. Old admin/card colour must clear.
    hardwareState.usbHost.present=false; hardwareState.usbHost.accessGranted=false; hardwareState.usbHost.approved=false;
    hardwareState.rgb.colour='RED'; hardwareState.usbHost.feedback='waiting';
    await until('document.getElementById("usbHostIdentity").textContent === "No device"');
    assert.equal(await evaluate('document.getElementById("liveRgb").textContent'),'RED');
    hardwareState.usbHost.present=true; hardwareState.usbHost.approved=true; hardwareState.rgb.colour='YELLOW';
    hardwareState.usbHost.status='Approved USB: employee ID required';
    await until('document.getElementById("usbHostApproval").textContent.startsWith("Already approved USB")');
    assert.match(await evaluate('document.getElementById("usbHostApproval").textContent'),/employee ID required/);
    assert.equal(await evaluate('document.getElementById("liveRgb").textContent'),'YELLOW');
    hardwareState.usbHost.accessGranted=true;
    hardwareState.usbHost.status='Employee authorized: access simulated';
    hardwareState.usbHost.feedback='employee'; hardwareState.rgb.colour='GREEN';
    await until('document.getElementById("usbHostApproval").textContent === "Access authorized (simulation only)"');
    assert.equal(await evaluate('document.getElementById("liveRgb").textContent'),'GREEN');
    assert.equal(await evaluate('document.getElementById("btnStartUsbSimulation").disabled'),true,'Demo button cannot authorize a real attached USB');
    assert.equal(await evaluate('(()=>{DashboardState.meta.link="stale";render(DashboardState);return document.getElementById("usbHostApproval").textContent;})()'),'Authorization unavailable');
    hardwareState.usbHost={ready:true,present:false,identified:false,approved:false,accessGranted:false,identity:'',status:'USB removed: access revoked'};
    hardwareState.rgb.colour='RED';
    await until('liveHardware.usbHost.present === false && DashboardState.meta.link === "live" && document.getElementById("liveRgb").textContent === "RED"');
    assert.equal(await evaluate('document.getElementById("liveRgb").textContent'),'RED');
    hardwareState.rgb.colour='BLUE'; // Remaining checks also support legacy role-only telemetry.
    assert.equal(await evaluate('document.getElementById("lightLux").textContent'), 'Sensor unavailable.', 'Older firmware without sensor fields must not show fake lux');
    const setLight = (lux, connected = true, sampledAtMs = hardwareState.uptimeMs) => {
      hardwareState.sensors = {...hardwareState.sensors, lightIntegrated:true, lightConnected:connected, lux,
        lightSampleId:(hardwareState.sensors?.lightSampleId || 0)+1, lightSampledAtMs:sampledAtMs};
    };
    setLight(123.45);
    await until('document.getElementById("lightLux").textContent === "123.45 lux"');
    assert.equal(await evaluate('document.getElementById("lightStatus").textContent'), 'Connected');
    assert.match(await evaluate('document.getElementById("lightSample").textContent'), /#1 at 123000 ms/);
    setLight(1.25); // Cover sensor.
    await until('document.getElementById("lightLux").textContent === "1.25 lux"');
    setLight(432.10); // Shine light.
    await until('document.getElementById("lightLux").textContent === "432.10 lux"');
    for (const [lux,connected,time] of [[null,false,null],[null,true,123000],[-1,true,123000],['0',true,123000],[12,true,120000],[12,true,124000]]) {
      setLight(lux,connected,time);
      const id=hardwareState.sensors.lightSampleId;
      await until(`liveHardware.sensors.lightSampleId === ${id}`);
      assert.equal(await evaluate('document.getElementById("lightLux").textContent'), 'Sensor unavailable.', 'Missing, invalid and stale readings must not become zero lux');
      assert.equal(await evaluate('document.getElementById("lightStatus").textContent'), 'Sensor unavailable.');
    }
    setLight(0);
    await until('document.getElementById("lightLux").textContent === "0.00 lux"');
    assert.equal(await evaluate('document.getElementById("lightStatus").textContent'), 'Connected', 'An actual successful zero reading is valid');
    setLight(123.45);
    await until('document.getElementById("lightLux").textContent === "123.45 lux"');
    assert.equal(await evaluate('(()=>{DashboardState.meta.link="stale";render(DashboardState);return document.getElementById("lightLux").textContent;})()'), 'Sensor unavailable.', 'Lost telemetry must hide previous lux');
    await until('document.getElementById("lightLux").textContent === "123.45 lux"');
    assert.equal(hardwareState.usb.state, 'none', 'Light changes must not authorize or disconnect USB');
    assert.equal(await evaluate('document.getElementById("powerSummary").textContent'), 'Sensor unavailable.');
    const setPower=(voltage,current,power,connected=true,time=hardwareState.uptimeMs)=>{
      Object.assign(hardwareState.sensors,{powerIntegrated:true,powerConnected:connected,voltage,current,power,
        powerSampleId:(hardwareState.sensors.powerSampleId||0)+1,powerSampledAtMs:time});
    };
    setPower(5.004,100,500.4);
    await until('document.getElementById("volts").textContent === "5.004"');
    assert.equal(await evaluate('document.getElementById("amps").textContent'), '100.00');
    assert.equal(await evaluate('document.getElementById("watts").textContent'), '500.40');
    assert.match(await evaluate('document.getElementById("powerSample").textContent'), /#1 at 123000 ms/);
    const historyCount=await evaluate('DashboardState.power.history.length');
    await evaluate('tick()');
    assert.equal(await evaluate('DashboardState.power.history.length'),historyCount,'Repeated polls must not duplicate INA219 samples');
    assert.equal(await evaluate('document.getElementById("h-power").closest("details")'),null,'Live current graph is visible on the main dashboard');
    assert.equal(await evaluate('document.getElementById("currentAverage").textContent'),'100.00');
    setPower(5,100,500,true,122500);
    await until('liveHardware.sensors.powerSampleId === 2');
    setPower(5,300,1500,true,123000);
    await until('document.getElementById("amps").textContent === "300.00"');
    assert.equal(await evaluate('document.getElementById("currentMin").textContent'),'100.00');
    assert.equal(await evaluate('document.getElementById("currentAverage").textContent'),'200.00');
    assert.equal(await evaluate('document.getElementById("currentPeak").textContent'),'300.00');
    assert.match(await evaluate('document.getElementById("chart").getAttribute("aria-label")'),/0.5 seconds/);
    await evaluate('document.getElementById("h-power").scrollIntoView({block:"start",behavior:"instant"})');
    fs.writeFileSync(path.join(root,'.pio/dashboard-current-graph.png'),Buffer.from((await cdp('Page.captureScreenshot')).data,'base64'));
    await evaluate('window.scrollTo({top:0,behavior:"instant"})');
    assert.deepEqual(await evaluate('(()=>{const s=currentStatistics([{t:0,mA:0},{t:1,mA:-10},{t:2,mA:20},{t:3,mA:NaN}]);return [s.count,s.min,s.average,s.peak,s.seconds];})()'),[3,-10,10/3,20,2]);
    for(const args of [[null,null,null,false,null],[null,100,500,true,123000],[5,"100",500,true,123000],[5,100,-1,true,123000],[5,100,500,true,120000],[5,100,500,true,124000]]) {
      setPower(...args);
      const id=hardwareState.sensors.powerSampleId;
      await until(`liveHardware.sensors.powerSampleId === ${id}`);
      assert.equal(await evaluate('document.getElementById("faultBadge").textContent'),'Sensor unavailable.');
      assert.equal(await evaluate('DashboardState.power.volts'),null,'Failed INA219 readings must never be substituted with zero');
      assert.equal(await evaluate('DashboardState.power.history.length'),0);
      assert.equal(await evaluate('document.getElementById("currentTrendStatus").textContent'),'Sensor unavailable.');
      assert.equal(await evaluate('document.getElementById("currentAverage").textContent.includes("0.00")'),false,'Missing current must not become a zero statistic');
      assert.equal(await evaluate('document.getElementById("lightLux").textContent'),'123.45 lux','INA219 faults must preserve the independent VEML7700 sample');
    }
    setPower(0,0,0);
    await until('document.getElementById("volts").textContent === "0.000"');
    assert.equal(await evaluate('document.getElementById("faultBadge").textContent'),'INA219 connected','Successful zero power readings are valid');
    assert.equal(await evaluate('document.getElementById("currentAverage").textContent'),'0.00');
    setPower(5,-10,50);
    await until('document.getElementById("amps").textContent === "-10.00"');
    setPower(5.004,100,500.4);
    await until('document.getElementById("volts").textContent === "5.004"');
    assert.equal(await evaluate('(()=>{DashboardState.meta.link="stale";render(DashboardState);return document.getElementById("powerSummary").textContent;})()'),'Sensor unavailable.');
    await until('document.getElementById("faultBadge").textContent === "INA219 connected"');
    hardwareState.tamper={latched:false,thresholdLux:5,usbPolicyBlocked:false,physicalCutoffIntegrated:false};
    hardwareState.usbSimulation={hardwareControlled:false,dataConnected:false,powerOn:false};
    await until('!document.getElementById("btnRequestUsbSimulation").disabled');
    assert.equal(await evaluate('document.getElementById("btnStartUsbSimulation").disabled'),true,'Admin approval requires a pending device');
    await evaluate('document.getElementById("btnRequestUsbSimulation").click()');
    await until('document.getElementById("liveRgb").textContent === "YELLOW"');
    assert.match(await evaluate('document.getElementById("liveRingReason").textContent'),/Awaiting admin/);
    await evaluate('document.getElementById("btnRejectUsbSimulation").click()');
    await until('document.getElementById("liveRgb").textContent === "RED"');
    assert.equal(hardwareState.usbSimulation.dataConnected,false);
    await until('!document.getElementById("btnRequestUsbSimulation").disabled');
    await evaluate('document.getElementById("btnRequestUsbSimulation").click()');
    await until('!document.getElementById("btnStartUsbSimulation").disabled');
    assert.equal(await evaluate('authRequest("/api/usb/simulation/start",{method:"POST",body:new URLSearchParams({requestId:"stale"})}).then(()=>false,()=>true)'),true);
    await evaluate('document.getElementById("btnStartUsbSimulation").click()');
    await until('document.getElementById("simUsbData").textContent === "Connected (simulation)"');
    assert.equal(await evaluate('document.getElementById("simUsbPower").textContent'), 'ON (simulation)');
    hardwareState.tamper={latched:true,thresholdLux:5,usbPolicyBlocked:true,physicalCutoffIntegrated:false,triggerLux:4.99,atMs:123000};
    hardwareState.usbSimulation={hardwareControlled:false,dataConnected:false,powerOn:false};
    hardwareState.usb.state='blocked_tamper';hardwareState.rgb.colour='RED';
    setLight(4.99);
    await until('document.getElementById("sysState").textContent === "TAMPERED"');
    assert.equal(await evaluate('document.getElementById("tamperAlert").hidden'), false);
    assert.equal(await evaluate('document.getElementById("simUsbData").textContent'), 'Disconnected (simulation)');
    assert.equal(await evaluate('document.getElementById("simUsbPower").textContent'), 'OFF (simulation)');
    assert.equal(await evaluate('document.getElementById("btnStartUsbSimulation").disabled'), true);
    assert.equal(await evaluate('authRequest("/api/usb/simulation/start",{method:"POST"}).then(()=>false,()=>true)'), true);
    assert.equal(await evaluate('document.getElementById("btnClearTamper").disabled'), true);
    assert.match(await evaluate('document.getElementById("tamperMessage").textContent'), /Physical USB disconnection is not integrated/);
    assert.equal(await evaluate('authRequest("/api/tamper/reset",{method:"POST"}).then(()=>false,error=>error.message.includes("at least 5.00"))'), true);
    setLight(null,false,null);
    await until('document.getElementById("lightLux").textContent === "Sensor unavailable."');
    assert.equal(await evaluate('document.getElementById("sysState").textContent'), 'TAMPERED', 'Sensor failure must not clear a latched alarm');
    setLight(5);
    await until('!document.getElementById("btnClearTamper").disabled');
    assert.equal(await evaluate('document.getElementById("sysState").textContent'), 'TAMPERED', 'Recovered light must not automatically clear tamper');
    await evaluate('document.getElementById("btnPresentation").click()');
    assert.equal(await evaluate('document.getElementById("btnClearTamper").disabled'), true);
    await evaluate('document.getElementById("btnPresentation").click()');
    await evaluate('document.getElementById("btnClearTamper").click()');
    await until('document.getElementById("tamperAlert").hidden');
    assert.equal(hardwareState.tamper.latched, false);
    assert.equal(hardwareState.usb.state, 'denied', 'Admin reset must not approve USB');
    assert.equal(hardwareState.usbSimulation.dataConnected, false, 'Clearing tamper must not automatically reconnect the simulation');
    await until('!document.getElementById("btnRequestUsbSimulation").disabled');
    await evaluate('document.getElementById("btnRequestUsbSimulation").click()');
    await until('!document.getElementById("btnStartUsbSimulation").disabled');
    await evaluate('document.getElementById("btnStartUsbSimulation").click()');
    await until('document.getElementById("simUsbPower").textContent === "ON (simulation)"');
    await evaluate('document.getElementById("btnStopUsbSimulation").click()');
    await until('document.getElementById("simUsbPower").textContent === "OFF (simulation)"');
    hardwareState.usb.state='none';setLight(123.45);
    assert.equal(await evaluate('document.getElementById("liveReaderVersion").textContent'), '0x92');
    assert.match(await evaluate('document.getElementById("liveRingConfig").textContent'),/GPIO42.*16 pixels/);
    hardwareState.reader={ready:false,version:0xff,checkedAtMs:123000};
    await until('document.getElementById("liveReader").textContent === "Reader unavailable."');
    assert.equal(await evaluate('document.getElementById("summaryReader").textContent'),'Reader fault');
    assert.equal(await evaluate('document.getElementById("liveReaderVersion").textContent'),'Unavailable');
    assert.equal(await evaluate('document.getElementById("badgeUid").textContent'),'63 DE 5E F6','Reader disconnect retains the actual last scan');
    assert.equal(await evaluate('document.getElementById("lightLux").textContent'),'123.45 lux');
    assert.equal(await evaluate('document.getElementById("volts").textContent'),'5.004');
    hardwareState.reader={ready:true,version:0x92,checkedAtMs:123000};
    await until('document.getElementById("liveReader").textContent === "MFRC522 responding"');
    assert.equal(await evaluate('document.getElementById("liveReaderVersion").textContent'),'0x92');
    assert.equal(await evaluate('(()=>{DashboardState.meta.link="stale";render(DashboardState);return document.getElementById("liveReader").textContent;})()'),'Last known: connected');
    await until('document.getElementById("liveReader").textContent === "MFRC522 responding"');
    assert.equal(await evaluate('document.getElementById("badgeUid").textContent'), '63 DE 5E F6');
    assert.equal(await evaluate('document.getElementById("cardRows").children.length'), 2);
    assert.equal(await evaluate('document.getElementById("btnApprove").disabled'), true);
    await until('!document.getElementById("btnAddCard").disabled');
    await evaluate('document.getElementById("cUid").value="AA BB CC DD";document.getElementById("cOwner").value="New employee";document.getElementById("cRole").value="employee";document.getElementById("btnAddCard").click()');
    await until('liveCards.length===3 && !cardsBusy');
    assert.ok(registry.some(c=>c.uid==='AA BB CC DD'&&c.role==='Employee'));
    await evaluate('document.getElementById("cUid").value="AA BB CC DD";document.getElementById("cOwner").value="Duplicate";document.getElementById("btnAddCard").click()');
    await until('document.getElementById("cardErr").textContent.includes("already registered")');
    assert.equal(registry.length,3,'Rejected add must not create a local card');
    await evaluate('window.prompt=()=>"Renamed employee";[...document.querySelectorAll("#cardRows tr")].find(r=>r.textContent.includes("AA BB CC DD")).querySelector("button").click()');
    await until('liveCards.some(c=>c.owner==="Renamed employee")');
    await evaluate('[...document.querySelectorAll("#cardRows tr")].find(r=>r.textContent.includes("AA BB CC DD")).querySelectorAll("button")[1].click()');
    await until('liveCards.find(c=>c.uid==="AA BB CC DD").enabled===false && !cardsBusy');
    assert.equal(registry.find(c=>c.uid==='AA BB CC DD').enabled,false);
    await evaluate('window.confirm=()=>true;[...document.querySelectorAll("#cardRows tr")].find(r=>r.textContent.includes("AA BB CC DD")).querySelectorAll("button")[2].click()');
    await until('liveCards.length===2 && !cardsBusy');
    assert.ok(!registry.some(c=>c.uid==='AA BB CC DD'));
    registry.push({uid:'11 22 33 44',name:'Another browser',role:'Employee',enabled:true});++registryRevision;
    await until('liveCards.length===3');
    registry.pop();++registryRevision;await until('liveCards.length===2');
    hardwareState.rgb.colour='YELLOW';hardwareState.rgb.reason='Scanning card';hardwareState.rgb.scanning=true;
    await until('document.getElementById("liveRingReason").textContent === "Scanning card"');
    assert.equal(await evaluate('document.getElementById("liveRgb").textContent'),'YELLOW');
    hardwareState.rgb.scanning=false;
    hardwareState.card={sequence:2,uid:'83 96 62 19',name:'Shreya',role:'Employee',result:'employee_recognized',scannedAtMs:110000,colour:'GREEN'};
    hardwareState.log.push({id:2,atMs:110000,kind:'rfid',message:'83 96 62 19 | Shreya | Employee | employee_recognized'});
    hardwareState.usb.state='none';hardwareState.rgb.colour='GREEN';hardwareState.rgb.reason='Employee recognized';
    await until('document.getElementById("liveRgb").textContent === "GREEN"');
    hardwareState.usb.state='awaiting_approval';hardwareState.usb.switchInserted=true;hardwareState.rgb.colour='YELLOW';hardwareState.rgb.reason='Awaiting admin device approval';
    await until('document.getElementById("liveRgb").textContent === "YELLOW"');
    await until('document.getElementById("badgeUid").textContent === "83 96 62 19"');
    assert.equal(await evaluate('document.getElementById("liveRgb").textContent'), 'YELLOW');
    assert.equal(await evaluate('document.getElementById("liveCardColour").textContent'), 'GREEN');
    assert.equal(await evaluate('document.getElementById("readerRing").style.borderColor'),'rgb(255, 255, 0)','Featured ring follows the physical yellow output, not the green card result');
    assert.match(await evaluate('document.getElementById("authState").textContent'), /Employee/);
    assert.equal(await evaluate('document.getElementById("btnPause").disabled'),true,'Separate LED blink remains disabled with NeoPixel data on GPIO42');
    assert.equal(await evaluate('document.getElementById("liveRgb").textContent'), 'YELLOW');
    hardwareState.usb.state='none';hardwareState.card={sequence:3,uid:'01 02 03 04',name:'Unrecognized',role:'None',result:'access_denied',scannedAtMs:120000,colour:'RED'};hardwareState.rgb.colour='RED';
    hardwareState.log.push({id:3,atMs:120000,kind:'rfid',message:'01 02 03 04 | Unrecognized | None | access_denied'});
    await until('document.getElementById("liveRgb").textContent === "RED"');
    assert.equal(await evaluate('document.getElementById("authState").textContent'), 'Access denied');
    assert.equal(await evaluate('document.getElementById("attemptTotal").textContent'), '3');
    assert.equal(await evaluate('document.getElementById("attemptAdmin").textContent'), '1');
    assert.equal(await evaluate('document.getElementById("attemptEmployee").textContent'), '1');
    assert.equal(await evaluate('document.getElementById("attemptDenied").textContent'), '1');
    assert.equal(await evaluate('document.getElementById("attemptOther").textContent'), '0');
    await evaluate('document.getElementById("btnPresentation").click()');
    assert.equal(await evaluate('document.getElementById("badgeUid").textContent'),'Hidden for presentation');
    assert.equal(await evaluate('document.getElementById("approvedBy").textContent'),'Hidden for presentation / None');
    assert.equal(await evaluate('document.getElementById("sidebarUser").textContent'),'Presenter');
    assert.equal(await evaluate('document.getElementById("btnExcel").disabled'),true);
    assert.equal(await evaluate('document.getElementById("btnResetCard").disabled'),true);
    assert.equal(await evaluate('document.getElementById("log").textContent.includes("01 02 03 04")'),false);
    assert.equal(await evaluate('authRequest("/api/card/reset",{method:"POST"}).then(()=>false,()=>true)'),true,'Presentation mode blocks device mutations before sending a request');
    assert.equal(hardwareState.card.result,'access_denied');
    await evaluate('document.getElementById("btnPresentation").click()');
    assert.equal(await evaluate('document.getElementById("badgeUid").textContent'),'01 02 03 04');
    assert.equal(await evaluate('document.getElementById("btnResetCard").disabled'),false);
    await evaluate('document.getElementById("btnResetCard").click()');
    await until('document.getElementById("authState").textContent === "No card scanned"');
    assert.equal(await evaluate('document.getElementById("liveRgb").textContent'),'RED','No scanned card returns the ring to red');
  }
  // Counting is snapshot-based: repeated polls, duplicate event IDs, and unrelated events do not inflate totals.
  assert.deepEqual(await evaluate(`attemptCounts(rfidAttempts({log:[
    {id:1,kind:'rfid',atMs:1000,message:'AA | access_denied | Admin | admin_recognized'},
    {id:1,kind:'rfid',atMs:1000,message:'AA | access_denied | Admin | admin_recognized'},
    {id:2,kind:'rfid',atMs:2000,message:'Reader event with no outcome'},
    {id:3,kind:'admin',atMs:3000,message:'access_denied'}
  ]}))`), {admin_recognized:1,employee_recognized:0,access_denied:0,unclassified:1});
  const workbook = Buffer.from(await evaluate('Array.from(buildExcelWorkbook())'));
  const entries = new Map(); let offset = 0;
  while (workbook.readUInt32LE(offset) === 0x04034b50) {
    const size=workbook.readUInt32LE(offset+18),nameLength=workbook.readUInt16LE(offset+26),extra=workbook.readUInt16LE(offset+28);
    const name=workbook.subarray(offset+30,offset+30+nameLength).toString('utf8');
    const from=offset+30+nameLength+extra,content=workbook.subarray(from,from+size);
    assert.equal(workbook.readUInt16LE(offset+8),0,'Workbook ZIP entries use the stored method');
    let crc=0xffffffff;for(const byte of content){crc^=byte;for(let bit=0;bit<8;bit++)crc=(crc>>>1)^((crc&1)?0xedb88320:0);}
    assert.equal((crc^0xffffffff)>>>0,workbook.readUInt32LE(offset+14),'ZIP CRC must match');
    entries.set(name,content.toString('utf8'));offset=from+size;
  }
  assert.equal(entries.size,10,'Workbook has five sheets and five package files');
  assert.equal(workbook.readUInt32LE(offset),0x02014b50,'ZIP central directory exists');
  assert.equal(workbook.readUInt32LE(workbook.length-22),0x06054b50,'ZIP end record exists');
  for(const [name,xml] of entries) {
    assert.equal(await evaluate(`new DOMParser().parseFromString(${JSON.stringify(xml)},'application/xml').querySelector('parsererror')===null`),true,`Valid XML: ${name}`);
  }
  assert.match(entries.get('xl/workbook.xml'),/RFID attempts/);
  assert.match(entries.get('xl/worksheets/sheet1.xml'),/Available log only/);
  assert.equal(await evaluate(`new DOMParser().parseFromString(excelSheet([['Header'],['=SUM(1,2)'],['<script>&name']]),'application/xml').querySelectorAll('f').length`),0,'Device strings must never become spreadsheet formulas');
  assert.equal(await evaluate(`new DOMParser().parseFromString(excelSheet([['Header'],['=SUM(1,2)'],['<script>&name']]),'application/xml').getElementsByTagName('t')[2].textContent`),'<script>&name');
  fs.mkdirSync(path.join(root,'.pio'),{recursive:true});
  fs.writeFileSync(path.join(root,'.pio/dashboard-export.xlsx'),workbook);
  await cdp('Browser.setDownloadBehavior',{behavior:'allow',downloadPath:path.join(root,'.pio')});
  await evaluate('document.getElementById("btnExcel").click()');
  await until('document.getElementById("excelFeedback").textContent.includes("Excel workbook downloaded")');
  assert.equal(await evaluate('document.getElementById("btnExcel").disabled'),false);
  await evaluate('document.getElementById("navSearch").value="authorization"; document.getElementById("navSearch").dispatchEvent(new Event("input"))');
  assert.equal(await evaluate('document.querySelectorAll(".sidebar nav a:not([hidden])").length'), 1, 'Search must filter navigation');
  await evaluate('document.getElementById("navSearch").value="no-such-section"; document.getElementById("navSearch").dispatchEvent(new Event("input"))');
  assert.equal(await evaluate('document.getElementById("navSearchEmpty").hidden'), false);
  await evaluate('document.getElementById("navSearch").value=""; document.getElementById("navSearch").dispatchEvent(new Event("input")); document.querySelector(".sidebar nav a[href=\\"#h-power\\"]").click()');
  await until('document.querySelector(".sidebar nav a[href=\\"#h-power\\"]").getAttribute("aria-current") === "location"');
  assert.equal(await evaluate('document.getElementById("h-power").closest("details")'),null,'Current graph is outside collapsed hardware details');
  assert.equal(await evaluate('document.getElementById("h-usb").closest("details").id'),'hardwareDetails','USB details remain in the existing disclosure');
  await evaluate('document.documentElement.style.scrollBehavior="auto"; document.querySelector(".sidebar nav a[href=\\"#h-log\\"]").click()');
  await until('document.querySelector(".sidebar nav a[href=\\"#h-log\\"]").getAttribute("aria-current") === "location"');
  await evaluate('window.dispatchEvent(new WheelEvent("wheel")); window.scrollTo({top:document.getElementById("h-power").closest(".card").getBoundingClientRect().top+scrollY-70,behavior:"instant"})');
  await until('document.querySelector(".sidebar nav a[href=\\"#h-power\\"]").getAttribute("aria-current") === "location"');
  assert.equal(await evaluate('location.hash'), '#h-log', 'Scroll navigation must not rewrite the URL hash');
  await evaluate('window.scrollTo({top:document.getElementById("h-hist").closest(".card").getBoundingClientRect().top+scrollY-70,behavior:"instant"})');
  await until('document.querySelector(".sidebar nav a[href=\\"#h-hist\\"]").getAttribute("aria-current") === "location"');
  await evaluate('window.scrollTo({top:0,behavior:"instant"})');
  await until('document.querySelector(".sidebar nav a[href=\\"#h-state\\"]").getAttribute("aria-current") === "location"');
  assert.equal(await evaluate('document.querySelectorAll(".sidebar nav a[aria-current]").length'), 1, 'Only one sidebar section should be current');
  await evaluate('document.querySelector(".sidebar nav a[href=\\"#h-state\\"]").click(); window.scrollTo({top:0,behavior:"instant"})');
  assert.equal(await evaluate('document.cookie.includes("ztusb_session")'), false, 'Session cookie must be HttpOnly');
  assert.equal(await evaluate('document.documentElement.scrollWidth > innerWidth'), false, 'Desktop overflow');
  fs.mkdirSync(path.join(root, '.pio'), { recursive: true });
  fs.writeFileSync(path.join(root, '.pio/dashboard-desktop.png'), Buffer.from((await cdp('Page.captureScreenshot')).data, 'base64'));
  await evaluate('document.getElementById("btnAppearance").click()');
  await cdp('Page.reload');
  await until('document.readyState === "complete" && !document.getElementById("appShell").hidden');
  assert.equal(await evaluate('document.documentElement.dataset.theme'),'light','Saved appearance restores after reload');
  await evaluate('document.getElementById("btnAppearance").click()');
  assert.equal(await evaluate('(()=>{const log=document.getElementById("log"),first=log.firstChild;renderLog(DashboardState.log);return log.firstChild===first;})()'),true,'Unchanged telemetry does not rebuild or animate the log');
  if(!live) {
    hardwareState.usbHost={ready:true,present:true,identified:true,persistentIdentity:true,vid:0x1234,pid:0x5678,serial:'sample',manufacturer:'Maker',product:'Drive',identity:'USB 1234:5678',status:'Admin approval required.'};
    hardwareState.authorization={state:'pending_admin',reason:'Admin approval required.',requiredAction:'Admin approval required.',classification:'new',colour:'YELLOW',insertion:'browser-test:1',sequence:1,granted:false,fault:false,authorizingRole:'None',authorizingId:'',inspectionOnly:true,computerPassthroughAvailable:false,computerDataConnected:false,powerSource:'VIN2 selected / output inactive',currentLimitFault:false};
    hardwareState.cardManagement={pending:true,message:'Tap an existing registered admin RFID card to confirm add'};
    await until('!document.getElementById("usbApprovePending").disabled');
    assert.match(await evaluate('document.getElementById("workflowDetails").textContent'),/computer passthrough unavailable/);
    assert.match(await evaluate('document.getElementById("cardManagement").textContent'),/existing registered admin RFID/);
    await evaluate('document.getElementById("usbApprovePending").click()');
    await until('liveHardware.authorization?.state==="admin_ack" && document.getElementById("liveRgb").textContent==="BLUE"');
    assert.equal(hardwareState.authorization.authorizingRole,'Dashboard administrator');
    assert.equal(hardwareState.authorization.computerDataConnected,false);
    hardwareState.authorization.state='granted';hardwareState.authorization.colour='GREEN';
    await until('document.getElementById("liveRgb").textContent==="GREEN"');
    Object.assign(hardwareState.authorization,{state:'pending_employee',classification:'approved',requiredAction:'Employee verification required.',reason:'Employee verification required.',granted:false,colour:'YELLOW',insertion:'browser-test:2'});
    await until('liveHardware.authorization?.insertion==="browser-test:2" && document.getElementById("liveRgb").textContent==="YELLOW"');
    assert.equal(await evaluate('document.getElementById("usbApprovePending").disabled'),true,'Dashboard admin cannot replace employee verification');
    assert.equal(await evaluate('authRequest("/api/usb/approve",{method:"POST",body:new URLSearchParams({insertion:"browser-test:1"})}).then(()=>false,e=>e.message.includes("insertion changed"))'),true,'A stale insertion cannot approve another device');
    Object.assign(hardwareState.authorization,{state:'fault',fault:true,reason:'Current Limit FLT active',requiredAction:'Clear fault; reset required',colour:'RED',currentLimitFault:true});
    await until('document.getElementById("liveRgb").textContent==="RED" && document.getElementById("usbHostDecision").textContent.includes("FLT")');
    assert.equal(await evaluate('document.getElementById("usbRejectPending").disabled'),true);
    assert.match(await evaluate('document.getElementById("faultBadge").textContent'),/FLT active/);
    Object.assign(hardwareState.authorization,{state:'pending_admin',fault:false,currentLimitFault:false,classification:'new',reason:'Admin approval required.',requiredAction:'Admin approval required.',colour:'YELLOW'});
    await until('!document.getElementById("usbApprovePending").disabled');
    assert.equal(await evaluate('(()=>{DashboardState.meta.link="stale";render(DashboardState);return document.getElementById("usbApprovePending").disabled;})()'),true,'Stale telemetry disables approval');
    await until('!document.getElementById("usbApprovePending").disabled');
  }
  if(!live) {
    delete hardwareState.authorization;
    hardwareState.benchMode=true;
    hardwareState.reader={ready:true,version:0xb2,cardReadVerified:true};
    hardwareState.card={sequence:3,uid:'63 DE 5E F6',role:'Unverified',name:'',result:'uid_read',scannedAtMs:123000,colour:'NOT_IMPLEMENTED'};
    hardwareState.rgb={implemented:false,colour:'NOT_IMPLEMENTED',reason:'Not implemented'};
    hardwareState.components=[
      {id:'light',name:'VEML7700 enclosure light',implemented:true,status:'Working',detail:'61.26 lux; shared TFT/Serial sample'},
      {id:'rfid',name:'MFRC522 UID reading',implemented:true,status:'Working',detail:'UID received this connection'},
      {id:'tft',name:'HX8357D display',implemented:true,status:'Output active',detail:'Driver initialized; physical screen feedback is not wired'},
      {id:'power',name:'INA219 voltage / current',implemented:false,status:'Not implemented',detail:'Not active in current test'},
      {id:'usb',name:'MAX3421E enumeration',implemented:false,status:'Not implemented',detail:'Not active in current test'}];
    await until('!document.getElementById("benchComponents").hidden && document.getElementById("summaryReader").textContent==="Working"');
    assert.match(await evaluate('document.getElementById("componentStatusRows").textContent'),/VEML7700.*Working/);
    assert.match(await evaluate('document.getElementById("componentStatusRows").textContent'),/HX8357D.*Output active/);
    for(const id of ['liveRgb','audioState','powerSummary','usbHostReady']) assert.match(await evaluate(`document.getElementById('${id}').textContent`),/Not implemented/);
    assert.equal(await evaluate('document.getElementById("btnAddCard").disabled'),true,'Bench UI must not enable card management');
    assert.equal(await evaluate('document.getElementById("audioTone").disabled'),true);
    assert.match(await evaluate('document.getElementById("cardRows").textContent'),/preserved/);
    hardwareState.reader.cardReadVerified=false;
    hardwareState.components[1].status='Unverified';
    await until('document.getElementById("summaryReader").textContent==="Tap to verify"');
    assert.match(await evaluate('document.getElementById("liveReader").textContent'),/UID reading unverified/,'SPI response alone must not claim working card reading');
    assert.equal(await evaluate('(()=>{DashboardState.meta.link="stale";render(DashboardState);return document.getElementById("summaryReader").textContent;})()'),'Stale');
    assert.match(await evaluate('document.getElementById("componentStatusRows").textContent'),/Stale/);
    assert.equal(await evaluate('document.getElementById("audioTone").disabled'),true);
    await until('document.getElementById("benchFreshness").textContent==="Live firmware status"');
    hardwareState.rgb={implemented:true,colour:'BLUE',pin:42,ledCount:16,rolesLoaded:true,reason:'Admin identified only; no USB permission granted'};
    hardwareState.card={...hardwareState.card,role:'Admin',result:'admin_recognized',colour:'BLUE'};
    await until('document.getElementById("liveRgb").textContent==="BLUE"');
    hardwareState.inspection={implemented:true,active:false,state:'blocked_configuration',reason:'No verified current-limit configuration.',oeHigh:true,enLow:true,selectLow:true,fltHigh:true,controllerVerified:true,limiterConfigurationVerified:false,voltageCriteriaVerified:false};
    hardwareState.limiterReadOnly={attempted:true,verified:false,detail:'Readback captured; protection NOT verified',raw:[0xFE80,null,0xFFFF,0xFFF0],nominalResistanceOhm:null,nominalCurrentEstimateA:null};
    await until('!document.getElementById("inspectionStart").disabled');
    assert.match(await evaluate('document.getElementById("limiterReadOnly").textContent'),/Wiper0=0xFE80.*NV wiper0=unavailable.*NOT verified/,'Read-only telemetry must preserve partial raw reads without claiming a verified setting');
    const beforeInspection=JSON.stringify({usb:hardwareState.usb,card:hardwareState.card});
    await evaluate('document.getElementById("inspectionStart").click()');
    await until('document.getElementById("inspectionError").textContent.includes("No verified current-limit configuration")');
    assert.equal(hardwareState.inspection.active,false);
    assert.equal(hardwareState.inspection.enLow,true);
    assert.equal(hardwareState.inspection.oeHigh,true);
    assert.equal(JSON.stringify({usb:hardwareState.usb,card:hardwareState.card}),beforeInspection,'Blocked start must not change USB routing or card identity');
    await evaluate('document.getElementById("inspectionStop").click()');
    await until('document.getElementById("inspectionState").textContent==="stopped"');
    assert.match(await evaluate('document.getElementById("inspectionOutputs").textContent'),/OE14=HIGH.*S15=LOW.*EN48=LOW/);
    hardwareState.inspection.limiterReadbackMatched=true;
    hardwareState.inspection.voltageMinDesign=4.40;hardwareState.inspection.voltageMaxDesign=5.25;
    await until('!document.getElementById("inspectionStart").disabled');
    await evaluate('document.getElementById("inspectionStart").click()');
    await until('document.getElementById("inspectionState").textContent==="checking_power"');
    assert.equal(await evaluate('document.getElementById("inspectionStart").disabled'),true,'An active inspection cannot be restarted/extended');
    hardwareState.inspection={...hardwareState.inspection,state:'enumerated',reason:'Descriptor test only',oeHigh:false,voltage:4.740,currentMa:247.25,nominalCurrentMa:500,volatileWiper:239,vid:0x1234,pid:0xabcd,descriptors:'VID=1234 PID=abcd',manufacturer:'Mock manufacturer',product:'Mock device',busDiagnostics:'J=1 K=0 attach-event=1'};
    await until('document.getElementById("inspectionOutputs").textContent.includes("1234:abcd")');
    assert.match(await evaluate('document.getElementById("inspectionOutputs").textContent'),/NOT bench verified.*NOT calibration/);
    assert.match(await evaluate('document.getElementById("inspectionOutputs").textContent'),/Nominal 500 mA register/);
    assert.match(await evaluate('document.getElementById("inspectionOutputs").textContent'),/247\.250 mA.*NOT bench calibrated/);
    assert.match(await evaluate('document.getElementById("inspectionOutputs").textContent'),/4\.740 V.*4\.40–5\.25 V/,'Show the actual low-power test window from firmware');
    assert.match(await evaluate('document.getElementById("inspectionOutputs").textContent'),/Bus: J=1 K=0 attach-event=1/,'Keep real host bus diagnostics visible');
    assert.equal(await evaluate('document.getElementById("usbApprovePending").disabled'),true);
    await evaluate('document.getElementById("inspectionStop").click()');
    await until('document.getElementById("inspectionState").textContent==="stopped"');
    assert.equal(hardwareState.inspection.enLow,true);assert.equal(hardwareState.inspection.oeHigh,true);
    assert.equal(await evaluate('(()=>{DashboardState.meta.link="stale";renderInspectionTest(DashboardState);return document.getElementById("inspectionStart").disabled;})()'),true);
    assert.match(await evaluate('document.getElementById("authNote").textContent'),/identification only/);
    assert.match(await evaluate('document.getElementById("approvedBy").textContent'),/No USB authorization/);
    assert.equal(await evaluate('document.getElementById("usbApprovePending").disabled'),true);
    assert.equal(await evaluate('document.getElementById("audioTone").disabled'),true);
  }
  await cdp('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true });
  assert.equal(await evaluate('document.documentElement.scrollWidth > innerWidth'), false, 'Mobile overflow');
  await evaluate('document.getElementById("btnAppearance").click()');
  assert.equal(await evaluate('document.documentElement.scrollWidth > innerWidth'),false,'Daylight mobile overflow');
  await cdp('Emulation.setEmulatedMedia',{features:[{name:'prefers-reduced-motion',value:'reduce'}]});
  await until('document.getElementById("btnMotion").disabled');
  assert.equal(await evaluate('getComputedStyle(document.querySelector(".summary-card")).animationName'),'none','System reduced motion disables entry animations');
  await evaluate('document.getElementById("btnAppearance").click()');
  await evaluate('window.dispatchEvent(new WheelEvent("wheel")); window.scrollTo({top:document.getElementById("h-rfid").closest(".card").getBoundingClientRect().top+scrollY-70,behavior:"instant"})');
  await until('document.querySelector(".sidebar nav a[href=\\"#h-rfid\\"]").getAttribute("aria-current") === "location"');
  await evaluate('window.scrollTo({top:document.documentElement.scrollHeight,behavior:"instant"})');
  await until('document.querySelector(".sidebar nav a[href=\\"#h-admin\\"]").getAttribute("aria-current") === "location"');
  await evaluate('window.scrollTo({top:0,behavior:"instant"})');
  fs.writeFileSync(path.join(root, '.pio/dashboard-mobile.png'), Buffer.from((await cdp('Page.captureScreenshot')).data, 'base64'));
  await evaluate('window.confirm=()=>true; document.getElementById("btnSignOutTop").click()');
  await until('document.getElementById("appShell").hidden');
  assert.deepEqual(errors, [], 'Uncaught browser errors');
  console.log(`PASS (${live ? 'REAL ESP32' : 'mock API'}): separate MAX3421E communication/enumeration/VBUS status, USB card authorization display, enclosure light validity/recovery, login, card management, RFID/RGB states, attempt analytics, XLSX package and download, scroll navigation, refresh/logout, desktop/mobile layout; artifacts in .pio/`);
})().catch(error => { console.error(error); process.exitCode = 1; }).finally(() => {
  if (socket) socket.close();
  if (browser) browser.kill();
  server.closeAllConnections(); server.close();
});

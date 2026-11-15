// Real browser regression tests with explicit, local TEST FIXTURE responses.
// No fixture is included in firmware or the production desktop server.
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const http=require('node:http'),vm=require('node:vm'),{spawn}=require('node:child_process'),zlib=require('node:zlib'),crypto=require('node:crypto');
const {setTimeout:sleep}=require('node:timers/promises');
const root=path.resolve(__dirname,'..'),source=fs.readFileSync(path.join(root,'dashboard/app.js'),'utf8');
const core=vm.runInNewContext(source.split('const $=')[0]+';IotCore');
const bundled=fs.readFileSync(path.join(root,'.pio/build/iot_dashboard/iot-generated/iot_page.h'),'utf8');
const compressed=Buffer.from(bundled.match(/IOT_PAGE\[\] PROGMEM=\{([\d,]+)\}/)[1].split(',').map(Number));
const embedded=zlib.gunzipSync(compressed).toString('utf8'),csp=bundled.match(/R"CSP\(([\s\S]+)\)CSP"/)[1];
const embeddedScript=embedded.match(/<script>([\s\S]*?)<\/script>/)[1];
assert.ok(csp.includes("'sha256-"+crypto.createHash('sha256').update(embeddedScript).digest('base64')+"'"));
assert.ok(!embedded.includes('<script src='));assert.ok(!embedded.includes('href="styles.css"'));
console.log('PASS: production gzip bundle and exact script CSP hash');
let h=[];for(let i=0;i<2000;i++)core.append(h,{at:i*1000,v:5,i:4});assert.equal(h.length,901);
const d=core.path([{at:1,v:5},{at:2,v:null},{at:3,v:5}],'v',0,5,0,6);assert.equal((d.match(/M/g)||[]).length,2);assert.equal((d.match(/L/g)||[]).length,0);
assert.equal((core.path([{at:1,v:5},{at:4000,v:5}],'v',0,5000,0,6).match(/M/g)||[]).length,2);
assert.equal(core.mask('AA BB CC DD'),'•••• CCDD');
const sensor=core.sample({sensors:{inaConnected:false,voltage:0,current:0}},1);assert.equal(sensor.v,null);assert.equal(sensor.i,null);
console.log('PASS: bounded 15-minute history, gap paths, missing-data nulls, masked UIDs');
let signed=false,role='admin',offline=false,malformed=false,ack=true,commandId=0,commandResult='',indicator='Off',pendingManagement=false,bootId='TEST-FIXTURE';
let powerState="Disabled";
let displayMode="live",displayMessage="",speakerVolume=25,speakerPlaying=false,ringColour=255;
let validSensors=true,requestFailure=false,initialStateFailure=false;
const started=Date.now(),writes=[],cards=[{uid:'AA BB CC DD',name:'Aayush',role:'Admin',enabled:true},{uid:'11 22 33 44',name:'Shreya',role:'Employee',enabled:true}];
function state(){const t=Date.now()-started;return {bootId,display:{mode:displayMode,message:displayMessage},speaker:{ready:true,volume:speakerVolume,playing:speakerPlaying},ringColour,uptimeMs:t,registryRevision:1,sampleAtMs:t,controller:'Online',usb:{available:false},indicator:{state:indicator},power:{enableAvailable:validSensors,state:powerState,reason:'Controller reports EN LOW; physical isolation unverified'},sensors:{inaConnected:validSensors,lightConnected:validSensors,sampleAtMs:t,voltage:validSensors?4.94:null,current:validSensors?4.87:null,lux:validSensors?41.2:null,lightStatus:'Bright enclosure'},card:{name:'Shreya',role:'Employee',status:'Recognized; USB inspection unavailable',scannedAtMs:1},management:{pending:pendingManagement,message:pendingManagement?'Tap an existing admin card to confirm':'No changes pending'},command:{id:commandId,ackId:ack?commandId:0,result:commandResult},droppedCardEvents:0,events:[{id:1,atMs:1,action:'RFID',result:'Shreya / Employee: recognized; no USB access event'}]};}
const server=http.createServer(async(req,res)=>{
 res.setHeader('Cache-Control','no-store');let body='';for await(const chunk of req)body+=chunk;
 const form=new URLSearchParams(body);const send=(n,data)=>{res.writeHead(n,{'Content-Type':'application/json'});res.end(JSON.stringify(data));};
 if(req.url.startsWith('/api/')){
  if(offline)return send(503,{error:'TEST FIXTURE offline'});
  if(req.url==='/api/login'){signed=form.get('username')==='fixture'&&form.get('password')==='fixture';return send(signed?200:401,signed?{username:'Fixture administrator',role}:{error:'Incorrect credentials'});}
  if(!signed)return send(401,{error:'Sign in first'});
  if(req.url==='/api/session')return send(200,{username:'Fixture administrator',role});
  if(req.url==='/api/state'){if(initialStateFailure)return send(503,{error:'TEST FIXTURE initial telemetry unavailable'});return send(200,malformed?{broken:true}:state());}
  if(req.url==='/api/logout'){signed=false;return send(200,{ok:true});}
  if(req.url==='/api/cards')return send(200,{cards,revision:1,editable:true,needsProvisioning:false});
  if(req.url==='/api/policy')return send(200,{editable:true,records:[{fingerprint:'a'.repeat(64),product:'Saved Kingston policy',vid:0x0951,pid:0x1666,enabled:true}]});
  if(req.method==='POST'){assert.equal(req.headers['x-zerotrustusb-request'],'dashboard');writes.push({url:req.url,form});}
  if(req.url==='/api/control'){if(requestFailure)return send(409,{error:'TEST FIXTURE command rejected'});commandId++;commandResult='Success: indicator frame sent';if(form.get('action')==='power_on'){powerState='Starting';commandResult='Pending: 5 V starting; waiting for fresh INA219 qualification';}if(form.get('action')==='power_off'){powerState='Disabled';commandResult='Success: output disabled';}if(form.get('action')==='indicator_on')indicator='On';if(form.get('action')==='display_set'){displayMode=form.get('mode');displayMessage=form.get('message');}if(form.get('action')==='indicator_color')ringColour=parseInt(form.get('colour').slice(1),16);if(form.get('action')==='speaker_volume')speakerVolume=Number(form.get('volume'));if(form.get('action')==='speaker_beep')speakerPlaying=true;if(form.get('action')==='speaker_stop')speakerPlaying=false;return send(202,{id:commandId,status:'Pending'});}
  if(req.url==='/api/cards/add'){pendingManagement=true;return send(202,{cards,revision:1});}
  return send(409,{error:'Unavailable'});
 }
 const files={'/':'index.html','/app.js':'app.js','/styles.css':'styles.css'};if(!files[req.url]){res.writeHead(404);return res.end();}
 res.setHeader('Content-Security-Policy',csp);res.writeHead(200,{'Content-Type':req.url.endsWith('.js')?'text/javascript':req.url.endsWith('.css')?'text/css':'text/html'});res.end(req.url==='/'?embedded:fs.readFileSync(path.join(root,'dashboard',files[req.url])));
});
class CDP {
 constructor(ws){this.ws=ws;this.next=0;this.waiting=new Map();ws.onmessage=e=>{const data=JSON.parse(e.data);if(data.id){const p=this.waiting.get(data.id);if(p){this.waiting.delete(data.id);clearTimeout(p.timer);data.error?p.reject(Error(data.error.message)):p.resolve(data.result);}}};}
 send(method,params={}){return new Promise((resolve,reject)=>{const id=++this.next,timer=setTimeout(()=>{this.waiting.delete(id);reject(Error('CDP timeout: '+method));},12000);this.waiting.set(id,{resolve,reject,timer});this.ws.send(JSON.stringify({id,method,params}));});}
 async eval(expression){const r=await this.send('Runtime.evaluate',{expression,awaitPromise:true,returnByValue:true});if(r.exceptionDetails)throw Error(JSON.stringify(r.exceptionDetails));return r.result.value;}
}
(async()=>{
 await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));const port=server.address().port;
 const chrome=process.env.CHROME_PATH||'C:/Program Files/Google/Chrome/Application/chrome.exe';
 if(!fs.existsSync(chrome))throw Error('Chrome unavailable. Set CHROME_PATH to Chromium or Edge.');
 const out=path.join(root,'.pio/iot-browser');fs.mkdirSync(out,{recursive:true});
 const debugPort=19200+Math.floor(Math.random()*1000);
 const browser=spawn(chrome,['--headless=new','--no-first-run','--no-default-browser-check','--disable-extensions','--no-proxy-server','--remote-debugging-port='+debugPort,'--user-data-dir='+path.join(out,'profile-'+debugPort),'about:blank'],{windowsHide:true,stdio:'ignore'});
 let cdp;
 try{
  let pages;for(let i=0;i<80;i++){try{pages=(await(await fetch('http://127.0.0.1:'+debugPort+'/json')).json()).filter(p=>p.type==='page');if(pages.length)break;}catch{}await sleep(150);}
  if(!pages?.length)throw Error('Browser debugging endpoint unavailable');
  const ws=new WebSocket(pages[0].webSocketDebuggerUrl);await new Promise((resolve,reject)=>{ws.onopen=resolve;ws.onerror=reject;});cdp=new CDP(ws);
  await cdp.send('Page.enable');await cdp.send('Runtime.enable');
  await cdp.send('Page.addScriptToEvaluateOnNewDocument',{source:`window.confirm=()=>true;window.addEventListener('DOMContentLoaded',()=>{const b=document.createElement('div');b.textContent='BROWSER TEST · FIXTURE DATA';b.style='position:fixed;bottom:0;left:0;background:#f4d991;color:#172033;padding:3px 10px;font:11px system-ui;z-index:99';document.body.append(b);});`});
  await cdp.send('Emulation.setDeviceMetricsOverride',{width:1440,height:1100,deviceScaleFactor:1,mobile:false});
  await cdp.send('Page.navigate',{url:`http://127.0.0.1:${port}/`});for(let i=0;i<60;i++){if(await cdp.eval(`!!document.getElementById('loginGate')`))break;await sleep(100);}
  if(!await cdp.eval(`!!document.getElementById('loginGate')`))throw Error('Page failed to load: '+await cdp.eval('location.href+" "+document.body?.innerText'));
  assert.equal(await cdp.eval(`document.getElementById('loginGate').hidden`),false);
  async function login(){await cdp.eval(`document.getElementById('username').value='fixture';document.getElementById('password').value='fixture';document.getElementById('loginForm').requestSubmit();`);await sleep(550);}
  await login();assert.equal(await cdp.eval(`document.getElementById('app').hidden`),false);
  assert.equal(await cdp.eval(`document.getElementById('connection').textContent`),'Online');
  assert.equal(await cdp.eval(`document.getElementById('cardName').textContent`),'Shreya');
  assert.match(await cdp.eval(`document.getElementById('currentValue').textContent`),/4\.87 mA/);
  assert.match(await cdp.eval(`document.querySelector('.banner').textContent`),/module damaged; replacement pending/);
  await cdp.eval(`control('indicator_on')`);await sleep(350);await cdp.eval('refresh()');
  assert.equal(await cdp.eval(`document.getElementById('indicatorValue').textContent`),'On');
  assert.match(await cdp.eval(`document.getElementById('commandStatus').textContent`),/Success/);
  console.log('PASS: login, real-page rendering, graph units, unavailable USB, command ACK');
  assert.equal(await cdp.eval(`document.getElementById('overviewPowerOn').disabled`),false);
  await cdp.eval(`document.getElementById('overviewPowerOn').onclick()`);
  assert.equal(writes.at(-1).form.get('action'),'power_on');assert.equal(await cdp.eval(`document.getElementById('powerValue').textContent`),'Starting');
  powerState='Enabled';await cdp.eval('refresh()');assert.match(await cdp.eval(`document.getElementById('commandStatus').textContent`),/qualified/);
  assert.equal(await cdp.eval(`document.getElementById('overviewPowerOn').disabled`),true);
  await cdp.eval(`document.getElementById('overviewPowerOff').onclick()`);assert.equal(writes.at(-1).form.get('action'),'power_off');assert.equal(await cdp.eval(`document.getElementById('powerValue').textContent`),'Disabled');
  console.log('PASS: 5 V ON/OFF, starting/qualified acknowledgement and disabled duplicate ON control');

  const save=async name=>{const shot=await cdp.send('Page.captureScreenshot',{format:'png',captureBeyondViewport:false});fs.writeFileSync(path.join(out,name+'.png'),Buffer.from(shot.data,'base64'));};
  await save('desktop-overview');
  await cdp.eval('showTab(true)');await sleep(350);
  assert.equal(await cdp.eval(`document.querySelectorAll('#cardRows tr').length`),2);
  assert.ok(!(await cdp.eval(`document.getElementById('cardRows').textContent`)).includes('AA BB CC DD'));
  assert.match(await cdp.eval(`document.getElementById('deviceRows').textContent`),/Saved Kingston policy/);
  await cdp.eval(`document.getElementById('displayMode').value='message';document.getElementById('displayMessage').value='Welcome to our demo';document.getElementById('displayForm').requestSubmit();`);await sleep(350);
  assert.equal(writes.at(-1).form.get('message'),'Welcome to our demo');assert.match(await cdp.eval(`document.getElementById('displayReported').textContent`),/Custom message/);
  await cdp.eval(`document.getElementById('ringColourInput').value='#ff0000';document.getElementById('applyColour').onclick()`);
  assert.equal(writes.at(-1).form.get('colour'),'#ff0000');assert.match(await cdp.eval(`document.getElementById('colourReported').textContent`),/#FF0000/);
  await cdp.eval(`document.getElementById('speakerVolumeInput').value='75';document.getElementById('speakerVolumeInput').oninput();document.getElementById('applyVolume').onclick()`);
  assert.equal(writes.at(-1).form.get('volume'),'75');assert.match(await cdp.eval(`document.getElementById('speakerReported').textContent`),/75%/);
  await cdp.eval(`document.getElementById('speakerBeep').onclick()`);assert.match(await cdp.eval(`document.getElementById('speakerReported').textContent`),/Playing/);
  await cdp.eval(`document.getElementById('speakerStop').onclick()`);assert.match(await cdp.eval(`document.getElementById('speakerReported').textContent`),/Silent/);
  console.log('PASS: physical-output command payloads and acknowledged TFT message, RGB colour, speaker volume/beep/stop rendering');
  await save('desktop-admin');
  await cdp.eval(`current.card.uid='55 66 77 88';document.getElementById('useLastCard').click();`);
  assert.equal(await cdp.eval(`document.getElementById('cardUid').value`),'55 66 77 88');assert.equal(cards.length,2);
  await cdp.eval(`document.getElementById('cardOwner').value='New employee';document.getElementById('cardUid').value='55 66 77 88';document.getElementById('cardForm').requestSubmit();`);await sleep(450);
  assert.equal(cards.length,2);assert.equal(writes.at(-1).url,'/api/cards/add');assert.equal(await cdp.eval(`document.getElementById('saveCard').disabled`),true);
  console.log('PASS: masked cards, separate saved USB policy, deliberate enrollment pending confirmation');
  await cdp.eval('showTab(false)');await cdp.send('Emulation.setDeviceMetricsOverride',{width:390,height:844,deviceScaleFactor:1,mobile:true});await sleep(150);
  assert.equal(await cdp.eval(`document.documentElement.scrollWidth<=window.innerWidth`),true);await save('mobile-overview');
  await cdp.eval('showTab(true)');await sleep(200);assert.equal(await cdp.eval(`document.documentElement.scrollWidth<=window.innerWidth`),true);await save('mobile-admin');
  console.log('PASS: desktop/mobile rendered layouts, no page-wide horizontal overflow at 390px');
  validSensors=false;await cdp.eval('refresh()');assert.equal(await cdp.eval(`document.getElementById('overviewPowerOn').disabled`),true);assert.match(await cdp.eval(`document.getElementById('voltageValue').textContent`),/—/);assert.match(await cdp.eval(`document.getElementById('luxHint').textContent`),/SENSOR ERROR/);
  validSensors=true;await cdp.eval('refresh()');requestFailure=true;await cdp.eval(`control('indicator_off')`);assert.match(await cdp.eval(`document.getElementById('commandStatus').textContent`),/rejected/);requestFailure=false;
  ack=false;await cdp.eval(`control('indicator_off')`);assert.match(await cdp.eval(`document.getElementById('commandStatus').textContent`),/Pending/);await sleep(6200);assert.match(await cdp.eval(`document.getElementById('commandStatus').textContent`),/timed out/);ack=true;
  console.log('PASS: sensor errors produce gaps, rejection and missing command acknowledgements');
  malformed=true;await cdp.eval('refresh()');await sleep(4500);assert.equal(await cdp.eval(`document.getElementById('connection').textContent`),'Offline');malformed=false;await cdp.eval('refresh()');
  offline=true;await sleep(5000);assert.equal(await cdp.eval(`document.getElementById('indicatorValue').textContent`),'Unknown');assert.equal(await cdp.eval(`document.getElementById('powerValue').textContent`),'Unknown');assert.match(await cdp.eval(`document.getElementById('luxHint').textContent`),/Last known/);assert.equal(await cdp.eval(`document.getElementById('lightOn').disabled`),true);await save('mobile-offline');
  offline=false;await cdp.eval('refresh()');assert.equal(await cdp.eval(`document.getElementById('connection').textContent`),'Online');
  bootId='TEST-REBOOT';await cdp.eval('refresh()');assert.equal(await cdp.eval('history.length'),1);
  signed=false;await cdp.eval('refresh()');assert.equal(await cdp.eval(`document.getElementById('loginGate').hidden`),false);
  role='employee';await login();assert.equal(await cdp.eval(`document.getElementById('app').hidden`),true);assert.match(await cdp.eval(`document.getElementById('loginError').textContent`),/administrator/);
  console.log('PASS: malformed data, stale/offline/last-known, reconnect, reboot, session expiry, Employee console denial');
  role='admin';initialStateFailure=true;await login();await sleep(4500);
  assert.equal(await cdp.eval(`document.getElementById('connection').textContent`),'Offline');
  assert.equal(await cdp.eval(`document.getElementById('powerValue').textContent`),'Unknown');
  assert.equal(await cdp.eval(`document.getElementById('lightOn').disabled`),true);
  console.log('PASS: initial telemetry failure transitions Connecting to Offline without invented readings');
 }finally{if(cdp)cdp.ws.close();browser.kill();server.close();}
})().catch(e=>{console.error(e);server.close();process.exitCode=1;});

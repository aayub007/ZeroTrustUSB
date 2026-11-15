// Local fixture only. Start preview_server.py and headless Chrome on port 9231.
// Every API/control request is intercepted; this test cannot reach an ESP32.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const delay=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
  const base='http://127.0.0.1:8765';
  let state=await(await fetch(base+'/api/state')).json();
  state.volume=75;
  const cards=[{uid:'PREVIEW:EMPLOYEE',role:1},{uid:'PREVIEW:ADMIN',role:2}];
  const rules=[{id:0,identifiers:'PREVIEW FIXTURE / 0951:1666 / sample USB'}];
  let unavailable=false;const requests=[],errors=[];
  const tabs=await(await fetch('http://127.0.0.1:9231/json/list')).json();
  const ws=new WebSocket(tabs.find(t=>t.type==='page').webSocketDebuggerUrl);
  await new Promise(r=>ws.addEventListener('open',r,{once:true}));
  let id=0;const pending=new Map();
  function call(method,params={}){return new Promise((resolve,reject)=>{const n=++id;const timer=setTimeout(()=>{pending.delete(n);reject(Error('CDP timeout: '+method));},8000);pending.set(n,{resolve:v=>{clearTimeout(timer);resolve(v);},reject});ws.send(JSON.stringify({id:n,method,params}));});}
  ws.addEventListener('message',async e=>{
    const m=JSON.parse(e.data);
    if(m.id&&pending.has(m.id)){const p=pending.get(m.id);pending.delete(m.id);if(m.error)p.reject(Error(m.error.message));else p.resolve(m.result);return;}
    if(m.method==='Runtime.exceptionThrown')errors.push(m.params.exceptionDetails.text+' '+(m.params.exceptionDetails.exception?.description||''));
    if(m.method!=='Fetch.requestPaused')return;
    const {requestId,request}=m.params,url=new URL(request.url);
    try{
      if(url.pathname==='/api/state'){
        if(unavailable){await call('Fetch.failRequest',{requestId,errorReason:'ConnectionFailed'});return;}
        const value={...state,cards:state.admin?cards:[],rules:state.admin?rules:[]};
        await call('Fetch.fulfillRequest',{requestId,responseCode:200,responseHeaders:[{name:'Content-Type',value:'application/json'}],body:Buffer.from(JSON.stringify(value)).toString('base64')});return;
      }
      if(request.method==='POST'){
        const data=Object.fromEntries(new URLSearchParams(request.postData));requests.push({path:url.pathname,data});let responseCode=200,body='PREVIEW ONLY: accepted';
        if(url.pathname==='/login'){if(data.password==='preview-only')state.admin=true;else{responseCode=401;body='Preview login rejected';}}
        else if(!state.admin){responseCode=401;body='Admin login required';}
        else if(url.pathname==='/api/logout')state.admin=false;
        await call('Fetch.fulfillRequest',{requestId,responseCode,body:Buffer.from(body).toString('base64')});return;
      }
      await call('Fetch.continueRequest',{requestId});
    }catch(e){errors.push(e.message);}
  });
  const js=async expression=>{const r=await call('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true});if(r.exceptionDetails)throw Error(r.exceptionDetails.text);return r.result.value;};
  async function until(expression){for(let n=0;n<30;n++){if(await js(expression))return;await delay(120);}throw Error('UI condition failed: '+expression);}
  async function click(selector){await js(`document.querySelector(${JSON.stringify(selector)}).click()`);await delay(120);}
  async function refresh(){await click('#refreshButton');await until("document.querySelector('#connection').textContent.includes('Live')");await delay(150);}
  async function capture(name){const r=await call('Page.captureScreenshot',{format:'png',captureBeyondViewport:false});const file=path.resolve('.pio/dashboard-partner-'+name+'.png');fs.writeFileSync(file,Buffer.from(r.data,'base64'));console.log('Screenshot: '+file);}
  await call('Runtime.enable');await call('Page.enable');await call('Fetch.enable',{patterns:[{urlPattern:base+'/*'}]});
  await call('Emulation.setDeviceMetricsOverride',{width:1440,height:1080,deviceScaleFactor:1,mobile:false});
  await call('Page.navigate',{url:base+'/'});await until("document.querySelector('#connection')?.textContent.includes('Live')");
  assert.equal(await js("document.querySelector('#adminControls').hidden"),true);
  assert.equal(await js("document.querySelector('#voltageValue').textContent"),'4.960 V');
  await capture('overview');
  await click('[data-view=devices]');assert.match(await js("document.querySelector('#rulesTable').textContent"),/Sign in/);
  await click('[data-view=admin]');
  await js("document.querySelector('#password').value='incorrect';document.querySelector('#loginForm').requestSubmit()");
  await until("document.querySelector('#feedback').textContent.includes('rejected')");
  assert.equal(await js("document.querySelector('#adminControls').hidden"),true);
  await js("document.querySelector('#password').value='preview-only';document.querySelector('#loginForm').requestSubmit()");
  await until("!document.querySelector('#adminControls').hidden");
  assert.equal(await js("document.querySelector('#approve').disabled"),false);
  await click('#approve');await until("!document.querySelector('#approve').disabled");
  assert.ok(requests.some(r=>r.path==='/decision'&&r.data.action==='approve'&&r.data.request==='4'));
  await click('[data-admin-tab=cards]');assert.match(await js("document.querySelector('#cardsTable').textContent"),/PREVIEW:EMPLOYEE/);
  await click('[data-admin-tab=hardware]');await capture('admin-controls');
  await click('[data-sound=approved]');await until("!document.querySelector('[data-sound=approved]').disabled");
  await click('[data-volume=up]');await until("!document.querySelector('[data-volume=up]').disabled");
  assert.ok(requests.some(r=>r.path==='/speaker/play'&&r.data.clip==='approved'));
  assert.ok(requests.some(r=>r.path==='/speaker/volume'&&r.data.action==='up'));
  assert.equal(requests.filter(r=>r.path==='/decision').length,1,'audio did not send another approval');
  await click('[data-view=activity]');await js("document.querySelector('#eventSearch').value='RFID';document.querySelector('#eventSearch').dispatchEvent(new Event('input'))");
  assert.match(await js("document.querySelector('#eventsTable').textContent"),/RFID/);
  assert.doesNotMatch(await js("document.querySelector('#eventsTable').textContent"),/Approval: awaiting/);
  await click('[data-view=power]');assert.equal(await js('location.hash'),'#power');assert.equal(await js("document.querySelector('#powerValue').textContent"),'0.191 W');await capture('power');
  state.tamper=true;state.lux=200;state.state='TAMPER LOCKED';await refresh();
  assert.equal(await js("document.querySelector('#approve').disabled"),true);assert.equal(await js("document.querySelector('#unlock').disabled"),true);
  state.lux=40;await refresh();assert.equal(await js("document.querySelector('#unlock').disabled"),false);
  state.voltage=state.current=state.lux=null;await refresh();assert.equal(await js("document.querySelector('#powerValue').textContent"),'Unavailable');
  state.admin=false;await refresh();assert.equal(await js("document.querySelector('#adminControls').hidden"),true);
  assert.doesNotMatch(await js("document.querySelector('#rulesTable').textContent"),/0951/);
  state.usb.product='<img src=x onerror=alert(1)>';await refresh();assert.equal(await js("document.querySelector('#usbFields img')===null"),true);
  unavailable=true;await click('#refreshButton');await until("!document.querySelector('#offlineBanner').hidden");
  assert.equal(await js("document.querySelector('#approve').disabled"),true);assert.equal(await js("document.querySelector('#voltageValue').textContent"),'Unavailable');
  unavailable=false;state.tamper=false;state.state='ADMIN APPROVAL REQUIRED';state.voltage=4.96;state.current=38.5;state.lux=42.5;state.usb.product='PREVIEW FIXTURE USB';await refresh();
  await call('Emulation.setDeviceMetricsOverride',{width:390,height:844,deviceScaleFactor:1,mobile:true});
  for(const name of ['overview','employee','devices','activity','power','admin','settings']){
    await click(`[data-view=${name}]`);
    assert.ok(await js('document.documentElement.scrollWidth<=innerWidth+1'),'Mobile overflow: '+name);
  }
  await click('[data-view=overview]');assert.ok(await js("document.querySelector('#decisionBanner>div').getBoundingClientRect().width>=250"),'Mobile status reason remains readable');await capture('mobile');
  assert.deepEqual(errors,[]);console.log('PASS: login, anonymous/expired permissions, insertion-bound decision payload, audio isolation, filters, power, tamper, missing/stale data, XSS and seven mobile views.');
  await call('Browser.close');
})().catch(e=>{console.error(e);process.exitCode=1;});

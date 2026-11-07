// Mock API/DOM regression test. No fixture is used by firmware or uploaded UI.
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const html=fs.readFileSync('data/index.html','utf8'),js=html.match(/<script>([\s\S]*?)<\/script>/)[1];
const nodes=new Map();function node(){return {hidden:false,disabled:false,value:'',textContent:'',style:{},children:[],handlers:{},addEventListener(k,f){this.handlers[k]=f;},setAttribute(){},getAttribute(){return '';},append(...c){this.children.push(...c);},replaceChildren(){this.children=[];},click(){},querySelector(){return null;}};}
for(const m of html.matchAll(/\bid="([^"]+)"/g))nodes.set(m[1],node());
const el=id=>nodes.get(id)||null;let signed=false,expired=false;const writes=[];
const state={bootId:'MOCK-TEST',uptimeMs:4000,registryRevision:1,cardManagement:{pending:false,message:'No management pending'},usbRegistryReady:true,approvedDevices:[],reader:{ready:true,version:0xb2,cardReadVerified:true},card:{uid:'11 22 33 44',name:'Employee test',role:'Employee',status:'Active employee card',result:'employee_recognized',sequence:1,scannedAtMs:3000},sensors:{lightConnected:true,lux:10,lightSampleId:4},tamper:{status:'NORMAL',latched:false},usbHost:{ready:false,controllerConnected:false,revision:0,present:false,identified:false,persistentIdentity:false,vid:0,pid:0,manufacturer:'',product:'',serial:'',fingerprint:'',status:'USB unavailable'},authorization:{state:'unavailable',reason:'USB unavailable',classification:'unavailable',requiredAction:'No real device',granted:false,fault:false,authorizingRole:'None',authorizingId:'',insertion:'MOCK-TEST:0'},speaker:{pwmReady:true,state:'idle',selected:'',error:'',carrierHz:78125,volume:25,muted:false,autoBeep:false,files:[{available:true},{available:true},{available:true}]},log:[]};
const cards=[{uid:'63 DE 5E F6',name:'Admin test',role:'Admin',enabled:true},{uid:'11 22 33 44',name:'Employee test',role:'Employee',enabled:true}];
async function fetchMock(path,options={}){let status=200,data={};const body=options.body||new URLSearchParams();if((options.method||'GET')==='POST'){assert.equal(options.headers.get('X-ZeroTrustUSB-Request'),'dashboard');writes.push({path,body});}
if(path==='/api/login'){signed=body.get('username')==='test-user'&&body.get('password')==='test-pass';status=signed?200:401;data=signed?{username:'test-user',role:'admin'}:{error:'Incorrect credentials'};}
else if(!signed||expired){status=401;data={error:'Sign in first'};}
else if(path==='/api/session')data={username:'test-user',role:'admin'};
else if(path==='/api/state')data=structuredClone(state);
else if(path==='/api/cards')data={cards,editable:true,revision:state.registryRevision,needsProvisioning:false};
else if(path==='/api/cards/add'){state.cardManagement={pending:true,message:'Tap existing admin card to confirm'};data={cards,editable:true,revision:1};}
else if(path==='/api/speaker'){if(body.has('volume'))state.speaker.volume=Number(body.get('volume'));data={ok:true};}
else if(path==='/api/logout'){signed=false;data={ok:true};}
else {status=409;data={error:'USB unavailable; no real insertion'};}
return {ok:status<400,status,async json(){return data;}};}
const context=vm.createContext({document:{getElementById:el,createElement:node,querySelectorAll(){return [];},querySelector(){return null;}},fetch:fetchMock,Headers,URLSearchParams,AbortController,setTimeout,clearTimeout,setInterval(){},URL,Blob,Error,confirm:()=>true,prompt:()=>null,console});
const settle=async()=>{for(let i=0;i<15;i++)await new Promise(setImmediate);};
(async()=>{vm.runInContext(js,context);await settle();assert.equal(el('loginGate').hidden,false);assert.equal(el('appShell').hidden,true);
el('gUser').value='test-user';el('gPass').value='test-pass';await el('gateForm').handlers.submit({preventDefault(){}});await settle();
assert.equal(el('loginGate').hidden,true);assert.equal(el('appShell').hidden,false);assert.equal(el('cardRows').children.length,2);assert.equal(el('badgeUid').textContent,'11 22 33 44');assert.match(el('approvedBy').textContent,/Employee/);assert.match(el('portState').textContent,/UNAVAILABLE/);assert.equal(el('btnApprove').disabled,true);assert.equal(el('btnReject').disabled,true);
state.ring={ready:true,colour:'RED',reason:'USB unavailable / no authorized session'};await context.refresh();assert.equal(el('liveRgb').textContent,'RED');assert.match(el('liveRingReason').textContent,/unavailable/);assert.equal(el('readerRing').style.borderColor,'#ff0000');assert.equal(el('ringCaption').textContent,'PHYSICAL RING / RED');assert.equal(typeof el('btnResume').onclick,'function');assert.equal(el('liveCardColour').textContent,'Recognition only; see role/status above');
state.usbHost.present=state.usbHost.identified=state.usbHost.persistentIdentity=true;state.authorization.state='pending_admin';await context.refresh();assert.equal(el('sysState').textContent,'ADMIN APPROVAL REQUIRED');assert.equal(el('btnApprove').disabled,false);
state.authorization.state='pending_employee';await context.refresh();assert.equal(el('sysState').textContent,'EMPLOYEE ID REQUIRED');assert.equal(el('btnApprove').disabled,true);
state.authorization.state='pending_admin';state.tamper.status='TAMPER DETECTED';await context.refresh();assert.equal(el('sysState').textContent,'TAMPER DETECTED');assert.equal(el('btnApprove').disabled,true);
state.usbHost.present=state.usbHost.identified=state.usbHost.persistentIdentity=false;state.authorization.state='unavailable';state.tamper.status='NORMAL';
state.sensors.powerConnected=true;state.sensors.voltage=null;state.sensors.current=null;await context.refresh();assert.equal(el('powerSummary').textContent,'INA219 CONNECTED');for(const id of ['volts','amps','watts','currentMin','currentAverage','currentPeak'])assert.equal(el(id).textContent,'not connected');assert.match(el('currentWindow').textContent,/no voltage\/current samples/);
state.sensors.powerConnected=false;await context.refresh();assert.equal(el('powerSummary').textContent,'SENSOR ERROR');assert.equal(el('volts').textContent,'not connected');
state.sensors.lightConnected=false;state.sensors.lux=null;state.tamper.status='SENSOR ERROR';await context.refresh();assert.equal(el('lightLux').textContent,'Sensor unavailable.');assert.equal(el('lightStatus').textContent,'SENSOR ERROR');
state.sensors.lightConnected=true;state.sensors.lux=1;state.tamper.status='TAMPER DETECTED';await context.refresh();assert.equal(el('tamperAlert').hidden,false);assert.equal(el('lightLux').textContent,'1.00 lux');
el('audioVolume').value='40';el('audioVolume').oninput();await el('audioVolume').onchange();await settle();assert.equal(state.speaker.volume,40);assert.equal(writes.at(-1).body.get('volume'),'40');
el('cUid').value='AA BB CC DD';el('cOwner').value='New employee';el('cRole').value='employee';await el('btnAddCard').onclick();await settle();assert.equal(cards.length,2);assert.match(el('cardManagement').textContent,/Tap existing admin/);assert.equal(el('btnAddCard').disabled,true);
expired=true;await context.refresh();assert.equal(el('loginGate').hidden,false);assert.equal(el('appShell').hidden,true);
console.log('PASS: restored page login/session expiry, saved roles, RFID display, unavailable USB controls, tamper/error rendering, audio volume, deliberate staged card management');
})().catch(e=>{console.error(e);process.exitCode=1;});

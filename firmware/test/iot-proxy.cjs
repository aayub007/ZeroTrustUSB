// Tests the production desktop proxy using a local, explicit backend fixture.
const http=require('node:http'),assert=require('node:assert/strict'),{spawn}=require('node:child_process');
const {setTimeout:sleep}=require('node:timers/promises');
(async()=>{
 let seen=null;
 const backend=http.createServer((req,res)=>{seen={url:req.url,origin:req.headers.origin,cookie:req.headers.cookie,csrf:req.headers['x-zerotrustusb-request']};res.setHeader('Content-Type','application/json');res.statusCode=req.headers.cookie==='fixture_employee=1'?403:200;res.end(JSON.stringify(res.statusCode===403?{error:'Admin required'}:{ok:true}));});
 await new Promise(r=>backend.listen(0,'127.0.0.1',r));
 const target='http://127.0.0.1:'+backend.address().port;
 const port=21000+Math.floor(Math.random()*1000),base='http://127.0.0.1:'+port;
 const processHandle=spawn(process.execPath,['dashboard/serve.cjs'],{env:{...process.env,HOST:'127.0.0.1',PORT:String(port),CONTROLLER_URL:target},windowsHide:true,stdio:'ignore'});
 try{
  for(let i=0;i<50;i++){try{if((await fetch(base)).ok)break;}catch{}await sleep(100);}
  const page=await fetch(base);assert.equal(page.status,200);assert.match(page.headers.get('content-security-policy'),/default-src 'self'/);
  const ok=await fetch(base+'/api/control',{method:'POST',headers:{Origin:base,Cookie:'fixture_admin=1','X-ZeroTrustUSB-Request':'dashboard'},body:new URLSearchParams({action:'indicator_off'})});assert.equal(ok.status,200);assert.equal(seen.origin,target);assert.equal(seen.cookie,'fixture_admin=1');assert.equal(seen.csrf,'dashboard');
  const forbidden=await fetch(base+'/api/control',{method:'POST',headers:{Origin:'https://untrusted.invalid'}});assert.equal(forbidden.status,403);
  const employee=await fetch(base+'/api/cards',{headers:{Cookie:'fixture_employee=1'}});assert.equal(employee.status,403);
  assert.equal((await fetch(base+'/../secrets.h')).status,404);
  assert.equal((await fetch(base+'/api/state?target=http://untrusted.invalid')).status,400);
  backend.close();const unavailable=await fetch(base+'/api/state');assert.equal(unavailable.status,503);assert.match((await unavailable.json()).error,/unavailable|timed out/);
  console.log('PASS: production proxy serves local assets, forwards auth/CSRF, rejects cross-origin and arbitrary paths, preserves backend 403 and returns 503 offline');
 }finally{processHandle.kill();backend.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});

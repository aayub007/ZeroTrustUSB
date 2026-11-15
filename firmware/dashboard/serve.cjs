// Optional desktop viewer. Proxies the existing HTTP API; never invents telemetry.
const http=require('node:http'),fs=require('node:fs'),path=require('node:path');
const host=process.env.HOST||'127.0.0.1',port=Number(process.env.PORT||8787);
const target=process.env.CONTROLLER_URL?new URL(process.env.CONTROLLER_URL):null;
if(target&&(target.protocol!=='http:'||target.username||target.password||target.pathname!=='/'))throw Error('CONTROLLER_URL must be an HTTP controller origin without credentials or a path');
const files={'/':['index.html','text/html; charset=utf-8'],'/styles.css':['styles.css','text/css'],'/app.js':['app.js','text/javascript']};
const server=http.createServer((req,res)=>{
 res.setHeader('X-Content-Type-Options','nosniff');res.setHeader('Cache-Control','no-store');res.setHeader('X-Frame-Options','DENY');
 if(req.headers['sec-fetch-site']==='cross-site'||(req.headers.origin&&req.headers.origin!==`http://${req.headers.host}`)){res.writeHead(403,{'Content-Type':'application/json'});res.end(JSON.stringify({error:'Origin rejected'}));return;}
 if(req.url.startsWith('/api/')){
  if(!target){res.writeHead(503,{'Content-Type':'application/json'});res.end(JSON.stringify({error:'Controller offline. Set CONTROLLER_URL to connect; no demo data is substituted.'}));return;}
  if(!/^\/api\/[a-z/-]+$/.test(req.url)||!['GET','POST'].includes(req.method)){res.writeHead(400);res.end();return;}
  const headers={...req.headers,host:target.host};if(headers.origin)headers.origin=target.origin;
  const upstream=http.request(new URL(req.url,target),{method:req.method,headers,timeout:4000},up=>{res.writeHead(up.statusCode,up.headers);up.pipe(res);});
  upstream.on('timeout',()=>upstream.destroy(Error('Controller timeout')));
  upstream.on('error',()=>{if(!res.headersSent)res.writeHead(503,{'Content-Type':'application/json'});res.end(JSON.stringify({error:'Controller unavailable or timed out'}));});req.pipe(upstream);return;
 }
 const file=files[req.url];if(req.method!=='GET'||!file){res.writeHead(404);res.end();return;}
 res.setHeader('Content-Security-Policy',"default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; connect-src 'self'; object-src 'none'; frame-ancestors 'none'; base-uri 'none'");
 res.writeHead(200,{'Content-Type':file[1]});fs.createReadStream(path.join(__dirname,file[0])).pipe(res);
});
server.listen(port,host,()=>console.log(`ZeroTrustUSB: http://${host}:${port} · ${target?'controller proxy configured':'OFFLINE · no controller configured'}`));

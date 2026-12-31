/* node tests/solo_start.cjs [web directory] */
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const assert = require("node:assert/strict");
const web = path.resolve(process.argv[2] || path.join(__dirname,"../web"));
const page = fs.readFileSync(path.join(web,"game_web.html"),"utf8");

// The in-page server must not hold a second copy of index.data. This FS keeps or
// copies bytes as Emscripten's MEMFS does.
async function worker() {
  const archive = new Uint8Array(64).map((_,i)=>i).buffer;
  const list = [{filename:"/assets/a3d/a.a3d",start:0,end:24},{filename:"/assets/b.xp",start:24,end:64}];
  const files = new Map(), posted = [];
  const ctx = {
    location:{search:""}, console, TextDecoder, Uint8Array, clearInterval, encodeURIComponent,
    AK_MAPS:{maps:[{id:"moon",path:"assets/a3d/game_map_y8.a3d"}]}, ENV:{},
    FS:{createPath(){}, writeFile:(name,data,opts)=>files.set(name,opts?.canOwn ? data : data.slice())},
    fetch:async name=>({ok:true,json:async()=>list,arrayBuffer:async()=>{ assert.equal(name,"index.data?v=t"); return archive; }}),
    postMessage:m=>posted.push(m),
    importScripts:name=>{ if (name.startsWith("solo-server.js")) ctx.Module.preRun.forEach(fn=>fn()); }
  };
  ctx.self = ctx;
  vm.runInNewContext(fs.readFileSync(path.join(web,"solo-worker.js"),"utf8"),ctx);
  ctx.onmessage({data:{type:"start",version:"t"}});
  await new Promise(resolve=>setTimeout(resolve,20));
  assert.deepEqual(posted,[]);
  assert.equal(files.size,2);
  for (const f of list) {
    const data = files.get(f.filename);
    assert.deepEqual([...data],[...new Uint8Array(archive,f.start,f.end-f.start)]);
    assert.equal(data.buffer,archive,f.filename + " was copied out of index.data");
  }
}

function start() {
  const from = page.indexOf("// Game start checks"), to = page.indexOf("// End game start checks.");
  assert(from > 0 && to > from, "game start checks are missing");
  const stored = new Map();
  const storage = {setItem:(k,v)=>stored.set(k,v),getItem:k=>stored.get(k)??null,removeItem:k=>stored.delete(k)};
  const load = sessionStorage => {
    const ctx = {window:{}, console:{warn(){}}, sessionStorage,
      ak_authoritative_bootstrap_started_at:0, AK_AUTHORITATIVE_BOOTSTRAP_TIMEOUT_MS:20000};
    vm.runInNewContext(page.slice(from,to),ctx);
    return ctx;
  };

  // A killed page leaves its stage for the next one, which reports it once.
  let ctx = load(storage);
  assert.equal(ctx.TakeInterruptedStart(),"");
  ctx.RememberStartStage("connecting");
  ctx.RememberStartStage("loading");
  ctx = load(storage);
  assert.match(ctx.TakeInterruptedStart(),/reloaded.*\(loading\).*PLAY/);
  assert.equal(ctx.window.__ak_diag.interruptedStartStage,"loading");
  assert.equal(load(storage).TakeInterruptedStart(),"");
  // A start that ended, or a page that was left normally (""), leaves nothing.
  for (const end of ["game_running","connect_failed","hard_disconnected","server_redeploying",""]) {
    ctx.RememberStartStage("connecting");
    ctx.RememberStartStage(end);
    assert.equal(load(storage).TakeInterruptedStart(),"",end);
  }
  const blocked = new Proxy({},{get(){ throw Error("storage is blocked"); }});
  load(blocked).RememberStartStage("connecting");
  assert.equal(load(blocked).TakeInterruptedStart(),"");

  // A page that did not run for a minute still gets its time to start.
  ctx = load(storage);
  assert.equal(ctx.AuthoritativeBootstrapExpired(1e6),false);
  ctx.ak_authoritative_bootstrap_started_at = 1e6;
  assert.equal(ctx.AuthoritativeBootstrapExpired(1e6+16),false);
  assert.equal(ctx.AuthoritativeBootstrapExpired(1e6+60016),false);
  // A world that never arrives while the page runs still fails after 20 seconds.
  ctx = load(storage);
  ctx.ak_authoritative_bootstrap_started_at = 1e6;
  let t = 1e6;
  do t += 16; while (!ctx.AuthoritativeBootstrapExpired(t) && t < 1e6+60000);
  assert(t >= 1e6+20000 && t < 1e6+20016, "expired after " + (t-1e6));
  // A second attempt does not inherit the time of the first.
  ctx.ak_authoritative_bootstrap_started_at = t+5000;
  assert.equal(ctx.AuthoritativeBootstrapExpired(t+5016),false);

  // The page uses them.
  for (const use of [/function SetMpStage\(nextStage\)\s*\{\s*RememberStartStage\(nextStage\);/,
                     /addEventListener\('pagehide', function\(\) \{[^)]*\)[^)]*RememberStartStage\(""\);/,
                     /ShowLoginOverlay\(TakeInterruptedStart\(\)\);/,
                     /if \(AuthoritativeBootstrapExpired\(Date\.now\(\)\)\) \{/])
    assert(use.test(page),"not used by the page: " + use);
}

(async()=>{
  const failed = [];
  for (const test of [worker,start])
    try { await test(); console.log("PASS " + test.name); }
    catch (error) { failed.push(test.name); console.error("FAIL " + test.name + ": " + error.message); }
  process.exitCode = failed.length ? 1 : 0;
})();

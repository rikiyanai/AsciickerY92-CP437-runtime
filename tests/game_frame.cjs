/* node tests/game_frame.cjs */
const fs = require("node:fs");
const vm = require("node:vm");
const assert = require("node:assert/strict");
const page = fs.readFileSync(require("node:path").join(__dirname,"../web/game_web.html"),"utf8");
const part = page.slice(page.indexOf("var _rafId = 0;"),page.indexOf("// End game frame scheduling."));
const raf = new Map(), timers = new Map(), events = {}, frames = [];
let now = 0, next = 1, focus = true;
function add(table, value) { table.set(++next, value); return next; }
function listen(key, fn) { events[key] = fn; }
const ctx = {
  window:{requestAnimationFrame:fn=>add(raf,fn), cancelAnimationFrame:id=>raf.delete(id), addEventListener:listen},
  document:{visibilityState:"visible",hasFocus:()=>focus,addEventListener:listen},
  performance:{now:()=>now}, setTimeout:(fn,ms)=>add(timers,{fn,at:now+ms}),clearTimeout:id=>timers.delete(id),
  ak_hard_disconnected:false, AsciickerLoop(t) { frames.push(t); ctx.scheduleGameFrame(); }
};
vm.runInNewContext(part,ctx);
function until(t) {
  while (timers.size) {
    const [id,event]=timers.entries().next().value;
    if (event.at>t) break;
    timers.delete(id); now=event.at; event.fn();
  }
  now=t;
}
function display(t,stamp=t) {
  until(t);
  assert.equal(raf.size,1);
  const [id,fn]=raf.entries().next().value;
  raf.delete(id); fn(stamp);
}
ctx.scheduleGameFrame();
for(let i=1;i<=60;i++) display(i*16);
assert.equal(frames.length,60);
until(1960);
assert.equal(raf.size,1);
assert.equal(frames.length,89);
// Recovery starts after 66 ms. A 20 ms draw leaves 13 ms in a 33 ms frame.
const count=frames.length;
display(1961,1950);
assert.equal(frames.length,count);
display(1977);
assert.equal(frames.length,count+1);
ctx.document.visibilityState="hidden";
until(3000);
assert.equal(frames.length,count+1);
ctx.document.visibilityState="visible"; events.visibilitychange();
until(3070);
assert.equal(frames.length,count+3);
focus=false; until(4000);
assert.equal(frames.length,count+3);
focus=true; events.focus(); events.focus();
assert.equal(timers.size,1);
ctx.stopGameFrame();
assert.equal(raf.size+timers.size,0);
ctx.AsciickerLoop=t=>{frames.push(t); now+=20; ctx.scheduleGameFrame();};
ctx.scheduleGameFrame();
until(4066);
assert.equal([...timers.values()][0].at,4099);
until(4099);
assert.deepEqual(frames.slice(-2),[4066,4099]);
ctx.stopGameFrame();
ctx.ak_hard_disconnected=true; ctx.scheduleGameFrame();
assert.equal(raf.size+timers.size,0);
console.log("PASS display, 1 Hz, stale callbacks, visibility, focus and disconnect");

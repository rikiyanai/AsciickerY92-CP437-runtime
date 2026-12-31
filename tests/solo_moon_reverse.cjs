// Run after scripts/build-pages.sh with Node 22: node tests/solo_moon_reverse.cjs [.web]
// Walk left into the first Moon outcrop, release, then reverse at the default camera yaw.
// Drive the same worker and packets as single player, without setting player position.
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const root = path.resolve(process.argv[2] || '.web');
const engine = path.join(__dirname, '..', 'engine');
const table = fs.readFileSync(path.join(engine, 'actor_visual_profile_table.generated.h'), 'utf8');
const schema = fs.readFileSync(path.join(engine, 'actor_visual_profile.h'), 'utf8');
const join = Buffer.alloc(504);
join[0] = 71; // G, STRUCT_REQ_JOIN_V2
join.writeUInt16LE(Number(schema.match(/ACTOR_VISUAL_COMPILED_SCHEMA_VERSION\s*=\s*(\d+)/)[1]), 1);
for (const [offset, key] of [[3,'COMPILED_TABLE_SHA256'],[68,'IDS_SHA256'],[133,'GLYPH_MANIFEST_SHA256'],
                             [198,'CONTENT_PACK_ID'],[358,'LUT_SHA256'],[423,'PAGE_ATLAS_CHAIN_SHA256']]) {
  const field = table.match(new RegExp('ACTOR_VISUAL_PROFILE_' + key + ' = "([^"]*)"'));
  assert(field, key);
  join.write(field[1], offset);
}
join.write('walker', 327);

// Run with --spacing to inspect the two actors after settling at the Moon spawn.
const respawn = process.argv.includes('--respawn');
const skiing = respawn || process.argv.includes('--ski');
let died = false, revived;
let requested = false, beforeSki = false, afterSki = false, patrol, moved = false, hit = false, attacked = false;
const cross = process.argv.includes('--cross');
const spacing = cross || process.argv.includes('--spacing');
let clock = 1000, state, ack, companion;
Object.defineProperty(performance, 'now', {value: () => clock});
let firstPair;
function snapshot(packet) {
  const b = Buffer.from(packet);
  if (b[0] !== 98 && b[0] !== 113) return;
  ack = Buffer.from([65, 0, b[2], b[3]]);
  const stride = b.readUInt16LE(10);
  assert.equal(stride, 88);
  for (let p = 12; p + stride <= b.length; p += stride) {
    if (skiing) {
      const id = b.readUInt16LE(p), kind = b.readUInt16LE(p+7);
      if (id === 0) {
        if (respawn) {
          if (b.readInt16LE(p+26) <= 0) died = true;
          else if (died && !revived) {
            assert.equal(kind, 600, 'first living snapshot still wears dropped skis');
            revived = {tick:b.readUInt32LE(4), x:b.readFloatLE(p+10), y:b.readFloatLE(p+14)};
          }
        }
        if (!requested && b.readUInt32LE(4) >= 5) {
          assert.notEqual(kind, 605);
          beforeSki = true;
        }
        if (requested && kind === 605) afterSki = true;
        if (b.readInt16LE(p+26) < b.readInt16LE(p+28)) hit = true;
      } else if (kind === 605 || kind === 606) {
        const x = b.readFloatLE(p+10), y = b.readFloatLE(p+14);
        if (kind === 606) attacked = true;
        patrol ??= {id, x, y};
        if (id === patrol.id && Math.hypot(x-patrol.x,y-patrol.y) > 1) moved = true;
      }
    }
    if (b.readUInt16LE(p) === 50)
      companion = {tick:b.readUInt32LE(4), x:b.readFloatLE(p+10), y:b.readFloatLE(p+14)};
    if (b.readUInt16LE(p) === 0)
      state = {tick:b.readUInt32LE(4), x:b.readFloatLE(p+10), y:b.readFloatLE(p+14), seq:b.readUInt16LE(p+38)};
  }
  if (spacing && !firstPair && state && companion && state.tick === companion.tick) {
    firstPair = state.tick;
    const yaw = -57.4 * Math.PI / 180;
    const lateral = Math.abs((state.x-companion.x)*Math.cos(yaw)+(state.y-companion.y)*Math.sin(yaw));
    console.log({firstPair, lateral});
    assert(lateral >= 5.95, 'overlap on first snapshot');
  }
}
function run() {
  clearInterval(tickTimer);
  receive(2, join);
  let stop, seq = 0;
  for (let i = 0; i < (respawn ? 16500 : skiing ? 1800 : 550); i++) {
    clock += 8;
    if (ack) { receive(2, ack); ack = null; }
    if (i % 2 === 0) {
      const t = state?.tick || 0;
      const move = Buffer.alloc(9);
      move[0] = 77; // M
      move.writeInt8(cross ? (t >= 15 && t < 20 ? 127 : 0) : spacing ? 0 : t >= 15 && t < 37 ? -127 : t >= 78 ? 127 : 0, 1);
      if (skiing) {
        move[1] = revived && t > revived.tick + 130 && t < revived.tick + 180 ? 127 : 0;
        move[4] = 32;
        if (!requested && t >= 10) {
          const pickup = Buffer.alloc(16);
          pickup.write('I'); pickup[1] = 1; pickup.writeUInt16LE(0x6500,2);
          receive(2,pickup);
          requested = true;
        }
      }
      move.writeInt16LE(-5740, 5);
      move.writeUInt16LE(++seq, 7);
      receive(2, move);
      if (t < 78) stop = state;
    }
    step();
  }
  if (skiing) {
    if (respawn) {
      assert(revived && state.tick > revived.tick + 180);
      assert(Math.hypot(state.x-revived.x, state.y-revived.y) > 2, 'movement lost after respawn');
      console.log({revived, state});
    }
    console.log({beforeSki, requested, afterSki, patrol, moved, hit, attacked});
    assert(beforeSki && requested && afterSki && moved && hit && attacked);
    process.exit(0);
  }
  if (spacing) {
    if (cross) assert(state.x > -3, "short walk did not reach companion");
    assert(firstPair !== undefined && state.tick > 120 && companion.tick > 120);
    const yaw = -57.4 * Math.PI / 180;
    const dx = state.x - companion.x, dy = state.y - companion.y;
    const lateral = Math.abs(dx * Math.cos(yaw) + dy * Math.sin(yaw));
    console.log({state, companion, lateral});
    assert(lateral >= 5.95 && Math.hypot(dx,dy) < 9, 'companion covers player at Moon spawn');
    process.exit(0);
  }
  console.log({stop, state});
  assert(stop && stop.x < -12 && stop.y > -65, 'did not reach the outcrop');
  assert(stop.y < -57, 'passed through the outcrop');
  assert(state.seq > stop.seq + 50, 'reverse was not processed');
  assert(state.x > stop.x + 5 && state.y < stop.y - 5, 'stuck on Moon after reversing');
  process.exit(0);
}
const read = name => fs.readFileSync(path.join(root, name.split('?')[0]));
function load(name) { vm.runInThisContext(read(name).toString(), {filename:name}); }
Object.assign(globalThis, {
  self: globalThis, location: {href:'https://localhost/solo-worker.js', search:''},
  importScripts: load,
  fetch: async name => new Response(read(name), {headers:{
    'Content-Type':name.includes('.wasm') ? 'application/wasm' : 'application/octet-stream'}}),
  postMessage(m) {
    if (m.type === 'close') { console.error(m); process.exit(1); }
    if (m.type === 'open') setImmediate(run);
    if (m.type === 'data') snapshot(m.data);
  }
});
load('solo-worker.js');
onmessage({data:{type:'start', version:'test', map:AK_MAPS.maps.find(x => x.id === 'moon').path}});
setTimeout(() => { throw Error('solo worker did not start'); }, 30000);

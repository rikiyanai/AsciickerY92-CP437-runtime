const { test } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");
const zlib = require("node:zlib");
const path = require("node:path");

const source = fs.readFileSync(path.join(__dirname, "../web/map-catalog.js"), "utf8");
function pack(entries) {
  const parts = [Buffer.from("AKMP1")];
  for (const [name, data] of entries) {
    const header = Buffer.alloc(8), filename = Buffer.from(name), bytes = Buffer.from(data);
    header.writeUInt32LE(filename.length, 0);
    header.writeUInt32LE(bytes.length, 4);
    parts.push(header, filename, bytes);
  }
  return zlib.gzipSync(Buffer.concat(parts));
}
function setup(bytes) {
  const calls = [], files = new Map();
  const context = {
    URLSearchParams, TextDecoder, Uint8Array, DataView, DecompressionStream,
    fetch: async (url) => { calls.push(url); return new Response(bytes); }
  };
  vm.runInNewContext(source, context);
  return { maps: context.AK_MAPS, calls, files, fs: {
    mkdirTree() {},
    writeFile(name, data) { files.set(name, Buffer.from(data).toString()); }
  }};
}
test("the Moon is the existing Y8 demo, and unknown paths fall back to it", async () => {
  const t = setup();
  assert.equal(t.maps.selected("").path, "assets/a3d/game_map_y8.a3d");
  assert.equal(t.maps.selected("?map=missing").id, "moon");
  await t.maps.install("moon", t.fs);
  assert.equal(t.calls.length, 0);
});
test("map files and map-specific meshes overlay the same filesystem", async () => {
  const t = setup(pack([["assets/a3d/sbu_work.a3d", "scene"], ["assets/meshes/test.akm", "mesh"]]));
  await t.maps.install("sbu", t.fs, "v");
  assert.equal(t.calls[0], "map-packs/sbu.pack?v=v");
  assert.equal(t.files.get("assets/a3d/sbu_work.a3d"), "scene");
  assert.equal(t.files.get("assets/meshes/test.akm"), "mesh");
});
test("unsafe paths and incomplete entries fail", async () => {
  const t = setup(pack([["assets/meshes/../secret", "bad"]]));
  await assert.rejects(t.maps.install("garden", t.fs), /Invalid map path/);
  const bad = setup(zlib.gzipSync(Buffer.from("AKMP1abc")));
  await assert.rejects(bad.maps.install("garden", bad.fs), /Truncated map pack/);
});

test("town meshes have independent storage and share directory setup", async () => {
  const entries = [["assets/meshes/a.akm", "first"], ["assets/meshes/b.akm", "second"]];
  const t = setup(pack(entries));
  const stored = [], dirs = [];
  await t.maps.install("numabe", {
    mkdirTree(dir) { dirs.push(dir); },
    writeFile(name, data, opts) {
      assert.equal(opts.canOwn, true);
      assert.equal(data.buffer.byteLength, data.byteLength);
      stored.push(data);
    }
  });
  assert.deepEqual(dirs, ["assets/meshes"]);
  assert.notEqual(stored[0].buffer, stored[1].buffer);
  assert.deepEqual(stored.map(b => Buffer.from(b).toString()), ["first", "second"]);
});

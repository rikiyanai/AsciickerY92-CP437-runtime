// Runs the server (solo-server.js, solo-server.wasm) for solo.js. It reads the same
// index.data as the game; solo-files.json says where each file is in it.
"use strict";
importScripts("map-catalog.js" + self.location.search);

var version = "";
var tickTimer = 0;
var selectedMap = "assets/a3d/game_map_y8.a3d";

function url(name) {
  return name + (version ? "?v=" + encodeURIComponent(version) : "");
}

async function load(name) {
  var response = await fetch(url(name));
  if (!response.ok) throw new Error(name + ": HTTP " + response.status);
  return response;
}

function fail(error) {
  clearInterval(tickTimer);
  postMessage({ type: "close", code: 1011, reason: String((error && error.message) || error) });
}

async function start() {
  var parts = await Promise.all([
    load("solo-files.json").then(function (r) { return r.json(); }),
    load("index.data").then(function (r) { return r.arrayBuffer(); })
  ]);
  var map = AK_MAPS.maps.find(function (entry) { return entry.path === selectedMap; });
  if (!map) throw Error("Unknown map");
  var files = parts[0];
  var data = new Uint8Array(parts[1]);

  self.Module = {
    arguments: [selectedMap],
    locateFile: url,
    print: function () {},
    printErr: function (text) { console.warn("[solo server] " + text); },
    preRun: [function () {
      // It writes this report for operators; nobody reads it here.
      ENV.ASCIICKER_AUTH_PUBLISH_INTERVAL = "600";
      files.forEach(function (file) {
        var cut = file.filename.lastIndexOf("/");
        FS.createPath("/", file.filename.slice(1, cut), true, true);
        // The files stay views of index.data. A copy of each would hold the
        // whole archive twice while a phone is already short of memory.
        FS.writeFile(file.filename, data.subarray(file.start, file.end), { canOwn: true });
      });
      data = null;
      if (map.id !== "moon") {
        Module.addRunDependency("selected-map");
        AK_MAPS.install(map.id, FS, version).then(function () {
          Module.removeRunDependency("selected-map");
        }).catch(fail);
      }
    }],
    soloSend: function (opcode, bytes) {
      if (opcode === 8) {
        var code = bytes.length >= 2 ? bytes[0] << 8 | bytes[1] : 1000;
        clearInterval(tickTimer);
        postMessage({ type: "close", code: code, reason: new TextDecoder().decode(bytes.subarray(2)) });
      } else if (opcode === 9) {
        receive(10, bytes);
      } else if (opcode === 1 || opcode === 2) {
        postMessage({ type: "data", data: bytes.buffer }, [bytes.buffer]);
      }
    },
    onAbort: fail,
    postRun: [function () {
      if (!Module._SoloConnect()) {
        fail("the server did not start");
        return;
      }
      tickTimer = setInterval(step, 8);
      postMessage({ type: "open" });
    }]
  };
  importScripts(url("solo-server.js"));
}

function receive(opcode, bytes) {
  var at = Module._malloc(bytes.length || 1);
  Module.HEAPU8.set(bytes, at);
  Module._SoloReceive(opcode, at, bytes.length);
  Module._free(at);
}

function step() {
  try {
    Module._SoloStep();
  } catch (error) {
    fail(error);
  }
}

self.onmessage = function (event) {
  var m = event.data;
  if (m.type === "start") {
    version = m.version;
    selectedMap = m.map || selectedMap;
    start().catch(fail);
  } else if (m.type === "data") {
    receive(2, new Uint8Array(m.data));
  }
};

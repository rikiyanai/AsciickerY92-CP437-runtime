/* Shared by the page and the solo worker. Paths name the actual files in the game FS. */
(function (scope) {
  "use strict";
  var maps = [
    { id: "moon", title: "Moon", path: "assets/a3d/game_map_y8.a3d", note: "Y8 demo" },
    { id: "sbu", title: "SBU campus", path: "assets/a3d/sbu_work.a3d" },
    { id: "numabe", title: "Numabe", path: "assets/a3d/numabe_town/output.a3d" },
    { id: "garden", title: "Sculpture Garden", path: "assets/a3d/sculpture_garden.a3d" }
  ];
  function selected(search) {
    var path = new URLSearchParams(search).get("map");
    return maps.find(function (map) { return map.path === path; }) || maps[0];
  }
  // Read one file at a time so the large town need not be copied as a single buffer.
  async function install(id, fs, version) {
    if (id === "moon") return;
    if (!maps.some(function (map) { return map.id === id; })) throw Error("Unknown map");
    var response = await fetch("map-packs/" + id + ".pack?v=" + encodeURIComponent(version || ""));
    if (!response.ok) throw Error("Map download: HTTP " + response.status);
    var reader = response.body.pipeThrough(new DecompressionStream("gzip")).getReader();
    var chunk = new Uint8Array(0), offset = 0;
    async function read(size, eof) {
      var result = new Uint8Array(size), at = 0;
      while (at < size) {
        if (offset === chunk.length) {
          var next = await reader.read();
          if (next.done) {
            if (eof && at === 0) return null;
            throw Error("Truncated map pack");
          }
          chunk = next.value; offset = 0;
        }
        var n = Math.min(size - at, chunk.length - offset);
        result.set(chunk.subarray(offset, offset + n), at);
        offset += n; at += n;
      }
      return result;
    }
    var directories = new Set();
    var decoder = new TextDecoder();
    if (decoder.decode(await read(5)) !== "AKMP1") throw Error("Invalid map pack");
    for (;;) {
      var header = await read(8, true);
      if (!header) break;
      var view = new DataView(header.buffer);
      var nameSize = view.getUint32(0, true), size = view.getUint32(4, true);
      if (nameSize > 4096 || size > 256 * 1024 * 1024) throw Error("Invalid map entry");
      var name = decoder.decode(await read(nameSize));
      if (!/^assets\/(a3d|meshes)\/[\w./ -]+$/.test(name) || name.includes("..")) throw Error("Invalid map path");
      var dir = name.slice(0, name.lastIndexOf("/"));
      if (!directories.has(dir)) {
        fs.mkdirTree(dir);
        directories.add(dir);
      }
      // read() allocates a dedicated array for each file. MEMFS can keep it
      // without a second copy of the town in both the client and solo worker.
      fs.writeFile(name, await read(size), { canOwn: true });
    }
  }
  scope.AK_MAPS = { maps: maps, selected: selected, install: install };
})(globalThis);

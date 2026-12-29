// Single player without a server: the authoritative server runs in a Web Worker of
// this page (solo-worker.js), and the client talks to it through an object that
// behaves like a WebSocket. scripts/build-pages.sh adds this file to index.html.
// ?server=host:port still joins a real server.
(function () {
  "use strict";

  function SoloSocket() {
    this.readyState = 0;
    this.bufferedAmount = 0;
    this.binaryType = "arraybuffer";
    var self = this;
    var version = window.__akBuildVersion || "";
    var worker = this._worker = new Worker("solo-worker.js?v=" + encodeURIComponent(version));
    worker.onmessage = function (event) {
      var m = event.data;
      if (self.readyState === 3) return;
      if (m.type === "open") {
        self.readyState = 1;
        if (self.onopen) self.onopen({});
      } else if (m.type === "data") {
        if (self.onmessage) self.onmessage({ data: m.data });
      } else if (m.type === "close") {
        self._end(m.code || 1006, m.reason || "");
      }
    };
    worker.onerror = function (event) {
      console.error("[solo] " + (event.message || "worker failed"));
      self._end(1006, "single player stopped: " + (event.message || "worker failed"));
    };
    worker.postMessage({ type: "start", version: version, map: AK_MAPS.selected(location.search).path });
  }

  SoloSocket.prototype._end = function (code, reason) {
    if (this.readyState === 3) return;
    this.readyState = 3;
    this._worker.terminate();
    if (this.onclose) this.onclose({ code: code, reason: reason, wasClean: code === 1000 });
  };

  SoloSocket.prototype.send = function (data) {
    if (this.readyState !== 1) return;
    var bytes = new Uint8Array(data).slice();
    this._worker.postMessage({ type: "data", data: bytes.buffer }, [bytes.buffer]);
  };

  SoloSocket.prototype.close = function () {
    this._end(1000, "");
  };

  window.AK_SOLO = {
    url: "single player",
    connect: function () { return new SoloSocket(); }
  };

  window.addEventListener("DOMContentLoaded", function () {
    var input = document.getElementById("server-addr");
    if (input) input.placeholder = "empty for single player";
  });
})();

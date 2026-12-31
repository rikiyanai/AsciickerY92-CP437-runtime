# Runtime reference

Run commands from the repository root.

The renderer keeps the original CP437 byte-cell path for glyph IDs `0..255`. Y9-2 also supports manifest-declared extended glyph IDs through an extended-glyph sidecar, so the current runtime is not limited to CP437 even though that remains its compatibility fast path.

## Runtime layout

The repository has three main executable surfaces:

1. The authoritative server simulates the game and owns multiplayer state.
2. The native client runs the game in a terminal.
3. The browser client uses WebAssembly. A local multiplayer setup connects to a separate server over WebSocket; the hosted single player demo runs its server in a browser worker.

The repository also includes the map and asset formats, actor-appearance compiler inputs and generated tables, glyph manifests and atlases, and standalone contract tests used by those runtime paths.

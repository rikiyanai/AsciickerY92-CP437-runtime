// solo_web.h - in-page replacement for the sockets of the server
//
// Only used with ASCIICKER_SOLO_WEB: the authoritative server, compiled to
// WebAssembly, runs in a Web Worker of the page and has exactly one client.
// server_tick.cpp keeps its accept ring, WebSocket framing and IO loop. The calls
// below hand it the bytes of that client instead of a TCP connection.
#pragma once

#ifdef ASCIICKER_SOLO_WEB

#include <poll.h>
#include <stddef.h>
#include <sys/types.h>

struct ServerState;

static const int SOLO_CLIENT_FD = 1 << 20;

int solo_poll(struct pollfd* fds, int nfds, int timeout_ms);
ssize_t solo_recv(int fd, void* data, size_t len, int flags);
ssize_t solo_send(int fd, const void* data, size_t len, int flags);

// True until the IO loop found nothing more to do in this step.
bool SoloIOLoopActive();

// Implemented in server_tick.cpp, called by solo_web.cpp.
void SoloTickBegin(ServerState* state);
void SoloTickStep(ServerState* state);
void* IOThreadEntry(void* arg);

// Called by main() instead of listening on a port.
void SoloServerReady(ServerState* state);

#endif

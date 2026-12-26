// solo_web.cpp - the server's only client is the page it runs in
//
// web/solo-worker.js calls SoloConnect, SoloReceive and SoloStep. Packets for the
// page leave through Module.soloSend(opcode, bytes). See solo_web.h.

#ifdef ASCIICKER_SOLO_WEB

#include <emscripten.h>
#include <errno.h>
#include <string.h>
#include <vector>

#include "platform_net.h"
#include "server_state.h"
#include "solo_web.h"

EM_JS(void, solo_deliver, (int opcode, const uint8_t* data, int size), {
	Module.soloSend(opcode, HEAPU8.slice(data, data + size));
});

static ServerState* solo_state = 0;
static std::vector<uint8_t> solo_in;   // WebSocket frames from the page
static std::vector<uint8_t> solo_out;  // WebSocket frames for the page
static bool solo_io_active = false;

bool SoloIOLoopActive()
{
	return solo_io_active;
}

int solo_poll(struct pollfd* fds, int nfds, int)
{
	int ready = 0;
	for (int i = 0; i < nfds; i++)
	{
		fds[i].revents = 0;
		if (fds[i].fd != SOLO_CLIENT_FD)
			continue;
		if ((fds[i].events & POLLIN) && !solo_in.empty())
			fds[i].revents |= POLLIN;
		if (fds[i].events & POLLOUT)
			fds[i].revents |= POLLOUT;
		if (fds[i].revents)
			ready++;
	}
	if (!ready)
		solo_io_active = false;
	return ready;
}

ssize_t solo_recv(int fd, void* data, size_t len, int)
{
	if (fd != SOLO_CLIENT_FD || solo_in.empty())
	{
		errno = EAGAIN;
		return -1;
	}
	size_t n = len < solo_in.size() ? len : solo_in.size();
	memcpy(data, solo_in.data(), n);
	solo_in.erase(solo_in.begin(), solo_in.begin() + n);
	return (ssize_t)n;
}

ssize_t solo_send(int fd, const void* data, size_t len, int)
{
	if (fd != SOLO_CLIENT_FD)
	{
		errno = EBADF;
		return -1;
	}
	const uint8_t* bytes = (const uint8_t*)data;
	solo_out.insert(solo_out.end(), bytes, bytes + len);
	return (ssize_t)len;
}

static void SoloFlush()
{
	size_t at = 0;
	while (solo_out.size() - at >= 2)
	{
		const uint8_t* f = solo_out.data() + at;
		const size_t have = solo_out.size() - at;
		uint64_t size = f[1] & 0x7F;
		size_t header = 2;
		if (size == 126)
		{
			if (have < 4) break;
			size = WS_READ_U16_BE(f + 2);
			header = 4;
		}
		else if (size == 127)
		{
			if (have < 10) break;
			size = WS_READ_U64_BE(f + 2);
			header = 10;
		}
		if (have < header + size) break;
		solo_deliver(f[0] & 0x0F, f + header, (int)size);
		at += header + (size_t)size;
	}
	solo_out.erase(solo_out.begin(), solo_out.begin() + at);
}

void SoloServerReady(ServerState* state)
{
	solo_state = state;
	SoloTickBegin(state);
}

extern "C"
{

// What the accept thread does after the handshake.
EMSCRIPTEN_KEEPALIVE int SoloConnect()
{
	if (!solo_state)
		return 0;
	solo_in.clear();
	solo_out.clear();
	AcceptRing* ring = &solo_state->accept_ring;
	AcceptEvent* ev = &ring->events[ring->write & SVR_ACCEPT_RING_MASK];
	const int slot = 0;
	if (solo_state->slot_bitmask & (1u << slot))
		return 0;
	solo_state->slot_bitmask |= 1u << slot;
	ev->socket = SOLO_CLIENT_FD;
	ev->slot = slot;
	ev->peer_ip = 0;
	ring->write++;
	return 1;
}

EMSCRIPTEN_KEEPALIVE void SoloReceive(int opcode, const uint8_t* data, int size)
{
	uint8_t header[4] = { (uint8_t)(0x80 | opcode), (uint8_t)size };
	int header_size = 2;
	if (size >= 126)
	{
		header[1] = 126;
		WS_WRITE_U16_BE(header + 2, (uint16_t)size);
		header_size = 4;
	}
	solo_in.insert(solo_in.end(), header, header + header_size);
	solo_in.insert(solo_in.end(), data, data + size);
}

EMSCRIPTEN_KEEPALIVE void SoloStep()
{
	if (!solo_state)
		return;
	solo_io_active = true;
	IOThreadEntry(solo_state);
	SoloTickStep(solo_state);
	solo_io_active = true;
	IOThreadEntry(solo_state);
	SoloFlush();
}

}

#endif

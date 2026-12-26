/*
 * Packet bounds regression tests.
 */
#ifdef __AMIGA__
#include <proto/dos.h>
#include <amistdio.h>
#else
#include <stdio.h>
#endif
#include <stdint.h>
#include <string.h>

#include <ssh.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sshsession.h>
#include <forwardchannel.h>

// Stubs for the server-only shell glue pulled in by sshsession.cpp.
struct MsgPort * port;
struct Task * thisTask;
struct Library * SocketBase;
struct Device * TimerBase;
unsigned stackSize = 4096;
char const * homeDir = "RAM:";
char const * passwords = "";
int stopped;
bool hasChacha = true;
bool hasAes = true;
#ifdef __AMIGA__
struct SignalSemaphore theLock;
#else
#include <pthread.h>
pthread_mutex_t theLock;
#endif
uint8_t hostPK[32];
uint8_t hostSK[64];
Stack<Listener> listeners(10);
void handleMsg(struct Message *) {}

class TestSshSession {
	static bool string_bounds() {
		uint8_t data[16];
		memset(data, 0, sizeof(data));
		// length 8 but only 4 bytes remain
		data[0] = 0; data[1] = 0; data[2] = 0; data[3] = 8;
		uint8_t *p = data;
		return sshString(p, data + 8) == 0;
	}

	static bool truncated_channel_data(SshSession &s) {
		uint8_t data[8] = { 0 };
		return !s.handleChannelData(data, data + 3);
	}

	static bool oversized_channel_data(SshSession &s) {
		uint8_t data[16] = { 0 };
		// channel 0, length 8, but only 4 data bytes follow
		data[7] = 8;
		return !s.handleChannelData(data, data + 12);
	}

	static bool truncated_channel_request(SshSession &s) {
		uint8_t data[8] = { 0 };
		return !s.handleChannelRequest(data, data + 3);
	}

	static bool truncated_open_channel(SshSession &s) {
		uint8_t data[8] = { 0 };
		return !s.handleOpenChannel(data, data + 3);
	}

	static bool truncated_user_auth(SshSession &s) {
		uint8_t data[8] = { 0 };
		return !s.handleUserAuthRequest(data, data + 3);
	}

	static bool truncated_service(SshSession &s) {
		uint8_t data[8] = { 0 };
		return !s.handleServiceRequest(data, data + 3);
	}

public:
	static bool run() {
		SshSession *s = new SshSession(-1);
		return string_bounds()
			&& truncated_channel_data(*s)
			&& oversized_channel_data(*s)
			&& truncated_channel_request(*s)
			&& truncated_open_channel(*s)
			&& truncated_user_auth(*s)
			&& truncated_service(*s);
	}
};

int main() {
	puts("testPacket");
	bool ok = TestSshSession::run();
	puts(ok ? "testPacket OK" : "testPacket FAILED");
	return ok ? 0 : 10;
}

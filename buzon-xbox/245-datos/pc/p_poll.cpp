// p_poll puerto...: que protocolo detecta el juego en 127.0.0.1:puerto y con cual entraria (ThreadConnectToServer).
#include "ProtocolVersion.h"
#include "java/JavaNetwork.h"
#include <cstdio>
#include <cstdlib>
int main(int n, char **a) {
	for (int i = 1; i < n; ++i) {
		int det = 0, on = 0, mx = 0; long long ms = 0; std::string motd;
		bool ok = protocol::pollServerUnified("127.0.0.1", atoi(a[i]), 0, det, motd, on, mx, ms, nullptr);
		int usa = ok && det > 0 ? ProtocolVersions::resolveSupported(det) : ProtocolVersions::kDefaultVersion;
		printf("%s ok=%d detectado=%d usa=%d (%s)\n", a[i], ok, det, usa, ProtocolVersions::displayName(usa).c_str()); fflush(stdout);
	}
}

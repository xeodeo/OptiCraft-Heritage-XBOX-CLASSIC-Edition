// Ps2NetLog.cpp — debug: mirror every log line over UDP to a PC.
//
// Port del XboxNetLog.cpp a PS2. En consola real el log normal solo acaba en
// debug.log; para ver el log en VIVO del juego (como hacemos en Xbox)
// mandamos cada linea como UN datagrama UDP a <host>:9999. El receptor del PC
// es el mismo `xbox-spike/escuchar_log.py` (es agnostico de plataforma, solo
// escucha UDP 9999 en 0.0.0.0).
//
// Activar con `-DPS2_NETLOG_HOST="192.168.0.18" -DMC_LOG_LEVEL=1` al configurar
// el preset `ps2-release`. Requiere `PS2_ENABLE_NETWORK=ON` (adaptor Ethernet
// PS2 + stack ps2ip inicializado). Sin PS2_NETLOG_HOST los simbolos son no-op
// y no se enlaza nada de red por esta via.
//
// Usuario 30-11-2026: lo pidio para diagnosticar el lag que se nos va en PS2
// como ya hicimos en Xbox real.
#ifdef PS2_PLATFORM

#ifdef PS2_NETLOG_HOST

#include "platform/Log.h"
#include "ps2/network/Ps2Network.h"

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace
{
const unsigned short kPort = 9999;
int s_socket = -1;
sockaddr_in s_target = {};
bool s_inSend = false;
int s_loggedSendErrors = 0;
}

extern "C" void ps2NetLogInit()
{
	MC_LOG_INFO("network", "[PS2] ps2NetLogInit target=%s:%u\n", PS2_NETLOG_HOST, static_cast<unsigned>(kPort));
	McLog::flush();

	// El stack de red PS2 se inicializa una sola vez; si multiplayer ya lo
	// levanto, este initialize() es inofensivo.
	if (!Ps2Network::initialize())
	{
		MC_LOG_ERROR("network", "[PS2] ps2NetLogInit aborted: Ps2Network::initialize() failed\n");
		McLog::flush();
		return;
	}

	const int fd = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (fd < 0)
	{
		MC_LOG_ERROR("network", "[PS2] ps2NetLogInit socket() failed fd=%d errno=%d\n", fd, errno);
		McLog::flush();
		return;
	}

	s_target = {};
	s_target.sin_family = AF_INET;
	s_target.sin_port = htons(kPort);
	s_target.sin_addr.s_addr = ::inet_addr(PS2_NETLOG_HOST);
	s_socket = fd;

	const char* probe = "[MC][I][network] [PS2] UDP netlog probe\n";
	s_inSend = true;
	const int sent = ::sendto(s_socket, probe, static_cast<int>(std::strlen(probe)), 0,
		reinterpret_cast<const sockaddr*>(&s_target), sizeof(s_target));
	const int sendErr = errno;
	s_inSend = false;

	if (sent < 0)
	{
		MC_LOG_ERROR("network", "[PS2] ps2NetLogInit probe sendto(%s:%u) failed rc=%d errno=%d\n",
			PS2_NETLOG_HOST, static_cast<unsigned>(kPort), sent, sendErr);
	}
	else
	{
		MC_LOG_INFO("network", "[PS2] ps2NetLogInit ready fd=%d probe_sendto=%d bytes to %s:%u\n",
			s_socket, sent, PS2_NETLOG_HOST, static_cast<unsigned>(kPort));
	}
	McLog::flush();
}

extern "C" void ps2NetLogSend(const char* line)
{
	if (s_socket < 0 || line == nullptr || s_inSend)
		return;

	s_inSend = true;
	// UDP no garantiza entrega ni orden; perder alguna linea bajo carga es
	// aceptable para debug. No bloqueamos si el send falla.
	const int rc = ::sendto(s_socket, line, static_cast<int>(std::strlen(line)), 0,
		reinterpret_cast<const sockaddr*>(&s_target), sizeof(s_target));
	const int err = errno;
	if (rc < 0 && s_loggedSendErrors < 3)
	{
		++s_loggedSendErrors;
		// s_inSend sigue activo: esta linea entra a debug.log pero no reentra a sendto.
		MC_LOG_ERROR("network", "[PS2] ps2NetLogSend sendto failed (#%d) rc=%d errno=%d\n",
			s_loggedSendErrors, rc, err);
	}
	s_inSend = false;
}

// Boot breadcrumbs only: a hard hang (GS/DMA spin) can stop the system before
// the IOP has pushed the last datagrams out, so the log appeared to stop at a
// different line every run. Sleeping briefly lets each line leave the console.
extern "C" void ps2NetLogSettle()
{
	if (s_socket >= 0)
		usleep(15000);
}

#else

#include "platform/Log.h"

extern "C" void ps2NetLogInit()
{
	MC_LOG_INFO("network", "[PS2] ps2NetLogInit: UDP mirror disabled (no PS2_NETLOG_HOST)\n");
	McLog::flush();
}
extern "C" void ps2NetLogSend(const char*) {}
extern "C" void ps2NetLogSettle() {}

#endif // PS2_NETLOG_HOST

#endif // PS2_PLATFORM

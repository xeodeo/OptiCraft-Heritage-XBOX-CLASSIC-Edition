#pragma once

#include <cstddef>
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

namespace JavaNetwork
{

class Socket
{
public:
	virtual ~Socket() = default;

	virtual bool connect(const std::string &host, int port) = 0;
	// Hint for the next connect(); backends without a non-blocking connect ignore it.
	virtual void setConnectTimeoutMs(int) {}
	virtual int read(char *buffer, int length) = 0;
	virtual bool write(const char *buffer, int length) = 0;
	virtual bool flush() = 0;
	virtual void interruptRead() { close(); }
	// Optional per-read deadline for status pings and other bounded exchanges (erluza protocol layer).
	virtual void setReadTimeout(int timeoutMs) { (void)timeoutMs; }
	virtual void close() = 0;
	virtual std::string getRemoteSocketAddress() const = 0;
	virtual std::size_t getReceivedByteCount() const { return 0; }
	virtual std::size_t getSentByteCount() const { return 0; }
};

// Connected-peer UDP datagram socket used by RakNet/Bedrock (erluza protocol layer).
// recvPacket returns >0 datagram bytes, 0 on read timeout, or <0 on close/error.
class UdpSocket
{
public:
	virtual ~UdpSocket() = default;

	virtual bool connect(const std::string &host, int port) = 0;
	virtual int recvPacket(void *buffer, int maxLength) = 0;
	virtual bool sendPacket(const void *data, int length) = 0;
	virtual void setReadTimeout(int timeoutMs) { (void)timeoutMs; }
	virtual void close() = 0;
};

std::unique_ptr<Socket> createSocket();
std::unique_ptr<UdpSocket> createUdpSocket();

std::unique_ptr<std::istream> createInputStream(Socket &socket);
std::unique_ptr<std::ostream> createOutputStream(Socket &socket);

enum class HttpResult
{
	Ok,
	NotFound,
	NoConnection,
	InvalidResponse,
	TooLarge
};

// Small platform layer for Java-like URL/HttpURLConnection operations.
// The Minecraft port should call this instead of platform APIs directly.
HttpResult httpGetUrl(const std::string &url,
                      std::vector<unsigned char> &outData,
                      int *outStatusCode = nullptr,
                      std::size_t maxBytes = 64 * 1024,
                      int timeoutMs = 8000);
bool readUrl(const std::string &url, std::vector<unsigned char> &data);
int getResponseCode(const std::string &url);
bool postUrl(const std::string &url, const std::string &contentType,
             const std::string &body, std::vector<unsigned char> &response);

}

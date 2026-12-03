#pragma once

#include "java/JavaNetwork.h"
#include "java/JavaNetworkStream.h"
#include "platform/net/ConsoleTls.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Shared HTTP/1.1 + HTTPS client for Original Xbox and PS2.
// Extracted from JavaNetworkXbox.cpp so both consoles share one battle-tested
// streaming/chunked/redirect HTTP stack over ConsoleTls (Mbed TLS 3.6.2) and
// each console only supplies its 4 TCP primitives in TcpOps.
namespace ConsoleHttp
{
struct TcpOps
{
    intptr_t invalidHandle = -1;
    // Resolves host and connects TCP within timeoutMs. Returns invalidHandle on failure.
    intptr_t (*connect)(const char *host, int port, int timeoutMs, const char *&outError) = nullptr;
    // > 0 bytes sent, <= 0 error or timeout.
    int (*sendTimeout)(intptr_t handle, const char *data, int length, int timeoutMs) = nullptr;
    // > 0 bytes received, 0 peer closed, < 0 error or timeout.
    int (*recvTimeout)(intptr_t handle, char *buffer, int length, int timeoutMs) = nullptr;
    void (*close)(intptr_t handle) = nullptr;
    const char *userAgent = "OptiCraft-Console/1.0";
};

struct Request
{
    std::string method = "GET";
    std::string url;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
    std::size_t maxResponseBytes = 256 * 1024;
    int connectTimeoutMs = 15000;
    int idleTimeoutMs = 20000;
    const std::atomic<bool> *cancel = nullptr;
    ConsoleTls::VerifyMode verify = ConsoleTls::VerifyMode::Relaxed;
    const char *caPem = nullptr;
    std::size_t caPemLen = 0;
};

struct Response
{
    int statusCode = -1;
    std::vector<unsigned char> body;
    std::string errorDetail;
};

JavaNetwork::HttpResult httpGetUrl(const TcpOps &ops,
                                   const std::string &url,
                                   std::vector<unsigned char> &outData,
                                   int *outStatusCode,
                                   std::size_t maxBytes,
                                   int timeoutMs);

JavaNetwork::HttpResult httpGetStream(const TcpOps &ops,
                                      const std::string &url,
                                      JavaNetwork::HttpStreamSink &sink,
                                      int *outStatusCode,
                                      const JavaNetwork::HttpStreamOptions &options);

JavaNetwork::HttpResult httpGetToMemory(const TcpOps &ops,
                                        const std::string &url,
                                        std::vector<unsigned char> &out,
                                        std::size_t maxBytes,
                                        int *outStatusCode,
                                        const JavaNetwork::HttpStreamOptions &options);

// Generic GET/POST request with custom headers and selectable TLS verification
// (used by postUrl and Microsoft/Mojang auth).
JavaNetwork::HttpResult httpRequest(const TcpOps &ops,
                                    const Request &request,
                                    Response &response);

// Platform-dispatched StrictCa HTTPS auth transport (implemented by
// JavaNetworkXbox.cpp on Xbox and JavaNetwork_ps2.cpp on PS2 when TLS is enabled).
bool platformAuthSupported();
JavaNetwork::HttpResult platformAuthRequest(const Request &request, Response &response);
} // namespace ConsoleHttp

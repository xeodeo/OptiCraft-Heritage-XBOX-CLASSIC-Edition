#include "platform/net/ConsoleHttp.h"

#include "java/System.h"
#include "platform/Log.h"
#include "platform/PlatformConfig.h"
#include "platform/Mutex.h"

#include <algorithm>
#include <mutex>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace ConsoleHttp
{
namespace
{
struct ParsedHttpUrl
{
    std::string host;
    int port = 80;
    std::string path;
    bool secure = false;
};

bool parseHttpUrl(const std::string &url, ParsedHttpUrl &out)
{
    const std::string httpPrefix = "http://";
    const std::string httpsPrefix = "https://";
    std::size_t hostStart = 0;
    if (url.size() > httpsPrefix.size() && url.compare(0, httpsPrefix.size(), httpsPrefix) == 0)
    {
        out.secure = true;
        hostStart = httpsPrefix.size();
    }
    else if (url.size() > httpPrefix.size() && url.compare(0, httpPrefix.size(), httpPrefix) == 0)
    {
        out.secure = false;
        hostStart = httpPrefix.size();
    }
    else
    {
        return false;
    }

    const std::size_t pathPos = url.find('/', hostStart);
    const std::string authority = (pathPos == std::string::npos)
        ? url.substr(hostStart)
        : url.substr(hostStart, pathPos - hostStart);
    out.path = (pathPos == std::string::npos) ? "/" : url.substr(pathPos);
    out.port = out.secure ? 443 : 80;

    const std::size_t colonPos = authority.rfind(':');
    if (colonPos != std::string::npos)
    {
        out.host = authority.substr(0, colonPos);
        const int p = std::atoi(authority.substr(colonPos + 1).c_str());
        if (p <= 0 || p > 65535)
            return false;
        out.port = p;
    }
    else
    {
        out.host = authority;
    }
    return !out.host.empty();
}

std::string toLowerAscii(std::string s)
{
    for (char &c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool isCancelled(const std::atomic<bool> *cancel)
{
    return cancel != nullptr && cancel->load(std::memory_order_acquire);
}

struct StreamConnection
{
    const TcpOps &ops;
    intptr_t sock;
    ConsoleTls::Session *tls = nullptr;

    explicit StreamConnection(const TcpOps &tcpOps)
        : ops(tcpOps), sock(tcpOps.invalidHandle)
    {
    }

    ~StreamConnection() { close(); }

    static int bioSend(void *ctx, const char *data, int length, int timeoutMs)
    {
        StreamConnection *c = static_cast<StreamConnection *>(ctx);
        return c->ops.sendTimeout(c->sock, data, length, timeoutMs);
    }

    static int bioRecv(void *ctx, char *buffer, int length, int timeoutMs)
    {
        StreamConnection *c = static_cast<StreamConnection *>(ctx);
        return c->ops.recvTimeout(c->sock, buffer, length, timeoutMs);
    }

    bool openTls(const char *host, int timeoutMs, char *error, int errorSize,
                 ConsoleTls::VerifyMode verify, const char *caPem, std::size_t caPemLen)
    {
        ConsoleTls::BioOps bio{};
        bio.ctx = this;
        bio.send = bioSend;
        bio.recv = bioRecv;
        tls = ConsoleTls::open(bio, host, timeoutMs, error, errorSize, verify, caPem, caPemLen);
        return tls != nullptr;
    }

    void close()
    {
        if (tls != nullptr)
        {
            ConsoleTls::close(tls);
            tls = nullptr;
        }
        if (sock != ops.invalidHandle)
        {
            ops.close(sock);
            sock = ops.invalidHandle;
        }
    }

    int recv(char *buffer, int length, int timeoutMs)
    {
        return tls != nullptr ? ConsoleTls::recv(tls, buffer, length, timeoutMs)
                              : ops.recvTimeout(sock, buffer, length, timeoutMs);
    }

    bool sendAll(const char *data, std::size_t size, int timeoutMs)
    {
        std::size_t sent = 0;
        while (sent < size)
        {
            const int chunk = static_cast<int>(std::min<std::size_t>(size - sent, 16384));
            const int n = tls != nullptr
                ? ConsoleTls::send(tls, data + sent, chunk, timeoutMs)
                : ops.sendTimeout(sock, data + sent, chunk, timeoutMs);
            if (n <= 0)
                return false;
            sent += static_cast<std::size_t>(n);
        }
        return true;
    }
};

class ChunkedDecoder
{
public:
    bool feed(const unsigned char *data, std::size_t length, JavaNetwork::HttpStreamSink &sink)
    {
        std::size_t i = 0;
        while (i < length && state != State::Done && state != State::Error)
        {
            if (state == State::Size)
            {
                const unsigned char c = data[i++];
                if (c == '\n')
                {
                    if (!anyHex)
                        continue;
                    state = remaining == 0 ? State::Trailer : State::Data;
                    anyHex = false;
                    inExtension = false;
                }
                else if (c == '\r' || c == ' ' || c == '\t')
                {
                }
                else if (c == ';')
                    inExtension = true;
                else if (!inExtension)
                {
                    int v = -1;
                    if (c >= '0' && c <= '9') v = c - '0';
                    else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
                    else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
                    if (v < 0 || remaining > (0x7fffffffffffLL >> 4))
                    {
                        state = State::Error;
                        break;
                    }
                    remaining = (remaining << 4) | v;
                    anyHex = true;
                }
            }
            else if (state == State::Data)
            {
                const std::size_t take = static_cast<std::size_t>(
                    std::min<long long>(remaining, static_cast<long long>(length - i)));
                if (!sink.onData(data + i, take))
                {
                    state = State::Error;
                    break;
                }
                i += take;
                remaining -= static_cast<long long>(take);
                if (remaining == 0)
                    state = State::Size;
            }
            else
            {
                const unsigned char c = data[i++];
                if (c == '\n')
                {
                    if (trailerLineLength == 0)
                        state = State::Done;
                    trailerLineLength = 0;
                }
                else if (c != '\r')
                    ++trailerLineLength;
            }
        }
        return state != State::Error;
    }

    bool done() const { return state == State::Done; }

private:
    enum class State { Size, Data, Trailer, Done, Error };
    State state = State::Size;
    long long remaining = 0;
    bool anyHex = false;
    bool inExtension = false;
    int trailerLineLength = 0;
};

class MemorySink final : public JavaNetwork::HttpStreamSink
{
public:
    MemorySink(std::vector<unsigned char> &target, std::size_t limit)
        : out(target), maxBytes(limit)
    {
    }

    bool onResponse(int, long long contentLength) override
    {
        if (contentLength > static_cast<long long>(maxBytes))
        {
            tooLarge = true;
            return false;
        }
        if (contentLength > 0)
            out.reserve(static_cast<std::size_t>(contentLength));
        return true;
    }

    bool onData(const unsigned char *data, std::size_t length) override
    {
        if (out.size() + length > maxBytes)
        {
            tooLarge = true;
            return false;
        }
        out.insert(out.end(), data, data + length);
        return true;
    }

    std::vector<unsigned char> &out;
    std::size_t maxBytes;
    bool tooLarge = false;
};

bool resolveRedirectUrl(const ParsedHttpUrl &parsed, const std::string &location, std::string &outUrl)
{
    if (location.rfind("http://", 0) == 0 || location.rfind("https://", 0) == 0)
    {
        outUrl = location;
        return true;
    }
    if (!location.empty() && location[0] == '/')
    {
        const int defaultPort = parsed.secure ? 443 : 80;
        outUrl = std::string(parsed.secure ? "https://" : "http://") + parsed.host +
                 (parsed.port != defaultPort ? (":" + std::to_string(parsed.port)) : "") + location;
        return true;
    }
    return false;
}

bool hasHeader(const std::vector<std::pair<std::string, std::string>> &headers, const char *lowerName)
{
    for (const auto &h : headers)
    {
        if (toLowerAscii(h.first) == lowerName)
            return true;
    }
    return false;
}

JavaNetwork::HttpResult executeStream(const TcpOps &ops,
                                      const std::string &method,
                                      const std::string &url,
                                      const std::vector<std::pair<std::string, std::string>> &extraHeaders,
                                      const std::string &requestBody,
                                      JavaNetwork::HttpStreamSink &sink,
                                      int *outStatusCode,
                                      int connectTimeoutMs,
                                      int idleTimeoutMs,
                                      int totalDeadlineMs,
                                      const std::atomic<bool> *cancel,
                                      const char *accept,
                                      ConsoleTls::VerifyMode verify,
                                      const char *caPem,
                                      std::size_t caPemLen,
                                      bool followRedirects,
                                      bool allowNon2xxBody,
                                      std::string *outErrorDetail)
{
#if PLATFORM_PS2
    // WHY one at a time: on the real PS2 (03-12) a Modrinth download running next to the pack verifier
    // died with ssl_read -0x7180 (bad record MAC) after 818 KB: two threads reading lwIP sockets at once
    // corrupted received data. Serialise whole requests; the verifier just waits for the download.
    static PlatformMutex s_ps2RequestLock;
    std::lock_guard<PlatformMutex> ps2RequestGuard(s_ps2RequestLock);
#endif
    if (outStatusCode != nullptr)
        *outStatusCode = -1;
    if (ops.connect == nullptr || ops.sendTimeout == nullptr || ops.recvTimeout == nullptr || ops.close == nullptr)
        return JavaNetwork::HttpResult::NoConnection;

    // If a UI screen calls ConsoleTls::shutdown() while this worker is connecting or
    // handshaking, release the shared TLS state again once this request unwinds.
    const unsigned int tlsEpochBefore = ConsoleTls::shutdownEpoch();
    struct LateTlsCleanup
    {
        unsigned int epochBefore;
        ~LateTlsCleanup()
        {
            if (ConsoleTls::shutdownEpoch() != epochBefore)
                ConsoleTls::shutdown();
        }
    } lateTlsCleanup{tlsEpochBefore};

    const long_t startMs = System::currentTimeMillis();
    auto stepTimeout = [&](int baseMs) -> int {
        if (totalDeadlineMs <= 0)
            return baseMs;
        const long_t elapsed = System::currentTimeMillis() - startMs;
        if (elapsed >= static_cast<long_t>(totalDeadlineMs))
            return 0;
        const int rem = totalDeadlineMs - static_cast<int>(elapsed);
        return std::min(baseMs, rem);
    };

    const int maxAttempts = followRedirects ? 6 : 1;
    std::string currentUrl = url;
    for (int redirect = 0; redirect < maxAttempts; ++redirect)
    {
        if (isCancelled(cancel))
            return JavaNetwork::HttpResult::NoConnection;

        ParsedHttpUrl parsed;
        if (!parseHttpUrl(currentUrl, parsed))
            return JavaNetwork::HttpResult::InvalidResponse;

        const int connBudget = stepTimeout(connectTimeoutMs);
        if (connBudget <= 0)
            return JavaNetwork::HttpResult::NoConnection;

        StreamConnection conn(ops);
        const char *connectErr = nullptr;
        conn.sock = ops.connect(parsed.host.c_str(), parsed.port, connBudget, connectErr);
        if (conn.sock == ops.invalidHandle)
        {
            MC_LOG_INFO("network", "ConsoleHttp connect failed: %s:%d (%s)\n",
                        parsed.host.c_str(), parsed.port,
                        connectErr != nullptr ? connectErr : "error");
            if (outErrorDetail != nullptr && connectErr != nullptr)
                *outErrorDetail = connectErr;
            return JavaNetwork::HttpResult::NoConnection;
        }

        if (isCancelled(cancel))
            return JavaNetwork::HttpResult::NoConnection;

        if (parsed.secure)
        {
            const int tlsBudget = stepTimeout(connectTimeoutMs);
            if (tlsBudget <= 0)
                return JavaNetwork::HttpResult::NoConnection;
            char tlsError[160] = {};
            if (!conn.openTls(parsed.host.c_str(), tlsBudget, tlsError, sizeof(tlsError),
                              verify, caPem, caPemLen))
            {
                MC_LOG_INFO("network", "ConsoleHttp %s\n", tlsError);
                if (outErrorDetail != nullptr)
                    *outErrorDetail = tlsError;
                return JavaNetwork::HttpResult::NoConnection;
            }
        }

        if (isCancelled(cancel))
            return JavaNetwork::HttpResult::NoConnection;

        std::string req;
        req.reserve(320 + parsed.path.size() + extraHeaders.size() * 48);
        req += method;
        req += ' ';
        req += parsed.path;
        req += " HTTP/1.1\r\nHost: ";
        req += parsed.host;
        if (parsed.port != (parsed.secure ? 443 : 80))
        {
            req += ':';
            req += std::to_string(parsed.port);
        }
        req += "\r\n";
        if (!hasHeader(extraHeaders, "user-agent"))
        {
            req += "User-Agent: ";
            req += (ops.userAgent != nullptr ? ops.userAgent : "OptiCraft-Console/1.0");
            req += "\r\n";
        }
        if (!hasHeader(extraHeaders, "accept"))
        {
            req += "Accept: ";
            req += (accept != nullptr ? accept : "*/*");
            req += "\r\n";
        }
        if (!hasHeader(extraHeaders, "accept-encoding"))
            req += "Accept-Encoding: identity\r\n";
        for (const auto &h : extraHeaders)
        {
            req += h.first;
            req += ": ";
            req += h.second;
            req += "\r\n";
        }
        if (!requestBody.empty() && !hasHeader(extraHeaders, "content-length"))
        {
            req += "Content-Length: ";
            req += std::to_string(requestBody.size());
            req += "\r\n";
        }
        req += "Connection: close\r\n\r\n";

        const int sendBudget = stepTimeout(idleTimeoutMs);
        if (sendBudget <= 0 || !conn.sendAll(req.data(), req.size(), sendBudget))
            return JavaNetwork::HttpResult::NoConnection;
        if (!requestBody.empty())
        {
            const int bodyBudget = stepTimeout(idleTimeoutMs);
            if (bodyBudget <= 0 || !conn.sendAll(requestBody.data(), requestBody.size(), bodyBudget))
                return JavaNetwork::HttpResult::NoConnection;
        }

        // Read header block (up to 16 KB) plus any initial body bytes.
        // Heap-allocate the 8 KiB I/O scratch buffer to save stack on PS2 worker threads.
        constexpr std::size_t kIoBufBytes = 8192;
        std::unique_ptr<unsigned char[]> buffer(new unsigned char[kIoBufBytes]);
        std::vector<unsigned char> head;
        head.reserve(2048);
        std::size_t headerEnd = std::string::npos;
        while (headerEnd == std::string::npos)
        {
            if (isCancelled(cancel))
                return JavaNetwork::HttpResult::NoConnection;
            const int readBudget = stepTimeout(idleTimeoutMs);
            if (readBudget <= 0)
                return JavaNetwork::HttpResult::NoConnection;
            const int n = conn.recv(reinterpret_cast<char *>(buffer.get()), static_cast<int>(kIoBufBytes), readBudget);
            if (n <= 0)
                return head.empty() ? JavaNetwork::HttpResult::NoConnection : JavaNetwork::HttpResult::InvalidResponse;
            const std::size_t searchFrom = head.size() >= 3 ? head.size() - 3 : 0;
            head.insert(head.end(), buffer.get(), buffer.get() + n);
            for (std::size_t i = searchFrom; i + 3 < head.size(); ++i)
            {
                if (head[i] == '\r' && head[i + 1] == '\n' && head[i + 2] == '\r' && head[i + 3] == '\n')
                {
                    headerEnd = i;
                    break;
                }
            }
            if (headerEnd == std::string::npos && head.size() > 16384)
                return JavaNetwork::HttpResult::InvalidResponse;
        }

        const std::string headerStr(reinterpret_cast<const char *>(head.data()), headerEnd);
        const std::size_t firstLineEnd = headerStr.find("\r\n");
        const std::string statusLine = firstLineEnd == std::string::npos
            ? headerStr
            : headerStr.substr(0, firstLineEnd);
        int statusCode = -1;
        const std::size_t sp1 = statusLine.find(' ');
        if (sp1 != std::string::npos)
            statusCode = std::atoi(statusLine.c_str() + sp1 + 1);
        if (outStatusCode != nullptr)
            *outStatusCode = statusCode;

        std::string location;
        bool isChunked = false;
        long long contentLength = -1;
        if (firstLineEnd != std::string::npos)
        {
            std::size_t pos = firstLineEnd + 2;
            while (pos < headerStr.size())
            {
                const std::size_t next = headerStr.find("\r\n", pos);
                const std::string line = next == std::string::npos
                    ? headerStr.substr(pos)
                    : headerStr.substr(pos, next - pos);
                const std::size_t colon = line.find(':');
                if (colon != std::string::npos)
                {
                    const std::string key = toLowerAscii(line.substr(0, colon));
                    std::string val = line.substr(colon + 1);
                    while (!val.empty() && (val.front() == ' ' || val.front() == '\t'))
                        val.erase(val.begin());
                    while (!val.empty() && (val.back() == ' ' || val.back() == '\t' || val.back() == '\r'))
                        val.pop_back();
                    if (key == "location")
                        location = val;
                    else if (key == "transfer-encoding" && toLowerAscii(val).find("chunked") != std::string::npos)
                        isChunked = true;
                    else if (key == "content-length")
                        contentLength = std::atoll(val.c_str());
                }
                if (next == std::string::npos)
                    break;
                pos = next + 2;
            }
        }

        if (followRedirects &&
            (statusCode == 301 || statusCode == 302 || statusCode == 303 || statusCode == 307 || statusCode == 308) &&
            !location.empty())
        {
            if (!resolveRedirectUrl(parsed, location, currentUrl))
                return JavaNetwork::HttpResult::InvalidResponse;
            continue;
        }

        if (!allowNon2xxBody)
        {
            // WHY no 403: the old Xbox code returned InvalidResponse there, so GuiSearchSkin retries over https.
            if (statusCode == 404 || statusCode == 400 || statusCode == 410 || statusCode == 422)
                return JavaNetwork::HttpResult::NotFound;
            if (statusCode < 200 || statusCode >= 300)
                return JavaNetwork::HttpResult::InvalidResponse;
        }

        if (statusCode == 204 || statusCode == 304)
            contentLength = 0;
        if (isChunked)
            contentLength = -1;
        if (!sink.onResponse(statusCode, contentLength))
            return JavaNetwork::HttpResult::InvalidResponse;

        ChunkedDecoder chunked;
        long long received = 0;
        auto deliver = [&](const unsigned char *data, std::size_t length) -> bool {
            if (length == 0)
                return true;
            if (isChunked)
                return chunked.feed(data, length, sink);
            if (contentLength >= 0 && received + static_cast<long long>(length) > contentLength)
                length = static_cast<std::size_t>(contentLength - received);
            received += static_cast<long long>(length);
            return length == 0 || sink.onData(data, length);
        };
        auto finished = [&]() -> bool {
            return isChunked ? chunked.done() : (contentLength >= 0 && received >= contentLength);
        };

        const std::size_t bodyStart = headerEnd + 4;
        if (!deliver(head.data() + bodyStart, head.size() - bodyStart))
            return JavaNetwork::HttpResult::InvalidResponse;
        std::vector<unsigned char>().swap(head);

        while (!finished())
        {
            if (isCancelled(cancel))
                return JavaNetwork::HttpResult::NoConnection;
            const int readBudget = stepTimeout(idleTimeoutMs);
            if (readBudget <= 0)
                return JavaNetwork::HttpResult::NoConnection;
            const int n = conn.recv(reinterpret_cast<char *>(buffer.get()), static_cast<int>(kIoBufBytes), readBudget);
            if (n == 0)
            {
                if (!isChunked && contentLength < 0)
                    return JavaNetwork::HttpResult::Ok;
                return JavaNetwork::HttpResult::NoConnection;
            }
            if (n < 0)
                return JavaNetwork::HttpResult::NoConnection;
            if (!deliver(buffer.get(), static_cast<std::size_t>(n)))
                return JavaNetwork::HttpResult::InvalidResponse;
        }
        return JavaNetwork::HttpResult::Ok;
    }

    return JavaNetwork::HttpResult::InvalidResponse;
}
} // namespace

JavaNetwork::HttpResult httpGetUrl(const TcpOps &ops,
                                   const std::string &url,
                                   std::vector<unsigned char> &outData,
                                   int *outStatusCode,
                                   std::size_t maxBytes,
                                   int timeoutMs)
{
    outData.clear();
    if (timeoutMs < 1000) timeoutMs = 1000;
    if (timeoutMs > 12000) timeoutMs = 12000;
    if (maxBytes == 0) maxBytes = 64 * 1024;

    MemorySink sink(outData, maxBytes);
    JavaNetwork::HttpResult res = executeStream(
        ops, "GET", url, {}, {}, sink, outStatusCode,
        timeoutMs, timeoutMs, timeoutMs, nullptr,
        "image/png,*/*", ConsoleTls::VerifyMode::Relaxed, nullptr, 0,
        true, false, nullptr);
    if (sink.tooLarge)
        res = JavaNetwork::HttpResult::TooLarge;
    if (res != JavaNetwork::HttpResult::Ok)
        std::vector<unsigned char>().swap(outData);
    return res;
}

JavaNetwork::HttpResult httpGetStream(const TcpOps &ops,
                                      const std::string &url,
                                      JavaNetwork::HttpStreamSink &sink,
                                      int *outStatusCode,
                                      const JavaNetwork::HttpStreamOptions &options)
{
    const int connectMs = std::max(2000, options.connectTimeoutMs);
    const int idleMs = std::max(2000, options.idleTimeoutMs);
    return executeStream(
        ops, "GET", url, {}, {}, sink, outStatusCode,
        connectMs, idleMs, 0, options.cancel,
        options.accept, ConsoleTls::VerifyMode::Relaxed, nullptr, 0,
        true, false, nullptr);
}

JavaNetwork::HttpResult httpGetToMemory(const TcpOps &ops,
                                        const std::string &url,
                                        std::vector<unsigned char> &out,
                                        std::size_t maxBytes,
                                        int *outStatusCode,
                                        const JavaNetwork::HttpStreamOptions &options)
{
    out.clear();
    MemorySink sink(out, maxBytes);
    JavaNetwork::HttpResult res = httpGetStream(ops, url, sink, outStatusCode, options);
    if (sink.tooLarge)
        res = JavaNetwork::HttpResult::TooLarge;
    if (res != JavaNetwork::HttpResult::Ok)
        std::vector<unsigned char>().swap(out);
    return res;
}

JavaNetwork::HttpResult httpRequest(const TcpOps &ops,
                                    const Request &request,
                                    Response &response)
{
    response = Response{};
    const std::size_t limit = request.maxResponseBytes > 0 ? request.maxResponseBytes : (256 * 1024);
    MemorySink sink(response.body, limit);
    const int connectMs = std::max(2000, request.connectTimeoutMs);
    const int idleMs = std::max(2000, request.idleTimeoutMs);
    JavaNetwork::HttpResult res = executeStream(
        ops,
        request.method.empty() ? "GET" : request.method,
        request.url,
        request.headers,
        request.body,
        sink,
        &response.statusCode,
        connectMs,
        idleMs,
        0,
        request.cancel,
        "*/*",
        request.verify,
        request.caPem,
        request.caPemLen,
        request.method == "GET",
        true,
        &response.errorDetail);
    if (sink.tooLarge)
        res = JavaNetwork::HttpResult::TooLarge;
    if (res != JavaNetwork::HttpResult::Ok)
        std::vector<unsigned char>().swap(response.body);
    return res;
}

#if !defined(PLATFORM_CONSOLE_TLS) || !PLATFORM_CONSOLE_TLS
bool platformAuthSupported()
{
    return false;
}

JavaNetwork::HttpResult platformAuthRequest(const Request &, Response &response)
{
    response = Response{};
    response.errorDetail = "tls disabled";
    return JavaNetwork::HttpResult::NoConnection;
}
#endif
} // namespace ConsoleHttp

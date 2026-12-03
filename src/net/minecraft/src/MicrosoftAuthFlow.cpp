// From erluza 7b484725: RFC 8628 Microsoft device-code login flow over StrictCa ConsoleHttp.
#include "MicrosoftAuthFlow.h"
#include "platform/PlatformConfig.h"

#if PLATFORM_PS2

#include "AuthJson.h"
#include "MicrosoftAccount.h"
#include "StringTranslate.h"
#include "platform/Log.h"
#include "platform/net/ConsoleAuthCaBundle.h"
#include "platform/net/ConsoleHttp.h"
#include "platform/net/ConsoleTls.h"
#include "ps2/system/Ps2ThreadPriority.h"

#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{
constexpr const char *kDeviceCodeUrl =
	"https://login.microsoftonline.com/consumers/oauth2/v2.0/devicecode";
constexpr const char *kTokenUrl =
	"https://login.microsoftonline.com/consumers/oauth2/v2.0/token";

PlatformMutex &retiredLock()
{
	static PlatformMutex mutex;
	return mutex;
}

std::vector<std::shared_ptr<MicrosoftAuthFlow>> &retiredFlows()
{
	static std::vector<std::shared_ptr<MicrosoftAuthFlow>> list;
	return list;
}

void reapRetiredLocked()
{
	auto &list = retiredFlows();
	for (std::size_t i = 0; i < list.size();)
	{
		if (list[i] == nullptr || list[i]->hasExited())
			list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
		else
			++i;
	}
}

bool isSpanishUi()
{
	StringTranslate *tr = StringTranslate::getInstance();
	return tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0;
}

std::string trText(const char *es, const char *en)
{
	return isSpanishUi() ? es : en;
}

std::string formBody(const std::vector<std::pair<std::string, std::string>> &fields)
{
	std::string body;
	bool first = true;
	for (const auto &field : fields)
	{
		if (!first)
			body += '&';
		first = false;
		body += MicrosoftAccounts::urlEncode(field.first) + '=' + MicrosoftAccounts::urlEncode(field.second);
	}
	return body;
}

bool postFormStrict(const std::string &url,
                    const std::string &body,
                    const std::atomic<bool> *cancel,
                    int &outStatus,
                    std::string &outBody)
{
	outStatus = -1;
	outBody.clear();

	ConsoleHttp::Request request;
	request.method = "POST";
	request.url = url;
	request.headers = {
		{"Content-Type", "application/x-www-form-urlencoded"},
		{"Accept", "application/json"}
	};
	request.body = body;
	request.maxResponseBytes = 128 * 1024;
	request.connectTimeoutMs = 15000;
	request.idleTimeoutMs = 20000;
	request.cancel = cancel;
	request.verify = ConsoleTls::VerifyMode::StrictCa;
	request.caPem = ConsoleAuthCaBundle::kPem;
	request.caPemLen = ConsoleAuthCaBundle::kPemLen;

	ConsoleHttp::Response response;
	if (ConsoleHttp::platformAuthRequest(request, response) != JavaNetwork::HttpResult::Ok)
		return false;
	outStatus = response.statusCode;
	outBody.assign(reinterpret_cast<const char *>(response.body.data()), response.body.size());
	return true;
}
} // namespace

MicrosoftAuthFlow::~MicrosoftAuthFlow()
{
	cancel();
	if (worker.joinable() && !worker.isCurrent())
		worker.join();
}

void MicrosoftAuthFlow::retire(std::shared_ptr<MicrosoftAuthFlow> flow)
{
	std::lock_guard<PlatformMutex> guard(retiredLock());
	reapRetiredLocked();
	if (flow == nullptr)
		return;
	flow->cancel();
	if (!flow->hasExited())
		retiredFlows().push_back(std::move(flow));
}

void MicrosoftAuthFlow::start()
{
	{
		std::lock_guard<PlatformMutex> guard(retiredLock());
		reapRetiredLocked();
	}
	// Run at Ps2ThreadPriority::kNetwork (92, below lwIP 88) so TLS handshakes never
	// starve lwIP or freeze the UI, with 64 KiB stack for Mbed TLS X.509 verification.
	if (!worker.start(&MicrosoftAuthFlow::threadEntry, this, 64 * 1024, Ps2ThreadPriority::kNetwork))
	{
		exited.store(true, std::memory_order_release);
		MC_LOG_ERROR("auth", "Could not create the Microsoft login worker thread\n");
	}
}

void MicrosoftAuthFlow::cancel()
{
	cancelled.store(true, std::memory_order_release);
}

bool MicrosoftAuthFlow::takeSnapshot(Snapshot &out)
{
	std::lock_guard<PlatformMutex> guard(lock);
	if (!snapshotFresh)
		return false;
	out = snapshot;
	snapshotFresh = false;
	return true;
}

void *MicrosoftAuthFlow::threadEntry(void *argument)
{
	auto *self = static_cast<MicrosoftAuthFlow *>(argument);
	self->run();
	self->exited.store(true, std::memory_order_release);
	return nullptr;
}

void MicrosoftAuthFlow::publish(const Snapshot &next)
{
	std::lock_guard<PlatformMutex> guard(lock);
	snapshot = next;
	snapshotFresh = true;
}

bool MicrosoftAuthFlow::waitCancellable(int_t seconds)
{
	for (int_t waited = 0; waited < seconds * 4; waited++)
	{
		if (cancelled.load(std::memory_order_acquire))
			return false;
		std::this_thread::sleep_for(std::chrono::milliseconds(250));
	}
	return !cancelled.load(std::memory_order_acquire);
}

void MicrosoftAuthFlow::run()
{
	struct TlsCleanup
	{
		~TlsCleanup() { ConsoleTls::shutdown(); }
	} cleanup;

	Snapshot snap;
	publish(snap);

	const auto fail = [this, &snap](const std::string &reason)
	{
		snap.state = State::Failed;
		snap.error = reason;
		snap.finished = true;
		publish(snap);
	};

	const std::string clientId = MicrosoftAccounts::clientId();
	if (clientId.empty())
	{
		fail(trText("Esta compilaci\xC3\xB3n no tiene configurado un ID de aplicaci\xC3\xB3n Microsoft.",
		            "This build was configured without a Microsoft application ID."));
		return;
	}

	// 1. Request RFC 8628 device code.
	int status = -1;
	std::string respBody;
	if (!postFormStrict(kDeviceCodeUrl,
	                    formBody({{"client_id", clientId},
	                              {"scope", "XboxLive.SignIn XboxLive.offline_access"}}),
	                    &cancelled, status, respBody))
	{
		if (cancelled.load(std::memory_order_acquire))
			return;
		fail(trText("No se pudo conectar con Microsoft (revisa cable de red y DNS).",
		            "Microsoft's login service could not be reached (check network and DNS)."));
		return;
	}

	AuthJson::Value device;
	if (!AuthJson::parse(respBody, device))
	{
		fail(trText("Microsoft envi\xC3\xB3 una respuesta ilegible.",
		            "Microsoft's login service sent an unreadable answer."));
		return;
	}

	const AuthJson::Value *deviceCodeMember = device.member("device_code");
	const AuthJson::Value *userCodeMember = device.member("user_code");
	const AuthJson::Value *uriMember = device.member("verification_uri");
	if (deviceCodeMember == nullptr || userCodeMember == nullptr || uriMember == nullptr ||
	    deviceCodeMember->textOr("").empty() || userCodeMember->textOr("").empty() ||
	    uriMember->textOr("").empty())
	{
		const AuthJson::Value *error = device.member("error");
		fail(error != nullptr
		         ? error->textOr(trText("Microsoft rechaz\xC3\xB3 iniciar sesi\xC3\xB3n.",
		                                "Microsoft refused to start sign-in."))
		         : trText("Microsoft envi\xC3\xB3 una respuesta incompleta.",
		                  "Microsoft's login service sent an incomplete answer."));
		return;
	}

	long long expiresInSeconds = 900;
	if (const AuthJson::Value *expires = device.member("expires_in"))
		expires->numberAsInteger(expiresInSeconds);
	int_t intervalSeconds = 5;
	if (const AuthJson::Value *interval = device.member("interval"))
	{
		long long value = 5;
		if (interval->numberAsInteger(value) && value > 0)
			intervalSeconds = static_cast<int_t>(value);
	}

	snap.state = State::WaitingForUser;
	snap.userCode = userCodeMember->textOr("");
	snap.verificationUrl = uriMember->textOr("");
	publish(snap);

	// 2. Poll token endpoint until the user approves on another device or the code expires.
	const std::string deviceCode = deviceCodeMember->textOr("");
	const auto deadline = std::chrono::steady_clock::now() +
	                      std::chrono::seconds(expiresInSeconds > 0 ? expiresInSeconds : 900);
	std::string msaAccessToken;
	std::string msaRefreshToken;

	for (;;)
	{
		if (cancelled.load(std::memory_order_acquire))
			return;
		if (std::chrono::steady_clock::now() >= deadline)
		{
			fail(trText("El c\xC3\xB3" "digo caduc\xC3\xB3 antes de completar el inicio de sesi\xC3\xB3n.",
			            "The sign-in code expired before login finished."));
			return;
		}

		if (!waitCancellable(intervalSeconds))
			return;

		const std::string pollBody = formBody({
			{"client_id", clientId},
			{"grant_type", "urn:ietf:params:oauth:grant-type:device_code"},
			{"device_code", deviceCode}
		});
		if (!postFormStrict(kTokenUrl, pollBody, &cancelled, status, respBody))
		{
			if (cancelled.load(std::memory_order_acquire))
				return;
			continue;
		}

		AuthJson::Value token;
		if (!AuthJson::parse(respBody, token))
		{
			fail(trText("Microsoft envi\xC3\xB3 una respuesta ilegible.",
			            "Microsoft's login service sent an unreadable answer."));
			return;
		}
		if (const AuthJson::Value *error = token.member("error"))
		{
			const std::string code = error->textOr("");
			if (code == "authorization_pending")
				continue;
			if (code == "slow_down")
			{
				intervalSeconds += 5;
				continue;
			}
			if (code == "expired_token")
			{
				fail(trText("El c\xC3\xB3" "digo caduc\xC3\xB3 antes de completar el inicio de sesi\xC3\xB3n.",
				            "The sign-in code expired before login finished."));
				return;
			}
			const AuthJson::Value *description = token.member("error_description");
			fail(description != nullptr ? description->textOr(code) : code);
			return;
		}

		const AuthJson::Value *accessTokenMember = token.member("access_token");
		if (accessTokenMember == nullptr || accessTokenMember->textOr("").empty())
		{
			fail(trText("Microsoft envi\xC3\xB3 una respuesta incompleta.",
			            "Microsoft's login service sent an incomplete answer."));
			return;
		}
		msaAccessToken = accessTokenMember->textOr("");
		if (const AuthJson::Value *refresh = token.member("refresh_token"))
			msaRefreshToken = refresh->textOr("");
		break;
	}

	// 3. Exchange MSA token -> Xbox Live -> XSTS -> Minecraft profile.
	snap.state = State::ExchangingTokens;
	publish(snap);

	MicrosoftAccount account;
	account.clientId = clientId;
	if (!MicrosoftAccounts::exchangeMsaAccessToken(msaAccessToken, clientId, account, snap.error, &cancelled))
	{
		if (cancelled.load(std::memory_order_acquire))
			return;
		fail(snap.error);
		return;
	}
	account.msaRefreshToken = msaRefreshToken;
	MicrosoftAccounts::save(account);

	snap.state = State::Done;
	snap.finished = true;
	publish(snap);
}

#endif // PLATFORM_PS2

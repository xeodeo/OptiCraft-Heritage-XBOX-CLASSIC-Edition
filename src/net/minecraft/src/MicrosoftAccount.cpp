// From erluza 7b484725: Microsoft -> Xbox Live -> XSTS -> Minecraft Services chain,
// persistent gzipped-NBT account storage, automatic refresh, and Mojang sessionserver join.
#include "MicrosoftAccount.h"
#include "platform/PlatformConfig.h"

#if PLATFORM_PS2

#include "AuthJson.h"
#include "CompressedStreamTools.h"
#include "NBTTagCompound.h"
#include "StringTranslate.h"
#include "platform/Log.h"
#include "platform/Mutex.h"
#include "platform/Storage.h"
#include "platform/net/ConsoleAuthCaBundle.h"
#include "platform/net/ConsoleHttp.h"
#include "platform/net/ConsoleTls.h"
#include "ps2/storage/assets/Ps2Assets.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <memory>
#include <mutex>
#include <set>
#include <utility>
#include <vector>

#ifndef OPTICRAFT_MSA_CLIENT_ID
#define OPTICRAFT_MSA_CLIENT_ID ""
#endif

namespace
{
constexpr const char *kTokenUrl = "https://login.microsoftonline.com/consumers/oauth2/v2.0/token";
constexpr const char *kXboxUserUrl = "https://user.auth.xboxlive.com/user/authenticate";
constexpr const char *kXstsUrl = "https://xsts.auth.xboxlive.com/xsts/authorize";
constexpr const char *kMinecraftLoginUrl = "https://api.minecraftservices.com/authentication/login_with_xbox";
constexpr const char *kEntitlementsUrl = "https://api.minecraftservices.com/entitlements/mcstore";
constexpr const char *kProfileUrl = "https://api.minecraftservices.com/minecraft/profile";
constexpr const char *kSessionJoinUrl = "https://sessionserver.mojang.com/session/minecraft/join";

// Refresh 5 minutes before announced expiry so in-flight joins stay valid.
constexpr long_t kTokenSkewMs = 300000;

PlatformMutex &accountLock()
{
	static PlatformMutex mutex;
	return mutex;
}

MicrosoftAccount gAccount;
bool gLoaded = false;
std::atomic_bool gTokenFreshThisBoot{false};
std::set<std::string> gOnlineModeHosts;

bool isCancelled(const std::atomic<bool> *cancel)
{
	return cancel != nullptr && cancel->load(std::memory_order_acquire);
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

long_t nowMs()
{
	return static_cast<long_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::system_clock::now().time_since_epoch()).count());
}

std::string normalizeHostKey(const std::string &host, int port)
{
	std::string key;
	key.reserve(host.size() + 8);
	for (char c : host)
		key.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
	key.push_back(':');
	key += std::to_string(port);
	return key;
}

bool isNonPersistentDir(const std::string &dir)
{
	if (dir.empty())
		return true;
	std::string lower;
	lower.reserve(std::min<std::size_t>(dir.size(), 16));
	for (std::size_t i = 0; i < dir.size() && i < 16; ++i)
		lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(dir[i]))));
	return lower.rfind("cdrom0:", 0) == 0 ||
	       lower.rfind("cdfs:", 0) == 0 ||
	       lower.rfind("host:", 0) == 0;
}

std::string accountPath()
{
	const std::string dir = MicrosoftAccounts::storageDirectory();
	if (dir.empty())
		return std::string();
	return PlatformStorage::join(dir, "accounts.nbt");
}

void loadFromDiskLocked()
{
	gLoaded = true;
	gAccount = MicrosoftAccount();
	const std::string path = accountPath();
	if (path.empty() || !PlatformStorage::exists(path))
		return;
	try
	{
		std::vector<unsigned char> bytes;
		if (!PlatformStorage::readFile(path, bytes) || bytes.empty())
			return;
		std::vector<char> compressed(bytes.begin(), bytes.end());
		std::unique_ptr<NBTTagCompound> root(CompressedStreamTools::decompress(compressed));
		if (root == nullptr)
			return;
		gAccount.username = root->getString("username");
		gAccount.uuid = root->getString("uuid");
		gAccount.msaRefreshToken = root->getString("msaRefreshToken");
		gAccount.mcAccessToken = root->getString("mcAccessToken");
		gAccount.clientId = root->getString("clientId");
		gAccount.mcTokenExpiresMs = root->getLong("mcTokenExpiresMs");
	}
	catch (const std::exception &exception)
	{
		MC_LOG_WARN("auth", "Unable to read accounts.nbt: %s\n", exception.what());
		gAccount = MicrosoftAccount();
	}
}

using Headers = std::vector<std::pair<std::string, std::string>>;

bool performAuthHttps(const std::string &method,
                      const std::string &url,
                      const Headers &headers,
                      const std::string &body,
                      int &outStatus,
                      std::string &outBody,
                      const std::atomic<bool> *cancel)
{
	outStatus = -1;
	outBody.clear();
	if (isCancelled(cancel))
		return false;

	ConsoleHttp::Request request;
	request.method = method;
	request.url = url;
	request.headers = headers;
	request.body = body;
	request.maxResponseBytes = 256 * 1024;
	request.connectTimeoutMs = 15000;
	request.idleTimeoutMs = 20000;
	request.cancel = cancel;
	request.verify = ConsoleTls::VerifyMode::StrictCa;
	request.caPem = ConsoleAuthCaBundle::kPem;
	request.caPemLen = ConsoleAuthCaBundle::kPemLen;

	ConsoleHttp::Response response;
	const JavaNetwork::HttpResult res = ConsoleHttp::platformAuthRequest(request, response);
	if (res != JavaNetwork::HttpResult::Ok)
	{
		MC_LOG_WARN("auth", "HTTPS %s failed (res=%d detail=%s)\n",
		            method.c_str(), static_cast<int>(res), response.errorDetail.c_str());
		return false;
	}
	outStatus = response.statusCode;
	outBody.assign(reinterpret_cast<const char *>(response.body.data()), response.body.size());
	return true;
}

std::string formBody(const Headers &fields)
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

std::string describeXstsError(long long xerr)
{
	switch (xerr)
	{
	case 2148916233LL:
		return trText("Esta cuenta Microsoft no tiene perfil de Xbox. Abre Minecraft una vez en minecraft.net.",
		              "This Microsoft account has no Xbox profile. Start Minecraft once at minecraft.net first.");
	case 2148916235LL:
		return trText("Xbox Live no est\xC3\xA1 disponible en el pa\xC3\xADs de esta cuenta.",
		              "Xbox Live is not available in this account's country.");
	case 2148916236LL:
		return trText("Esta cuenta debe confirmar su edad primero en login.live.com.",
		              "This account must confirm its age at login.live.com first.");
	case 2148916237LL:
		return trText("Esta cuenta alcanz\xC3\xB3 su l\xC3\xADmite de tiempo de juego.",
		              "This account reached its playtime limit and cannot sign in.");
	case 2148916238LL:
		return trText("Cuenta infantil sin grupo familiar configurado en account.microsoft.com.",
		              "This is a child account without a family setup at account.microsoft.com.");
	case 2148916227LL:
		return trText("Esta cuenta fue suspendida por Xbox.",
		              "This account was banned by Xbox and cannot sign in.");
	case 2148916229LL:
		return trText("Esta cuenta requiere permiso familiar para jugar en l\xC3\xADnea.",
		              "This family-restricted account needs guardian permission for online play.");
	case 2148916234LL:
		return trText("Esta cuenta debe aceptar los t\xC3\xA9rminos de Xbox primero.",
		              "This account must accept the Xbox terms of use first.");
	default:
		return trText("Microsoft rechaz\xC3\xB3 la autorizaci\xC3\xB3n (error Xbox ",
		              "Microsoft refused authorization (Xbox error ") + std::to_string(xerr) + ")";
	}
}

bool refreshWithStoredToken(const MicrosoftAccount &current,
                            MicrosoftAccount &outRefreshed,
                            std::string &outError,
                            const std::atomic<bool> *cancel)
{
	if (isCancelled(cancel))
	{
		outError = trText("Operaci\xC3\xB3n cancelada.", "Operation cancelled.");
		return false;
	}
	if (current.msaRefreshToken.empty())
	{
		outError = trText("La sesi\xC3\xB3n guardada caduc\xC3\xB3; inicia sesi\xC3\xB3n de nuevo.",
		                  "The saved login expired; sign in again.");
		return false;
	}
	const std::string usedClientId = !current.clientId.empty() ? current.clientId : MicrosoftAccounts::clientId();
	if (usedClientId.empty())
	{
		outError = trText("Falta el ID de cliente Microsoft en esta compilaci\xC3\xB3n.",
		                  "Missing Microsoft client ID in this build.");
		return false;
	}

	int status = -1;
	std::string respBody;
	AuthJson::Value parsed;
	const Headers formHeaders = {
		{"Content-Type", "application/x-www-form-urlencoded"},
		{"Accept", "application/json"}
	};
	const std::string body = formBody({
		{"client_id", usedClientId},
		{"grant_type", "refresh_token"},
		{"refresh_token", current.msaRefreshToken},
		{"scope", "XboxLive.SignIn XboxLive.offline_access"}
	});
	if (!performAuthHttps("POST", kTokenUrl, formHeaders, body, status, respBody, cancel) ||
	    status < 200 || status >= 300 ||
	    !AuthJson::parse(respBody, parsed) ||
	    parsed.member("access_token") == nullptr)
	{
		MC_LOG_WARN("auth", "MSA token refresh failed (http=%d)\n", status);
		outError = trText("No se pudo renovar la sesi\xC3\xB3n; inicia sesi\xC3\xB3n de nuevo.",
		                  "The saved login could not be refreshed; sign in again.");
		return false;
	}

	const std::string msaAccessToken = parsed.member("access_token")->textOr("");
	std::string msaRefreshToken = current.msaRefreshToken;
	if (const AuthJson::Value *refresh = parsed.member("refresh_token"))
		msaRefreshToken = refresh->textOr(msaRefreshToken);

	outRefreshed = current;
	if (!MicrosoftAccounts::exchangeMsaAccessToken(msaAccessToken, usedClientId, outRefreshed, outError, cancel))
		return false;
	outRefreshed.msaRefreshToken = msaRefreshToken;
	return true;
}

// POST https://sessionserver.mojang.com/session/minecraft/join
// Expects JSON: {"accessToken":"...","selectedProfile":"<undashed-uuid>","serverId":"<signed-sha1-hex>"}
// Returns HTTP 204 No Content on success.
int postSessionJoin(const MicrosoftAccount &acc,
                    const std::string &serverId,
                    std::string &outError,
                    const std::atomic<bool> *cancel)
{
	if (isCancelled(cancel))
	{
		outError = trText("Conexi\xC3\xB3n cancelada.", "Connection cancelled.");
		return -1;
	}
	const std::string body = std::string("{\"accessToken\":\"") + AuthJson::escape(acc.mcAccessToken) +
	                         "\",\"selectedProfile\":\"" + AuthJson::escape(acc.uuid) +
	                         "\",\"serverId\":\"" + AuthJson::escape(serverId) + "\"}";
	int status = -1;
	std::string respBody;
	if (!performAuthHttps("POST", kSessionJoinUrl,
	                      {{"Content-Type", "application/json"}, {"Accept", "application/json"}},
	                      body, status, respBody, cancel))
	{
		outError = trText("No se pudo conectar con el servidor de sesiones de Mojang.",
		                  "Minecraft's session server could not be reached.");
		return -1;
	}
	if (status >= 200 && status < 300)
		return status;
	MC_LOG_WARN("auth", "sessionserver join rejected (http=%d)\n", status);
	outError = trText("El servidor de sesiones de Mojang rechaz\xC3\xB3 la cuenta (HTTP ",
	                  "Minecraft's session server rejected this account (HTTP ") +
	           std::to_string(status) + ")";
	return status;
}
} // namespace

namespace MicrosoftAccounts
{
std::string urlEncode(const std::string &text)
{
	static const char hex[] = "0123456789ABCDEF";
	std::string out;
	out.reserve(text.size() + 16);
	for (unsigned char c : text)
	{
		const bool unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
		                        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
		if (unreserved)
		{
			out.push_back(static_cast<char>(c));
		}
		else
		{
			out.push_back('%');
			out.push_back(hex[c >> 4]);
			out.push_back(hex[c & 0x0F]);
		}
	}
	return out;
}

const std::string &clientId()
{
	static const std::string id = OPTICRAFT_MSA_CLIENT_ID;
	return id;
}

bool loginSupported()
{
	return ConsoleHttp::platformAuthSupported() && !clientId().empty();
}

std::string storageDirectory()
{
	// Store tokens on the USB/install directory, NEVER on the PS2 Memory Card.
	const std::string dir = Ps2Assets::installDir();
	if (!dir.empty())
		return dir;
	return "mass:/MCBETA";
}

bool isTokenFreshThisBoot()
{
	return gTokenFreshThisBoot.load(std::memory_order_acquire);
}

bool isKnownOnlineModeHost(const std::string &host, int port)
{
	std::lock_guard<PlatformMutex> guard(accountLock());
	return gOnlineModeHosts.find(normalizeHostKey(host, port)) != gOnlineModeHosts.end();
}

void markOnlineModeHost(const std::string &host, int port)
{
	std::lock_guard<PlatformMutex> guard(accountLock());
	gOnlineModeHosts.insert(normalizeHostKey(host, port));
}

bool hasAccount()
{
	std::lock_guard<PlatformMutex> guard(accountLock());
	if (!gLoaded)
		loadFromDiskLocked();
	return !gAccount.username.empty() && !gAccount.uuid.empty();
}

MicrosoftAccount account()
{
	std::lock_guard<PlatformMutex> guard(accountLock());
	if (!gLoaded)
		loadFromDiskLocked();
	return gAccount;
}

void save(const MicrosoftAccount &updated)
{
	{
		std::lock_guard<PlatformMutex> guard(accountLock());
		gLoaded = true;
		gAccount = updated;
	}
	gTokenFreshThisBoot.store(true, std::memory_order_release);

	const std::string dir = storageDirectory();
	if (isNonPersistentDir(dir))
	{
		MC_LOG_WARN("auth", "accounts.nbt skipped: storage directory unavailable or non-persistent\n");
		return;
	}
	const std::string path = PlatformStorage::join(dir, "accounts.nbt");
	try
	{
		PlatformStorage::mkdirs(dir);
		std::unique_ptr<NBTTagCompound> root(new NBTTagCompound());
		root->setString("username", updated.username);
		root->setString("uuid", updated.uuid);
		root->setString("msaRefreshToken", updated.msaRefreshToken);
		root->setString("mcAccessToken", updated.mcAccessToken);
		root->setString("clientId", updated.clientId);
		root->setLong("mcTokenExpiresMs", updated.mcTokenExpiresMs);
		const std::vector<char> bytes = CompressedStreamTools::compress(root.get());
		const std::vector<unsigned char> outBytes(bytes.begin(), bytes.end());
		if (!PlatformStorage::writeFile(path, outBytes.data(), outBytes.size()))
			MC_LOG_WARN("auth", "accounts.nbt could not be written\n");
	}
	catch (const std::exception &exception)
	{
		MC_LOG_WARN("auth", "accounts.nbt could not be written: %s\n", exception.what());
	}
}

void clear()
{
	{
		std::lock_guard<PlatformMutex> guard(accountLock());
		gLoaded = true;
		gAccount = MicrosoftAccount();
	}
	gTokenFreshThisBoot.store(false, std::memory_order_release);
	const std::string dir = storageDirectory();
	if (isNonPersistentDir(dir))
		return;
	const std::string path = PlatformStorage::join(dir, "accounts.nbt");
	if (!path.empty() && PlatformStorage::exists(path))
		PlatformStorage::removeFile(path);
}

bool exchangeMsaAccessToken(const std::string &msaAccessToken,
                            const std::string &usedClientId,
                            MicrosoftAccount &outAccount,
                            std::string &outError,
                            const std::atomic<bool> *cancel)
{
	outError.clear();
	const Headers jsonHeaders = {
		{"Content-Type", "application/json"},
		{"Accept", "application/json"},
		{"x-xbl-contract-version", "1"}
	};

	int status = -1;
	std::string respBody;
	AuthJson::Value parsed;

	// 1. Xbox Live user token
	const std::string xblBody =
		std::string("{\"Properties\":{\"AuthMethod\":\"RPS\","
		            "\"SiteName\":\"user.auth.xboxlive.com\","
		            "\"RpsTicket\":\"d=") +
		AuthJson::escape(msaAccessToken) +
		"\"},\"RelyingParty\":\"http://auth.xboxlive.com\",\"TokenType\":\"JWT\"}";
	if (!performAuthHttps("POST", kXboxUserUrl, jsonHeaders, xblBody, status, respBody, cancel) ||
	    status < 200 || status >= 300 ||
	    !AuthJson::parse(respBody, parsed) || parsed.member("Token") == nullptr)
	{
		MC_LOG_WARN("auth", "Xbox Live authenticate failed (http=%d)\n", status);
		outError = trText("No se pudo iniciar sesi\xC3\xB3n en Xbox Live.",
		                  "Xbox Live could not be reached for sign-in.");
		return false;
	}
	const std::string userToken = parsed.member("Token")->textOr("");
	std::string uhs;
	if (const AuthJson::Value *claims = parsed.member("DisplayClaims");
	    claims != nullptr && claims->member("xui") != nullptr && !claims->member("xui")->array.empty())
	{
		if (const AuthJson::Value *uhsMember = claims->member("xui")->array.front().member("uhs"))
			uhs = uhsMember->textOr("");
	}
	if (userToken.empty() || uhs.empty())
	{
		outError = trText("Respuesta inv\xC3\xA1lida de Xbox Live.",
		                  "Xbox Live sign-in sent an unusable answer.");
		return false;
	}

	// 2. XSTS authorization for Minecraft services
	const std::string xstsBody =
		std::string("{\"Properties\":{\"SandboxId\":\"RETAIL\",\"UserTokens\":[\"") +
		AuthJson::escape(userToken) +
		"\"]},\"RelyingParty\":\"rp://api.minecraftservices.com/\",\"TokenType\":\"JWT\"}";
	if (!performAuthHttps("POST", kXstsUrl, jsonHeaders, xstsBody, status, respBody, cancel))
	{
		outError = trText("No se pudo contactar con el servicio de autorizaci\xC3\xB3n de Microsoft.",
		                  "Microsoft's authorization service could not be reached.");
		return false;
	}
	if (status == 401)
	{
		if (AuthJson::parse(respBody, parsed) && parsed.member("XErr") != nullptr)
		{
			long long xerr = 0;
			parsed.member("XErr")->numberAsInteger(xerr);
			outError = describeXstsError(xerr);
		}
		else
		{
			outError = trText("Microsoft rechaz\xC3\xB3 autorizar esta cuenta para Minecraft.",
			                  "Microsoft refused to authorize this account for Minecraft.");
		}
		return false;
	}
	if (status < 200 || status >= 300 || !AuthJson::parse(respBody, parsed) || parsed.member("Token") == nullptr)
	{
		MC_LOG_WARN("auth", "XSTS authorize failed (http=%d)\n", status);
		outError = trText("Respuesta inv\xC3\xA1lida de autorizaci\xC3\xB3n Microsoft.",
		                  "Microsoft's authorization service sent an unusable answer.");
		return false;
	}
	const std::string xstsToken = parsed.member("Token")->textOr("");
	std::string xstsUhs;
	if (const AuthJson::Value *xstsClaims = parsed.member("DisplayClaims");
	    xstsClaims != nullptr && xstsClaims->member("xui") != nullptr &&
	    !xstsClaims->member("xui")->array.empty())
	{
		if (const AuthJson::Value *uhsMember = xstsClaims->member("xui")->array.front().member("uhs"))
			xstsUhs = uhsMember->textOr("");
	}
	if (xstsToken.empty() || xstsUhs.empty() || xstsUhs != uhs)
	{
		outError = trText("Respuesta inv\xC3\xA1lida de autorizaci\xC3\xB3n Microsoft.",
		                  "Microsoft's authorization service sent an unusable answer.");
		return false;
	}

	// 3. Minecraft Services login_with_xbox
	const std::string mcLoginBody =
		std::string("{\"identityToken\":\"XBL3.0 x=") + AuthJson::escape(uhs) +
		";" + AuthJson::escape(xstsToken) + "\"}";
	if (!performAuthHttps("POST", kMinecraftLoginUrl,
	                      {{"Content-Type", "application/json"}, {"Accept", "application/json"}},
	                      mcLoginBody, status, respBody, cancel) ||
	    status < 200 || status >= 300 ||
	    !AuthJson::parse(respBody, parsed) || parsed.member("access_token") == nullptr)
	{
		MC_LOG_WARN("auth", "Minecraft login_with_xbox failed (http=%d)\n", status);
		outError = trText("No se pudo iniciar sesi\xC3\xB3n en los servicios de Minecraft.",
		                  "Minecraft's login service could not be reached.");
		return false;
	}
	const std::string mcAccessToken = parsed.member("access_token")->textOr("");
	long long expiresInSeconds = 86400;
	if (const AuthJson::Value *expires = parsed.member("expires_in"))
		expires->numberAsInteger(expiresInSeconds);

	// 4. Verify Java Edition entitlement
	const Headers bearerHeaders = {
		{"Accept", "application/json"},
		{"Authorization", "Bearer " + mcAccessToken}
	};
	if (!performAuthHttps("GET", kEntitlementsUrl, bearerHeaders, "", status, respBody, cancel) ||
	    status < 200 || status >= 300 ||
	    !AuthJson::parse(respBody, parsed) || parsed.member("items") == nullptr)
	{
		MC_LOG_WARN("auth", "Minecraft entitlements failed (http=%d)\n", status);
		outError = trText("No se pudo verificar la licencia de Minecraft.",
		                  "Minecraft's entitlement service could not be reached.");
		return false;
	}
	bool ownsGame = false;
	for (const AuthJson::Value &item : parsed.member("items")->array)
	{
		const AuthJson::Value *name = item.member("name");
		if (name != nullptr &&
		    (name->textOr("") == "product_minecraft" || name->textOr("") == "game_minecraft"))
		{
			ownsGame = true;
			break;
		}
	}
	if (!ownsGame)
	{
		outError = trText("Esta cuenta Microsoft no posee Minecraft: Java Edition.",
		                  "This Microsoft account does not own Minecraft: Java Edition.");
		return false;
	}

	// 5. Fetch profile name + UUID
	if (!performAuthHttps("GET", kProfileUrl, bearerHeaders, "", status, respBody, cancel) ||
	    status < 200 || status >= 300 ||
	    !AuthJson::parse(respBody, parsed) ||
	    parsed.member("name") == nullptr || parsed.member("id") == nullptr)
	{
		MC_LOG_WARN("auth", "Minecraft profile failed (http=%d)\n", status);
		outError = trText("No se pudo leer el perfil de Minecraft de esta cuenta.",
		                  "The account's Minecraft profile could not be read.");
		return false;
	}
	outAccount.username = parsed.member("name")->textOr("");
	outAccount.uuid = parsed.member("id")->textOr("");
	outAccount.uuid.erase(std::remove(outAccount.uuid.begin(), outAccount.uuid.end(), '-'),
	                      outAccount.uuid.end());
	outAccount.mcAccessToken = mcAccessToken;
	outAccount.clientId = usedClientId;
	outAccount.mcTokenExpiresMs = nowMs() + static_cast<long_t>(expiresInSeconds) * 1000L - kTokenSkewMs;
	if (outAccount.username.empty() || outAccount.uuid.empty())
	{
		outError = trText("El perfil de Minecraft est\xC3\xA1 incompleto.",
		                  "The account's Minecraft profile is incomplete.");
		return false;
	}
	MC_LOG_INFO("auth", "Microsoft account verified successfully\n");
	return true;
}

bool ensureFreshToken(std::string &outError,
                      const std::atomic<bool> *cancel,
                      bool forceVerifyThisBoot)
{
	outError.clear();
	struct TlsCleanup
	{
		~TlsCleanup() { ConsoleTls::shutdown(); }
	} cleanup;

	MicrosoftAccount snapshot;
	{
		std::lock_guard<PlatformMutex> guard(accountLock());
		if (!gLoaded)
			loadFromDiskLocked();
		if (gAccount.username.empty() || gAccount.uuid.empty())
		{
			outError = trText("No hay sesi\xC3\xB3n iniciada.", "Not signed in.");
			return false;
		}
		const bool mustRefreshForRtc = forceVerifyThisBoot && !gTokenFreshThisBoot.load(std::memory_order_acquire);
		if (!mustRefreshForRtc && !gAccount.mcAccessToken.empty() && nowMs() < gAccount.mcTokenExpiresMs)
			return true;
		snapshot = gAccount;
	}

	if (!ConsoleHttp::platformAuthSupported())
	{
		outError = trText("TLS no est\xC3\xA1 disponible en esta compilaci\xC3\xB3n.",
		                  "TLS is not available in this build.");
		return false;
	}

	MicrosoftAccount refreshed;
	if (!refreshWithStoredToken(snapshot, refreshed, outError, cancel))
		return false;
	save(refreshed);
	return true;
}

bool joinServer(const std::string &serverId,
                std::string &outError,
                const std::atomic<bool> *cancel)
{
	outError.clear();
	struct TlsCleanup
	{
		~TlsCleanup() { ConsoleTls::shutdown(); }
	} cleanup;

	if (!ensureFreshToken(outError, cancel, false))
		return false;

	const MicrosoftAccount snapshot = account();
	const int status = postSessionJoin(snapshot, serverId, outError, cancel);
	if (status >= 200 && status < 300)
	{
		gTokenFreshThisBoot.store(true, std::memory_order_release);
		return true;
	}

	// Fallback if token expired mid-session: retry once after refresh (respecting cancel).
	if ((status == 401 || status == 403) && !isCancelled(cancel) && !snapshot.msaRefreshToken.empty())
	{
		MC_LOG_INFO("auth", "sessionserver returned %d; refreshing Microsoft token and retrying join\n", status);
		MicrosoftAccount refreshed;
		std::string refreshErr;
		if (refreshWithStoredToken(snapshot, refreshed, refreshErr, cancel))
		{
			save(refreshed);
			outError.clear();
			const int retryStatus = postSessionJoin(refreshed, serverId, outError, cancel);
			return retryStatus >= 200 && retryStatus < 300;
		}
		outError = refreshErr;
	}
	return false;
}
} // namespace MicrosoftAccounts

#else // !PLATFORM_PS2

// Offline stubs for platforms without Microsoft OAuth sign-in compiled in (e.g. Xbox):
// keeps erluza's multi-version protocol adapters linking cleanly; offline servers work
// normally and online-mode servers report an explicit sign-in error.
namespace MicrosoftAccounts
{
bool loginSupported() { return false; }
bool hasAccount() { return false; }
MicrosoftAccount account() { return MicrosoftAccount(); }
bool ensureFreshToken(std::string &outError, const std::atomic<bool> *, bool)
{
	outError = "Microsoft account login is not supported on this platform";
	return false;
}
bool joinServer(const std::string &, std::string &outError, const std::atomic<bool> *)
{
	outError = "Microsoft account login is not supported on this platform";
	return false;
}
} // namespace MicrosoftAccounts

#endif // PLATFORM_PS2

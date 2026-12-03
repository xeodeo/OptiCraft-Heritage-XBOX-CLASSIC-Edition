#pragma once

#include "java/Type.h"

#include <atomic>
#include <string>

class Session;

// From erluza 7b484725: signed-in Microsoft/Mojang account storage, token refresh,
// and Mojang sessionserver join over StrictCa ConsoleHttp.
//
// Persistence:
//   - Original Xbox: <Minecraft::getMinecraftDir()>/accounts.nbt (T:/.minecraft -> E:/UDATA)
//   - PlayStation 2: <Ps2Assets::installDir()>/accounts.nbt (USB/installDir, NEVER mc0:)
//   - Other platforms: <Minecraft::getMinecraftDir()>/accounts.nbt
struct MicrosoftAccount
{
	std::string username;       // Minecraft profile name
	std::string uuid;           // profile id, undashed 32-char hex
	std::string msaRefreshToken;
	std::string mcAccessToken;
	std::string clientId;
	long_t mcTokenExpiresMs = 0;
};

namespace MicrosoftAccounts
{
	const std::string &clientId();
	bool loginSupported();

	bool hasAccount();
	const MicrosoftAccount &account();

	// Directory where accounts.nbt is stored (USB/installDir on PS2, UDATA on Xbox).
	std::string storageDirectory();

	// Overwrites session->username when a Microsoft account is stored.
	// Does nothing when no Microsoft account is signed in (offline mode stays untouched).
	void applyToSession(Session *session);

	void save(const MicrosoftAccount &updated);
	void clear();

	// Runs Xbox Live -> XSTS -> Minecraft Services -> entitlements -> profile.
	bool exchangeMsaAccessToken(const std::string &msaAccessToken,
	                            const std::string &usedClientId,
	                            MicrosoftAccount &outAccount,
	                            std::string &outError,
	                            const std::atomic<bool> *cancel = nullptr);

	// Ensures mcAccessToken is usable, refreshing via msaRefreshToken if stale.
	bool ensureFreshToken(std::string &outError, const std::atomic<bool> *cancel = nullptr);

	// Registers the signed SHA-1 server hash with sessionserver.mojang.com (HTTPS StrictCa).
	// Automatically retries once after a forced token refresh if Mojang rejects a stale token
	// (important on consoles whose RTC battery reset). Calls ConsoleTls::shutdown() before returning.
	bool joinServer(const std::string &serverId, std::string &outError);

	// URL-encodes an application/x-www-form-urlencoded component.
	std::string urlEncode(const std::string &text);
}

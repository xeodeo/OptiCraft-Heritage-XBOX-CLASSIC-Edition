#pragma once

#include "java/Type.h"

#include <atomic>
#include <string>

class Session;

// From erluza 7b484725: signed-in Microsoft/Mojang account storage, token refresh,
// and Mojang sessionserver join over StrictCa ConsoleHttp (PS2-only in this build).
//
// Persistence on PS2: <Ps2Assets::installDir()>/accounts.nbt (USB/installDir, NEVER mc0:/host:/cdrom0:/cdfs:).
struct MicrosoftAccount
{
	std::string username;        // Minecraft profile name
	std::string uuid;            // profile id, undashed 32-char hex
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
	// Returns a thread-safe copy of the stored account.
	MicrosoftAccount account();

	// Directory where accounts.nbt is stored (USB/installDir on PS2).
	std::string storageDirectory();

	// True once the cached Minecraft token was minted or refreshed during this boot
	// (protects consoles with a dead RTC battery whose clock resets to year 2000).
	bool isTokenFreshThisBoot();

	// In-memory cache of 1.12.2 servers that sent Encryption Request (online-mode),
	// so offline-mode and 1.5.2 servers keep the player's offline name & UUID untouched.
	bool isKnownOnlineModeHost(const std::string &host, int port);
	void markOnlineModeHost(const std::string &host, int port);

	void save(const MicrosoftAccount &updated);
	void clear();

	// Runs Xbox Live -> XSTS -> Minecraft Services -> entitlements -> profile.
	bool exchangeMsaAccessToken(const std::string &msaAccessToken,
	                            const std::string &usedClientId,
	                            MicrosoftAccount &outAccount,
	                            std::string &outError,
	                            const std::atomic<bool> *cancel = nullptr);

	// Ensures mcAccessToken is usable, refreshing via msaRefreshToken if stale or
	// if forceVerifyThisBoot is true and the token has not been verified this boot.
	bool ensureFreshToken(std::string &outError,
	                      const std::atomic<bool> *cancel = nullptr,
	                      bool forceVerifyThisBoot = false);

	// Registers the signed SHA-1 server hash with sessionserver.mojang.com (HTTPS StrictCa).
	// Respects cancel for fast abort on disconnect/cancel. Calls ConsoleTls::shutdown() on exit.
	bool joinServer(const std::string &serverId,
	                std::string &outError,
	                const std::atomic<bool> *cancel = nullptr);

	// URL-encodes an application/x-www-form-urlencoded component.
	std::string urlEncode(const std::string &text);
}

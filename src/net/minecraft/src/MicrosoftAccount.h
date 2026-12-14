#pragma once

// Minimal offline stub for console builds (Xbox/PS2/Wii) where Microsoft OAuth
// device-code sign-in is not compiled in. Keeps erluza's multi-version protocol
// adapters unmodified: offline servers (and 1.3-1.6/1.20.5 offline encryption)
// work as-is, while online-mode servers fail cleanly with an explicit error.

#include <string>

namespace MicrosoftAccounts
{

struct AccountInfo
{
	std::string uuid;
};

inline bool hasAccount()
{
	return false;
}

inline const AccountInfo &account()
{
	static const AccountInfo kEmpty{};
	return kEmpty;
}

inline bool ensureFreshToken(std::string &errorOut)
{
	errorOut = "Microsoft account login is not supported on console";
	return false;
}

inline bool joinServer(const std::string &, std::string &errorOut)
{
	errorOut = "Microsoft account login is not supported on console";
	return false;
}

} // namespace MicrosoftAccounts

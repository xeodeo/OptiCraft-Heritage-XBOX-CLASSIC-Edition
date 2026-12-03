#pragma once

#include <atomic>
#include <string>

#include "java/Type.h"
#include "platform/Mutex.h"
#include "platform/Thread.h"

// From erluza 7b484725: RFC 8628 Microsoft OAuth2 device-code login worker.
// Runs on a background thread; GuiMicrosoftLogin polls takeSnapshot() each tick.
class MicrosoftAuthFlow
{
public:
	enum class State
	{
		RequestingDeviceCode,
		WaitingForUser,
		ExchangingTokens, // Xbox Live -> XSTS -> Minecraft Services
		Done,
		Failed
	};

	struct Snapshot
	{
		State state = State::RequestingDeviceCode;
		std::string verificationUrl;
		std::string userCode;
		std::string error;
		bool finished = false;
	};

	MicrosoftAuthFlow() = default;
	~MicrosoftAuthFlow();

	void start();
	void cancel();
	bool takeSnapshot(Snapshot &out);

private:
	static void *threadEntry(void *argument);
	void run();
	void publish(const Snapshot &next);
	bool waitCancellable(int_t seconds);

	PlatformMutex lock;
	Snapshot snapshot;
	bool snapshotFresh = false;
	std::atomic_bool cancelled{false};
	PlatformThread worker;
};

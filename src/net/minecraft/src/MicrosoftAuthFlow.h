#pragma once

#include <atomic>
#include <memory>
#include <string>

#include "java/Type.h"
#include "platform/Mutex.h"
#include "platform/Thread.h"

// From erluza 7b484725: RFC 8628 Microsoft OAuth2 device-code login worker (PS2-only).
// Runs on a background thread at Ps2ThreadPriority::kNetwork; GuiMicrosoftLogin polls
// takeSnapshot() each tick and calls retire() on exit so the main thread never blocks.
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
	bool hasExited() const { return exited.load(std::memory_order_acquire); }

	// Cancels and detaches ownership of a running flow without blocking the main thread.
	// Finished retired flows are reaped automatically on subsequent retire/start calls.
	static void retire(std::shared_ptr<MicrosoftAuthFlow> flow);

private:
	static void *threadEntry(void *argument);
	void run();
	void publish(const Snapshot &next);
	bool waitCancellable(int_t seconds);

	PlatformMutex lock;
	Snapshot snapshot;
	bool snapshotFresh = false;
	std::atomic_bool cancelled{false};
	std::atomic_bool exited{false};
	PlatformThread worker;
};

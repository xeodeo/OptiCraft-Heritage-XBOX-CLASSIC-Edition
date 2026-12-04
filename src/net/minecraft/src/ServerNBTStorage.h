#pragma once

#include "java/String.h"
#include "java/Type.h"
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

class NBTTagCompound;

struct ServerActivityEntry
{
	long_t timestamp;
	long_t latency;
	jstring playerCount;
};

// net.minecraft.src.ServerNBTStorage
class ServerNBTStorage
{
public:
	static constexpr std::size_t kMaxActivityEntries = 8;

	ServerNBTStorage(const jstring &name, const jstring &host);

	NBTTagCompound *getCompoundTag() const;
	static ServerNBTStorage *createServerNBTStorage(NBTTagCompound *tag);

	jstring name;
	jstring host;
	jstring playerCount;
	jstring motd;
	long_t lag;
	// Server protocol: 0 = Auto (status ping decides), 29 = 1.2.5 native,
	// 340 = 1.12.2 through ProtocolTranslator340.
	int_t version;
	bool polled;
	// Online names from a modern status ping (players.sample); old 0xFE pings only send
	// counts, so it stays empty for them. Guarded by stateMutex. The revision is bumped
	// on every change so an open GuiPlayerList can tell its snapshot is stale without
	// copying the vector every frame (from erluza d9ac343f).
	std::vector<jstring> playerNames;
	std::uint64_t playerNamesRevision = 0;
	std::vector<ServerActivityEntry> activity;
#ifdef PS2_PLATFORM
	long_t nextPollTime;
	int_t pollRetryCount;
#endif
	mutable std::mutex stateMutex;
};

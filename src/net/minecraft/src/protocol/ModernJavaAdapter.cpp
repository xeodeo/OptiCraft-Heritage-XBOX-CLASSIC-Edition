#include "protocol/ModernJavaAdapter.h"
#include "protocol/ModernWireFixes.h"

#include "EncryptionAdapter_189.h"
#include "MicrosoftAccount.h"
#include "Packet.h"
#include "Packet18Animation.h"
#include "Packet2ClientProtocol.h"
#include "Packet28EntityVelocity.h"
#include "Packet31RelEntityMove.h"
#include "Packet32EntityLook.h"
#include "Packet33RelEntityMoveLook.h"
#include "Packet34EntityTeleport.h"
#include "Packet35EntityHeadRotation.h"
#include "Packet38EntityStatus.h"
#include "Packet39AttachEntity.h"
#include "Packet205ClientCommand.h"
#include "platform/Log.h"
#include "protocol/HorseWire.h"
#include "protocol/JavaNettyPipeline.h"
#include "protocol/ModernItems164.h"
#include "protocol/PalettedSection.h"
#include "protocol/PreFlatteningMappings.h"
#include "protocol/ProtocolRegistry.h"
#include "protocol/WireCodec.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <ctime>
#include <sstream>
#include <stdexcept>
#include "platform/NetCodeSection.h"
#if PLATFORM_XBOX
// Code from here on goes to the OCPROTO section, freed outside multiplayer
// (platform/NetCodeSection.h, buzon 244). After the includes on purpose: inline
// functions of shared headers must stay in .text.
#pragma code_seg("OCPROTO")
#endif

namespace protocol
{
namespace
{

struct ModernWireTable
{
	int minProto = 393;
	// Play Clientbound (-1 if absent in this version)
	int cbKeepAlive = -1;
	int cbPing = -1;
	int cbJoinGame = -1;
	int cbRespawn = -1;
	int cbDisconnect = -1;
	int cbChat = -1;
	int cbSystemChat = -1;
	int cbPlayerChat = -1;
	int cbDisguisedChat = -1;
	int cbChunk = -1;
	int cbForgetChunk = -1;
	int cbBlockUpdate = -1;
	int cbMultiBlock = -1;
	int cbPlayerPos = -1;
	int cbSetHealth = -1;
	int cbSetTime = -1;
	int cbSpawnPos = -1;
	int cbAddEntity = -1;
	int cbAddExpOrb = -1;
	int cbAddMob = -1;
	int cbAddPlayer = -1;
	int cbSetEntityData = -1;
	int cbRemoveEntities = -1;
	int cbOpenScreen = -1;
	int cbCloseScreen = -1;
	int cbSetContent = -1;
	int cbSetSlot = -1;
	int cbWindowData = -1;
	int cbPlayerInfo = -1;
	int cbPlayerInfoUpdate = -1;
	int cbPlayerInfoRemove = -1;
	int cbResourcePack = -1;
	int cbHeldItem = -1;
	int cbSetCursorItem = -1;
	int cbChunkBatchStart = -1;
	int cbChunkBatchFinished = -1;
	int cbStartConfig = -1;
	int cbTakeItem = -1;

	// Configuration Clientbound / Serverbound (764+)
	int cfgDisconnect = -1;
	int cfgFinish = -1;
	int cfgKeepAlive = -1;
	int cfgPing = -1;
	int cfgRegistryData = -1;
	int cfgResourcePack = -1;
	int cfgKnownPacks = -1;
	int cfgCookieRequest = -1;
	int cfgCodeOfConduct = -1;
	int sbCfgFinish = -1;
	int sbCfgKeepAlive = -1;
	int sbCfgPong = -1;
	int sbCfgResourcePack = -1;
	int sbCfgKnownPacks = -1;
	int sbCfgCookieResponse = -1;

	// Play Serverbound
	int sbTeleportConfirm = 0;
	int sbKeepAlive = -1;
	int sbPong = -1;
	int sbChat = -1;
	int sbClientCmd = -1;
	int sbClientInfo = -1;
	int sbConfigAck = -1;
	int sbCookieResponse = -1;
	int sbCustomPayload = -1;
	int cbCookieRequest = -1;
	int sbWindowClose = -1;
	int sbWindowClick = -1;
	int sbInteract = -1;
	int sbPos = -1;
	int sbPosRot = -1;
	int sbRot = -1;
	int sbStatusOnly = -1;
	int sbPlayerAction = -1;
	int sbResourcePack = -1;
	int sbChunkBatchReceived = -1;
	int sbHeldItem = -1;
	int sbCreativeSlot = -1;
	int sbSignUpdate = -1;
	int sbUseItemOn = -1;
	int sbUseItem = -1;
};

ModernWireTable tableForModernProto(int proto)
{
	// Ordered newest-to-oldest matching ViaVersion exact packet enums.
	if (proto >= 777) // 26.3
	{
		ModernWireTable t{};
		t.cbAddEntity = 1; t.cbBlockUpdate = 8; t.cbChunkBatchFinished = 11; t.cbChunkBatchStart = 12;
		t.cbCloseScreen = 17; t.cbSetContent = 18; t.cbWindowData = 19; t.cbSetSlot = 20;
		t.cbDisconnect = 32; t.cbDisguisedChat = 33; t.cbForgetChunk = 38; t.cbKeepAlive = 45;
		t.cbChunk = 46; t.cbJoinGame = 50; t.cbOpenScreen = 60; t.cbPing = 62; t.cbPlayerChat = 66;
		t.cbPlayerInfoRemove = 70; t.cbPlayerInfoUpdate = 71; t.cbPlayerPos = 73; t.cbRemoveEntities = 78;
		t.cbResourcePack = 82; t.cbRespawn = 84; t.cbMultiBlock = 86; t.cbSetCursorItem = 98;
		t.cbSpawnPos = 99; t.cbSetEntityData = 101; t.cbSetHealth = 106; t.cbHeldItem = 107; t.cbSetTime = 115;
		t.cbStartConfig = 120; t.cbSystemChat = 124; t.cbTakeItem = 127;
		t.cfgDisconnect = 2; t.cfgFinish = 3; t.cfgKeepAlive = 4; t.cfgPing = 5;
		t.cfgCookieRequest = 0; t.cfgRegistryData = 7; t.cfgResourcePack = 9;
		t.cfgKnownPacks = 15; t.cfgCodeOfConduct = 20;
		t.sbCfgCookieResponse = 1;
		t.sbCfgFinish = 3; t.sbCfgKeepAlive = 4; t.sbCfgPong = 5; t.sbCfgResourcePack = 6; t.sbCfgKnownPacks = 7;
		t.cbCookieRequest = 21;
		t.sbTeleportConfirm = 0; t.sbChat = 9; t.sbChunkBatchReceived = 11; t.sbClientCmd = 12;
		t.sbClientInfo = 14; t.sbConfigAck = 16; t.sbCookieResponse = 21; t.sbCustomPayload = 22;
		t.sbWindowClick = 18; t.sbWindowClose = 19; t.sbInteract = 26; t.sbKeepAlive = 28;
		t.sbPos = 30; t.sbPosRot = 31; t.sbRot = 32; t.sbStatusOnly = 33; t.sbPlayerAction = 41;
		t.sbPong = 45; t.sbResourcePack = 50; t.sbHeldItem = 54; t.sbCreativeSlot = 57;
		t.sbSignUpdate = 62; t.sbUseItemOn = 66; t.sbUseItem = 67;
		return t;
	}
	if (proto >= 775) // 26.1 - 26.2
	{
		ModernWireTable t{};
		t.cbAddEntity = 1; t.cbBlockUpdate = 8; t.cbChunkBatchFinished = 11; t.cbChunkBatchStart = 12;
		t.cbCloseScreen = 17; t.cbSetContent = 18; t.cbWindowData = 19; t.cbSetSlot = 20;
		t.cbDisconnect = 32; t.cbDisguisedChat = 33; t.cbForgetChunk = 37; t.cbKeepAlive = 44;
		t.cbChunk = 45; t.cbJoinGame = 49; t.cbOpenScreen = 59; t.cbPing = 61; t.cbPlayerChat = 65;
		t.cbPlayerInfoRemove = 69; t.cbPlayerInfoUpdate = 70; t.cbPlayerPos = 72; t.cbRemoveEntities = 77;
		t.cbResourcePack = 81; t.cbRespawn = 82; t.cbMultiBlock = 84; t.cbSetCursorItem = 96;
		t.cbSpawnPos = 97; t.cbSetEntityData = 99; t.cbSetHealth = 104; t.cbHeldItem = 105; t.cbSetTime = 113;
		t.cbStartConfig = 118; t.cbSystemChat = 121; t.cbTakeItem = 124;
		t.cfgDisconnect = 2; t.cfgFinish = 3; t.cfgKeepAlive = 4; t.cfgPing = 5;
		t.cfgCookieRequest = 0; t.cfgRegistryData = 7; t.cfgResourcePack = 9;
		t.cfgKnownPacks = 14; t.cfgCodeOfConduct = 19;
		t.sbCfgCookieResponse = 1;
		t.sbCfgFinish = 3; t.sbCfgKeepAlive = 4; t.sbCfgPong = 5; t.sbCfgResourcePack = 6; t.sbCfgKnownPacks = 7;
		t.cbCookieRequest = 21;
		t.sbTeleportConfirm = 0; t.sbChat = 9; t.sbChunkBatchReceived = 11; t.sbClientCmd = 12;
		t.sbClientInfo = 14; t.sbConfigAck = 16; t.sbCookieResponse = 21; t.sbCustomPayload = 22;
		t.sbWindowClick = 18; t.sbWindowClose = 19; t.sbInteract = 26; t.sbKeepAlive = 28;
		t.sbPos = 30; t.sbPosRot = 31; t.sbRot = 32; t.sbStatusOnly = 33; t.sbPlayerAction = 41;
		t.sbPong = 45; t.sbResourcePack = 49; t.sbHeldItem = 53; t.sbCreativeSlot = 56;
		t.sbSignUpdate = 61; t.sbUseItemOn = 66; t.sbUseItem = 67;
		return t;
	}
	if (proto >= 773) // 1.21.9 - 1.21.11
	{
		ModernWireTable t{};
		t.cbAddEntity = 1; t.cbBlockUpdate = 8; t.cbChunkBatchFinished = 11; t.cbChunkBatchStart = 12;
		t.cbCloseScreen = 17; t.cbSetContent = 18; t.cbWindowData = 19; t.cbSetSlot = 20;
		t.cbDisconnect = 32; t.cbDisguisedChat = 33; t.cbForgetChunk = 37; t.cbKeepAlive = 43;
		t.cbChunk = 44; t.cbJoinGame = 48; t.cbOpenScreen = 57; t.cbPing = 59; t.cbPlayerChat = 63;
		t.cbPlayerInfoRemove = 67; t.cbPlayerInfoUpdate = 68; t.cbPlayerPos = 70; t.cbRemoveEntities = 75;
		t.cbResourcePack = 79; t.cbRespawn = 80; t.cbMultiBlock = 82; t.cbSetCursorItem = 94;
		t.cbSpawnPos = 95; t.cbSetEntityData = 97; t.cbSetHealth = 102; t.cbHeldItem = 103; t.cbSetTime = 111;
		t.cbStartConfig = 116; t.cbSystemChat = 119; t.cbTakeItem = 122;
		t.cfgDisconnect = 2; t.cfgFinish = 3; t.cfgKeepAlive = 4; t.cfgPing = 5;
		t.cfgCookieRequest = 0; t.cfgRegistryData = 7; t.cfgResourcePack = 9;
		t.cfgKnownPacks = 14; t.cfgCodeOfConduct = 19;
		t.sbCfgCookieResponse = 1;
		t.sbCfgFinish = 3; t.sbCfgKeepAlive = 4; t.sbCfgPong = 5; t.sbCfgResourcePack = 6; t.sbCfgKnownPacks = 7;
		t.cbCookieRequest = 21;
		t.sbTeleportConfirm = 0; t.sbChat = 8; t.sbChunkBatchReceived = 10; t.sbClientCmd = 11;
		t.sbClientInfo = 13; t.sbConfigAck = 15; t.sbCookieResponse = 20; t.sbCustomPayload = 21;
		t.sbWindowClick = 17; t.sbWindowClose = 18; t.sbInteract = 25; t.sbKeepAlive = 27;
		t.sbPos = 29; t.sbPosRot = 30; t.sbRot = 31; t.sbStatusOnly = 32; t.sbPlayerAction = 40;
		t.sbPong = 44; t.sbResourcePack = 48; t.sbHeldItem = 52; t.sbCreativeSlot = 55;
		t.sbSignUpdate = 59; t.sbUseItemOn = 63; t.sbUseItem = 64;
		return t;
	}
	if (proto >= 770) // 1.21.5 - 1.21.8
	{
		ModernWireTable t{};
		t.cbAddEntity = 1; t.cbBlockUpdate = 8; t.cbChunkBatchFinished = 11; t.cbChunkBatchStart = 12;
		t.cbCloseScreen = 17; t.cbSetContent = 18; t.cbWindowData = 19; t.cbSetSlot = 20;
		t.cbDisconnect = 28; t.cbDisguisedChat = 29; t.cbForgetChunk = 33; t.cbKeepAlive = 38;
		t.cbChunk = 39; t.cbJoinGame = 43; t.cbOpenScreen = 52; t.cbPing = 54; t.cbPlayerChat = 58;
		t.cbPlayerInfoRemove = 62; t.cbPlayerInfoUpdate = 63; t.cbPlayerPos = 65; t.cbRemoveEntities = 70;
		t.cbResourcePack = 74; t.cbRespawn = 75; t.cbMultiBlock = 77; t.cbSetCursorItem = 89;
		t.cbSpawnPos = 90; t.cbSetEntityData = 92; t.cbSetHealth = 97; t.cbHeldItem = 98; t.cbSetTime = 106;
		t.cbStartConfig = 111; t.cbSystemChat = 114; t.cbTakeItem = 117;
		t.cfgDisconnect = 2; t.cfgFinish = 3; t.cfgKeepAlive = 4; t.cfgPing = 5;
		t.cfgCookieRequest = 0; t.cfgRegistryData = 7; t.cfgResourcePack = 9; t.cfgKnownPacks = 14;
		t.sbCfgCookieResponse = 1;
		t.sbCfgFinish = 3; t.sbCfgKeepAlive = 4; t.sbCfgPong = 5; t.sbCfgResourcePack = 6; t.sbCfgKnownPacks = 7;
		const bool v216 = (proto >= 771);
		t.cbCookieRequest = 21;
		t.sbTeleportConfirm = 0;
		t.sbChat = v216 ? 8 : 7;
		t.sbChunkBatchReceived = v216 ? 10 : 9;
		t.sbClientCmd = v216 ? 11 : 10;
		t.sbClientInfo = v216 ? 13 : 12;
		t.sbConfigAck = v216 ? 15 : 14;
		t.sbCookieResponse = v216 ? 20 : 19;
		t.sbCustomPayload = v216 ? 21 : 20;
		t.sbWindowClick = v216 ? 17 : 16;
		t.sbWindowClose = v216 ? 18 : 17;
		t.sbInteract = v216 ? 25 : 24;
		t.sbKeepAlive = v216 ? 27 : 26;
		t.sbPos = v216 ? 29 : 28;
		t.sbPosRot = v216 ? 30 : 29;
		t.sbRot = v216 ? 31 : 30;
		t.sbStatusOnly = v216 ? 32 : 31;
		t.sbPlayerAction = v216 ? 40 : 39;
		t.sbPong = v216 ? 44 : 43;
		t.sbResourcePack = v216 ? 48 : 47;
		t.sbHeldItem = v216 ? 52 : 51;
		t.sbCreativeSlot = v216 ? 55 : 54;
		t.sbSignUpdate = v216 ? 59 : 58;
		t.sbUseItemOn = v216 ? 63 : 62;
		t.sbUseItem = v216 ? 64 : 63;
		return t;
	}
	if (proto >= 768) // 1.21.2 - 1.21.4
	{
		ModernWireTable t{};
		t.cbAddEntity = 1; t.cbAddExpOrb = 2; t.cbBlockUpdate = 9; t.cbChunkBatchFinished = 12; t.cbChunkBatchStart = 13;
		t.cbCloseScreen = 18; t.cbSetContent = 19; t.cbWindowData = 20; t.cbSetSlot = 21;
		t.cbDisconnect = 29; t.cbDisguisedChat = 30; t.cbForgetChunk = 34; t.cbKeepAlive = 39;
		t.cbChunk = 40; t.cbJoinGame = 44; t.cbOpenScreen = 53; t.cbPing = 55; t.cbPlayerChat = 59;
		t.cbPlayerInfoRemove = 63; t.cbPlayerInfoUpdate = 64; t.cbPlayerPos = 66; t.cbRemoveEntities = 71;
		t.cbResourcePack = 75; t.cbRespawn = 76; t.cbMultiBlock = 78; t.cbSetCursorItem = 90;
		t.cbSpawnPos = 91; t.cbSetEntityData = 93; t.cbSetHealth = 98; t.cbHeldItem = 99; t.cbSetTime = 107;
		t.cbStartConfig = 112; t.cbSystemChat = 115; t.cbTakeItem = 118;
		t.cfgDisconnect = 2; t.cfgFinish = 3; t.cfgKeepAlive = 4; t.cfgPing = 5;
		t.cfgCookieRequest = 0; t.cfgRegistryData = 7; t.cfgResourcePack = 9; t.cfgKnownPacks = 14;
		t.sbCfgCookieResponse = 1;
		t.sbCfgFinish = 3; t.sbCfgKeepAlive = 4; t.sbCfgPong = 5; t.sbCfgResourcePack = 6; t.sbCfgKnownPacks = 7;
		const bool v214 = (proto >= 769);
		t.cbCookieRequest = 22;
		t.sbTeleportConfirm = 0; t.sbChat = 7; t.sbChunkBatchReceived = 9; t.sbClientCmd = 10;
		t.sbClientInfo = 12; t.sbConfigAck = 14; t.sbCookieResponse = 19; t.sbCustomPayload = 20;
		t.sbWindowClick = 16; t.sbWindowClose = 17; t.sbInteract = 24; t.sbKeepAlive = 26;
		t.sbPos = 28; t.sbPosRot = 29; t.sbRot = 30; t.sbStatusOnly = 31;
		t.sbPlayerAction = v214 ? 39 : 38; t.sbPong = v214 ? 43 : 41; t.sbResourcePack = v214 ? 47 : 45;
		t.sbHeldItem = v214 ? 51 : 49; t.sbCreativeSlot = v214 ? 54 : 52; t.sbSignUpdate = v214 ? 57 : 55;
		t.sbUseItemOn = v214 ? 60 : 58; t.sbUseItem = v214 ? 61 : 59;
		return t;
	}
	if (proto >= 766) // 1.20.5 - 1.21.1
	{
		ModernWireTable t{};
		t.cbAddEntity = 1; t.cbAddExpOrb = 2; t.cbBlockUpdate = 9; t.cbChunkBatchFinished = 12; t.cbChunkBatchStart = 13;
		t.cbCloseScreen = 18; t.cbSetContent = 19; t.cbWindowData = 20; t.cbSetSlot = 21;
		t.cbDisconnect = 29; t.cbDisguisedChat = 30; t.cbForgetChunk = 33; t.cbKeepAlive = 38;
		t.cbChunk = 39; t.cbJoinGame = 43; t.cbOpenScreen = 51; t.cbPing = 53; t.cbPlayerChat = 57;
		t.cbPlayerInfoRemove = 61; t.cbPlayerInfoUpdate = 62; t.cbPlayerPos = 64; t.cbRemoveEntities = 66;
		t.cbResourcePack = 70; t.cbRespawn = 71; t.cbMultiBlock = 73; t.cbHeldItem = 83;
		t.cbSpawnPos = 86; t.cbSetEntityData = 88; t.cbSetHealth = 93; t.cbSetTime = 100; t.cbStartConfig = 105;
		t.cbSystemChat = 108; t.cbTakeItem = 111;
		t.cfgDisconnect = 2; t.cfgFinish = 3; t.cfgKeepAlive = 4; t.cfgPing = 5;
		t.cfgCookieRequest = 0; t.cfgRegistryData = 7; t.cfgResourcePack = 9; t.cfgKnownPacks = 14;
		t.sbCfgCookieResponse = 1;
		t.sbCfgFinish = 3; t.sbCfgKeepAlive = 4; t.sbCfgPong = 5; t.sbCfgResourcePack = 6; t.sbCfgKnownPacks = 7;
		t.cbCookieRequest = 22;
		t.sbTeleportConfirm = 0; t.sbChat = 6; t.sbChunkBatchReceived = 8; t.sbClientCmd = 9;
		t.sbClientInfo = 10; t.sbConfigAck = 12; t.sbCookieResponse = 17; t.sbCustomPayload = 18;
		t.sbWindowClick = 14; t.sbWindowClose = 15; t.sbInteract = 22; t.sbKeepAlive = 24;
		t.sbPos = 26; t.sbPosRot = 27; t.sbRot = 28; t.sbStatusOnly = 29; t.sbPlayerAction = 36;
		t.sbPong = 39; t.sbResourcePack = 43; t.sbHeldItem = 47; t.sbCreativeSlot = 50;
		t.sbSignUpdate = 53; t.sbUseItemOn = 56; t.sbUseItem = 57;
		return t;
	}
	if (proto >= 764) // 1.20.2 - 1.20.4
	{
		ModernWireTable t{};
		const bool v203 = (proto >= 765);
		t.cbAddEntity = 1; t.cbAddExpOrb = 2; t.cbBlockUpdate = 9; t.cbChunkBatchFinished = 12; t.cbChunkBatchStart = 13;
		t.cbCloseScreen = 18; t.cbSetContent = 19; t.cbWindowData = 20; t.cbSetSlot = 21;
		t.cbDisconnect = 27; t.cbDisguisedChat = 28; t.cbForgetChunk = 31; t.cbKeepAlive = 36;
		t.cbChunk = 37; t.cbJoinGame = 41; t.cbOpenScreen = 49; t.cbPing = 51; t.cbPlayerChat = 55;
		t.cbPlayerInfoRemove = 59; t.cbPlayerInfoUpdate = 60; t.cbPlayerPos = 62; t.cbRemoveEntities = 64;
		t.cbResourcePack = v203 ? 68 : 66; t.cbRespawn = v203 ? 69 : 67;
		t.cbMultiBlock = v203 ? 71 : 69; t.cbHeldItem = v203 ? 81 : 79;
		t.cbSpawnPos = v203 ? 84 : 82; t.cbSetEntityData = v203 ? 86 : 84; t.cbSetHealth = v203 ? 91 : 89;
		t.cbSetTime = v203 ? 98 : 96; t.cbStartConfig = v203 ? 103 : 101;
		t.cbSystemChat = v203 ? 105 : 103; t.cbTakeItem = v203 ? 108 : 106;
		t.cfgDisconnect = 1; t.cfgFinish = 2; t.cfgKeepAlive = 3; t.cfgPing = 4;
		t.cfgRegistryData = 5; t.cfgResourcePack = v203 ? 7 : 6;
		t.sbCfgFinish = 2; t.sbCfgKeepAlive = 3; t.sbCfgPong = 4; t.sbCfgResourcePack = 5;
		t.sbTeleportConfirm = 0; t.sbChat = 5; t.sbChunkBatchReceived = 7; t.sbClientCmd = 8;
		t.sbClientInfo = 9; t.sbConfigAck = 11; t.sbCustomPayload = 15;
		t.sbWindowClick = 13; t.sbWindowClose = 14;
		t.sbInteract = v203 ? 19 : 18; t.sbKeepAlive = v203 ? 21 : 20;
		t.sbPos = v203 ? 23 : 22; t.sbPosRot = v203 ? 24 : 23; t.sbRot = v203 ? 25 : 24;
		t.sbStatusOnly = v203 ? 26 : 25; t.sbPlayerAction = v203 ? 33 : 32;
		t.sbPong = v203 ? 36 : 35; t.sbResourcePack = v203 ? 40 : 39;
		t.sbHeldItem = v203 ? 44 : 43; t.sbCreativeSlot = v203 ? 47 : 46;
		t.sbSignUpdate = v203 ? 50 : 49; t.sbUseItemOn = v203 ? 53 : 52; t.sbUseItem = v203 ? 54 : 53;
		return t;
	}
	if (proto >= 762) // 1.19.4 - 1.20.1
	{
		ModernWireTable t{};
		t.cbAddEntity = 1; t.cbAddExpOrb = 2; t.cbAddPlayer = 3; t.cbBlockUpdate = 10; t.cbCloseScreen = 17;
		t.cbSetContent = 18; t.cbWindowData = 19; t.cbSetSlot = 20; t.cbDisconnect = 26;
		t.cbDisguisedChat = 27; t.cbForgetChunk = 30; t.cbKeepAlive = 35; t.cbChunk = 36;
		t.cbJoinGame = 40; t.cbOpenScreen = 48; t.cbPing = 50; t.cbPlayerChat = 53;
		t.cbPlayerInfoRemove = 57; t.cbPlayerInfoUpdate = 58; t.cbPlayerPos = 60;
		t.cbRemoveEntities = 62; t.cbResourcePack = 64; t.cbRespawn = 65; t.cbMultiBlock = 67;
		t.cbHeldItem = 77; t.cbSpawnPos = 80; t.cbSetEntityData = 82; t.cbSetHealth = 87; t.cbSetTime = 94;
		t.cbSystemChat = 100; t.cbTakeItem = 103;
		t.sbTeleportConfirm = 0; t.sbChat = 5; t.sbClientCmd = 7; t.sbClientInfo = 8; t.sbCustomPayload = 13; t.sbWindowClick = 11;
		t.sbWindowClose = 12; t.sbInteract = 16; t.sbKeepAlive = 18; t.sbPos = 20;
		t.sbPosRot = 21; t.sbRot = 22; t.sbStatusOnly = 23; t.sbPlayerAction = 29;
		t.sbPong = 32; t.sbResourcePack = 36; t.sbHeldItem = 40; t.sbCreativeSlot = 43;
		t.sbSignUpdate = 46; t.sbUseItemOn = 49; t.sbUseItem = 50;
		return t;
	}
	if (proto >= 761) // 1.19.3
	{
		ModernWireTable t{};
		t.cbAddEntity = 0; t.cbAddExpOrb = 1; t.cbAddPlayer = 2; t.cbBlockUpdate = 9; t.cbCloseScreen = 15;
		t.cbSetContent = 16; t.cbWindowData = 17; t.cbSetSlot = 18; t.cbDisconnect = 23;
		t.cbDisguisedChat = 24; t.cbForgetChunk = 27; t.cbKeepAlive = 31; t.cbChunk = 32;
		t.cbJoinGame = 36; t.cbOpenScreen = 44; t.cbPing = 46; t.cbPlayerChat = 49;
		t.cbPlayerInfoRemove = 53; t.cbPlayerInfoUpdate = 54; t.cbPlayerPos = 56;
		t.cbRemoveEntities = 58; t.cbResourcePack = 60; t.cbRespawn = 61; t.cbMultiBlock = 63;
		t.cbHeldItem = 73; t.cbSpawnPos = 76; t.cbSetEntityData = 78; t.cbSetHealth = 83; t.cbSetTime = 90;
		t.cbSystemChat = 96; t.cbTakeItem = 99;
		t.sbTeleportConfirm = 0; t.sbChat = 5; t.sbClientCmd = 6; t.sbClientInfo = 7; t.sbCustomPayload = 12; t.sbWindowClick = 10;
		t.sbWindowClose = 11; t.sbInteract = 15; t.sbKeepAlive = 17; t.sbPos = 19;
		t.sbPosRot = 20; t.sbRot = 21; t.sbStatusOnly = 22; t.sbPlayerAction = 28;
		t.sbPong = 31; t.sbResourcePack = 36; t.sbHeldItem = 40; t.sbCreativeSlot = 43;
		t.sbSignUpdate = 46; t.sbUseItemOn = 49; t.sbUseItem = 50;
		return t;
	}
	if (proto >= 759) // 1.19 - 1.19.2
	{
		ModernWireTable t{};
		const bool v191 = (proto >= 760);
		t.cbAddEntity = 0; t.cbAddExpOrb = 1; t.cbAddPlayer = 2; t.cbBlockUpdate = 9; t.cbCloseScreen = 16;
		t.cbSetContent = 17; t.cbWindowData = 18; t.cbSetSlot = 19;
		t.cbDisconnect = v191 ? 25 : 23; t.cbForgetChunk = v191 ? 28 : 26;
		t.cbKeepAlive = v191 ? 32 : 30; t.cbChunk = v191 ? 33 : 31; t.cbJoinGame = v191 ? 37 : 35;
		t.cbOpenScreen = v191 ? 45 : 43; t.cbPing = v191 ? 47 : 45; t.cbPlayerChat = v191 ? 51 : 48;
		t.cbPlayerInfo = v191 ? 55 : 52; t.cbPlayerPos = v191 ? 57 : 54; t.cbRemoveEntities = v191 ? 59 : 56;
		t.cbResourcePack = v191 ? 61 : 58; t.cbRespawn = v191 ? 62 : 59; t.cbMultiBlock = v191 ? 64 : 61;
		t.cbHeldItem = v191 ? 74 : 71; t.cbSpawnPos = v191 ? 77 : 74; t.cbSetEntityData = v191 ? 80 : 77; t.cbSetHealth = v191 ? 85 : 82;
		t.cbSetTime = v191 ? 92 : 89; t.cbSystemChat = v191 ? 98 : 95; t.cbTakeItem = v191 ? 101 : 98;
		t.sbTeleportConfirm = 0; t.sbChat = v191 ? 5 : 4; t.sbClientCmd = v191 ? 7 : 6;
		t.sbClientInfo = v191 ? 8 : 7; t.sbCustomPayload = v191 ? 13 : 12;
		t.sbWindowClick = v191 ? 11 : 10; t.sbWindowClose = v191 ? 12 : 11;
		t.sbInteract = v191 ? 16 : 15; t.sbKeepAlive = v191 ? 18 : 17;
		t.sbPos = v191 ? 20 : 19; t.sbPosRot = v191 ? 21 : 20; t.sbRot = v191 ? 22 : 21;
		t.sbStatusOnly = v191 ? 23 : 22; t.sbPlayerAction = v191 ? 29 : 28;
		t.sbPong = v191 ? 32 : 31; t.sbResourcePack = v191 ? 36 : 35;
		t.sbHeldItem = v191 ? 40 : 39; t.sbCreativeSlot = v191 ? 43 : 42;
		t.sbSignUpdate = v191 ? 46 : 45; t.sbUseItemOn = v191 ? 49 : 48; t.sbUseItem = v191 ? 50 : 49;
		return t;
	}
	if (proto >= 755) // 1.17 - 1.18.2
	{
		ModernWireTable t{};
		t.cbAddEntity = 0; t.cbAddExpOrb = 1; t.cbAddMob = 2; t.cbAddPlayer = 4; t.cbBlockUpdate = 12;
		t.cbChat = 15; t.cbCloseScreen = 19; t.cbSetContent = 20; t.cbWindowData = 21;
		t.cbSetSlot = 22; t.cbDisconnect = 26; t.cbForgetChunk = 29; t.cbKeepAlive = 33;
		t.cbChunk = 34; t.cbJoinGame = 38; t.cbOpenScreen = 46; t.cbPing = 48;
		t.cbPlayerInfo = 54; t.cbPlayerPos = 56; t.cbRemoveEntities = 58;
		t.cbResourcePack = 60; t.cbRespawn = 61; t.cbMultiBlock = 63; t.cbHeldItem = 72;
		t.cbSpawnPos = 75; t.cbSetEntityData = 77; t.cbSetHealth = 82; t.cbSetTime = (proto >= 757) ? 89 : 88;
		t.cbTakeItem = (proto >= 757) ? 97 : 96;
		t.sbTeleportConfirm = 0; t.sbChat = 3; t.sbClientCmd = 4; t.sbClientInfo = 5; t.sbCustomPayload = 10; t.sbWindowClick = 8;
		t.sbWindowClose = 9; t.sbInteract = 13; t.sbKeepAlive = 15; t.sbPos = 17;
		t.sbPosRot = 18; t.sbRot = 19; t.sbStatusOnly = 20; t.sbPlayerAction = 26;
		t.sbPong = 29; t.sbResourcePack = 33; t.sbHeldItem = 37; t.sbCreativeSlot = 40;
		t.sbSignUpdate = 43; t.sbUseItemOn = 46; t.sbUseItem = 47;
		return t;
	}
	if (proto >= 735) // 1.16 - 1.16.5
	{
		ModernWireTable t{};
		const bool v162 = (proto >= 751);
		t.cbAddEntity = 0; t.cbAddExpOrb = 1; t.cbAddMob = 2; t.cbAddPlayer = 4; t.cbBlockUpdate = 11;
		t.cbChat = 14; t.cbCloseScreen = v162 ? 18 : 19; t.cbSetContent = v162 ? 19 : 20;
		t.cbWindowData = v162 ? 20 : 21; t.cbSetSlot = v162 ? 21 : 22;
		t.cbDisconnect = v162 ? 25 : 26; t.cbForgetChunk = v162 ? 28 : 29;
		t.cbKeepAlive = v162 ? 31 : 32; t.cbChunk = v162 ? 32 : 33; t.cbJoinGame = v162 ? 36 : 37;
		t.cbOpenScreen = v162 ? 45 : 46; t.cbPlayerInfo = v162 ? 50 : 51;
		t.cbPlayerPos = v162 ? 52 : 53; t.cbRemoveEntities = v162 ? 54 : 55;
		t.cbResourcePack = v162 ? 56 : 57; t.cbRespawn = v162 ? 57 : 58;
		t.cbMultiBlock = v162 ? 59 : 15; t.cbHeldItem = 63; t.cbSpawnPos = 66; t.cbSetEntityData = 68;
		t.cbSetHealth = 73; t.cbSetTime = 78; t.cbTakeItem = 85;
		t.sbTeleportConfirm = 0; t.sbChat = 3; t.sbClientCmd = 4; t.sbClientInfo = 5; t.sbCustomPayload = 11; t.sbWindowClick = 9;
		t.sbWindowClose = 10; t.sbInteract = 14; t.sbKeepAlive = 16; t.sbPos = 18;
		t.sbPosRot = 19; t.sbRot = 20; t.sbStatusOnly = 21; t.sbPlayerAction = 27;
		t.sbResourcePack = v162 ? 33 : 32; t.sbHeldItem = v162 ? 37 : 36;
		t.sbCreativeSlot = v162 ? 40 : 39; t.sbSignUpdate = v162 ? 43 : 42;
		t.sbUseItemOn = v162 ? 46 : 45; t.sbUseItem = v162 ? 47 : 46;
		return t;
	}
	if (proto >= 477) // 1.14 - 1.15.2
	{
		ModernWireTable t{};
		const int s = (proto >= 573) ? 1 : 0;
		t.cbAddEntity = 0; t.cbAddExpOrb = 1; t.cbAddMob = 3; t.cbAddPlayer = 5; t.cbBlockUpdate = 11 + s;
		t.cbChat = 14 + s; t.cbMultiBlock = 15 + s; t.cbCloseScreen = 19 + s;
		t.cbSetContent = 20 + s; t.cbWindowData = 21 + s; t.cbSetSlot = 22 + s;
		t.cbDisconnect = 26 + s; t.cbForgetChunk = 29 + s; t.cbKeepAlive = 32 + s;
		t.cbChunk = 33 + s; t.cbJoinGame = 37 + s; t.cbOpenScreen = 46 + s;
		t.cbPlayerInfo = 51 + s; t.cbPlayerPos = 53 + s; t.cbRemoveEntities = 55 + s;
		t.cbResourcePack = 57 + s; t.cbRespawn = 58 + s; t.cbHeldItem = 63 + s;
		t.cbSetHealth = 72 + s; t.cbSpawnPos = 77 + s; t.cbSetEntityData = 67 + s; t.cbSetTime = 78 + s;
		t.cbTakeItem = 85 + s;
		t.sbTeleportConfirm = 0; t.sbChat = 3; t.sbClientCmd = 4; t.sbClientInfo = 5; t.sbCustomPayload = 11; t.sbWindowClick = 9;
		t.sbWindowClose = 10; t.sbInteract = 14; t.sbKeepAlive = 15; t.sbPos = 17;
		t.sbPosRot = 18; t.sbRot = 19; t.sbStatusOnly = 20; t.sbPlayerAction = 26;
		t.sbResourcePack = 31; t.sbHeldItem = 35; t.sbCreativeSlot = 38;
		t.sbSignUpdate = 41; t.sbUseItemOn = 44; t.sbUseItem = 45;
		return t;
	}
	// 1.13 - 1.13.2 (393..404)
	ModernWireTable t{};
	t.cbAddEntity = 0; t.cbAddExpOrb = 1; t.cbAddMob = 3; t.cbAddPlayer = 5; t.cbBlockUpdate = 11;
	t.cbChat = 14; t.cbMultiBlock = 15; t.cbCloseScreen = 19; t.cbOpenScreen = 20;
	t.cbSetContent = 21; t.cbWindowData = 22; t.cbSetSlot = 23; t.cbDisconnect = 27;
	t.cbForgetChunk = 31; t.cbKeepAlive = 33; t.cbChunk = 34; t.cbJoinGame = 37;
	t.cbPlayerInfo = 48; t.cbPlayerPos = 50; t.cbRemoveEntities = 53;
	t.cbResourcePack = 55; t.cbRespawn = 56; t.cbHeldItem = 61;
	t.cbSetHealth = 68; t.cbSpawnPos = 73; t.cbSetEntityData = 63; t.cbSetTime = 74; t.cbTakeItem = 79;
	t.sbTeleportConfirm = 0; t.sbChat = 2; t.sbClientCmd = 3; t.sbClientInfo = 4; t.sbCustomPayload = 10; t.sbWindowClick = 8;
	t.sbWindowClose = 9; t.sbInteract = 13; t.sbKeepAlive = 14; t.sbStatusOnly = 15;
	t.sbPos = 16; t.sbPosRot = 17; t.sbRot = 18; t.sbPlayerAction = 24;
	t.sbResourcePack = 29; t.sbHeldItem = 33; t.sbCreativeSlot = 36;
	t.sbSignUpdate = 38; t.sbUseItemOn = 41; t.sbUseItem = 42;
	return t;
}

// game_event and player_abilities clientbound ids, which the table above never
// had: /gamemode on a 1.20.1 server switched the player server-side (instant
// break, no damage) but the Xbox stayed in survival UI (user 15-12). Ids from
// PrismarineJS minecraft-data protocol.json (393..774) and Mojang --reports
// packets.json (26.2 = 776, 26.3 = 777); they move inside several table ranges.
struct GameEventIds { int gameEvent; int abilities; };
GameEventIds gameEventIdsForProto(int proto)
{
	if (proto >= 777) return {39, 65}; // 26.3
	if (proto >= 775) return {38, 64}; // 26.1 - 26.2
	if (proto >= 773) return {38, 62}; // 1.21.9 - 1.21.11
	if (proto >= 770) return {34, 57}; // 1.21.5 - 1.21.8
	if (proto >= 768) return {35, 58}; // 1.21.2 - 1.21.4
	if (proto >= 766) return {34, 56}; // 1.20.5 - 1.21.1
	if (proto >= 764) return {32, 54}; // 1.20.2 - 1.20.4
	if (proto >= 762) return {31, 52}; // 1.19.4 - 1.20.1
	if (proto >= 761) return {28, 48}; // 1.19.3
	if (proto >= 760) return {29, 49}; // 1.19.1 - 1.19.2
	if (proto >= 759) return {27, 47}; // 1.19
	if (proto >= 755) return {30, 50}; // 1.17 - 1.18.2
	if (proto >= 751) return {29, 48}; // 1.16.2 - 1.16.5
	if (proto >= 735) return {30, 49}; // 1.16 - 1.16.1
	if (proto >= 573) return {31, 50}; // 1.15
	if (proto >= 477) return {30, 49}; // 1.14
	return {32, 46};                   // 1.13 - 1.13.2
}

// Clientbound entity movement, combat, animation, equipment, and passenger packet IDs
// per protocol (393..777). Extracted from PrismarineJS minecraft-data protocol.json
// (393..775) and Mojang --reports packets.json (26.2 = 776, 26.3 = 777).
// Without these, mobs and players stay frozen where they spawned and hits show no
// hurt flash, knockback, sound, or death animation (user 15-12, real Xbox, 1.20.1).
struct EntityMoveIds
{
	int movePos;      // move_entity_pos / rel_entity_move
	int movePosRot;   // move_entity_pos_rot / entity_move_look
	int moveRot;      // move_entity_rot / entity_look
	int teleport;     // teleport_entity / entity_teleport
	int posSync;      // entity_position_sync (1.21.2+, proto >= 768)
	int rotateHead;   // rotate_head / entity_head_rotation
	int velocity;     // set_entity_motion / entity_velocity
	int status;       // entity_event / entity_status
	int hurtAnim;     // hurt_animation (1.19.4+, proto >= 762)
	int damageEvent;  // damage_event (1.19.4+, proto >= 762)
	int animate;      // animate / animation
	int equipment;    // set_equipment / entity_equipment
	int passengers;   // set_passengers
	int attach;       // set_entity_link / attach_entity
};

// Horses (encargo 212): packet ids per protocol, read from PrismarineJS minecraft-data
// protocol.json (393..775) and Mojang's packets.json report (776, 777). -1 = absent or not
// handled: 1.13 opens the horse inventory with Open Window "EntityHorse" (no own packet);
// 26.2+ renamed it mount_screen_open and its layout is unverified, so it stays closed.
struct HorseIds
{
	int cbHorseScreen; // open_horse_window / horse_screen_open
	int cbVehicleMove; // vehicle_move / move_vehicle
	int cbAttributes;  // entity_update_attributes / update_attributes
	int sbVehicleMove;
	int sbEntityAction; // entity_action / player_command
	int sbSteer;        // steer_vehicle (< 1.21.2)
	int sbInput;        // player_input (1.21.2+)
	int attrSpeed, attrJump, attrMaxHealth; // 1.20.5+ attribute registry ids (else -1)
};

HorseIds horseIdsForProto(int proto)
{
	if (proto >= 777) return {-1, 58, 134, 34, 42, -1, 43, -1, -1, -1}; // 26.3
	if (proto >= 776) return {-1, 57, 131, 34, 42, -1, 43, -1, -1, -1}; // 26.2
	if (proto >= 775) return {41, 57, 131, 34, 42, -1, 43, 22, 15, 19}; // 26.1
	if (proto >= 773) return {40, 55, 129, 33, 41, -1, 42, 22, 15, 19}; // 1.21.9 - 1.21.11
	if (proto >= 771) return {35, 50, 124, 33, 41, -1, 42, 22, 15, 19}; // 1.21.6 - 1.21.8
	if (proto >= 770) return {35, 50, 124, 32, 40, -1, 41, 21, 14, 18}; // 1.21.5
	if (proto >= 769) return {36, 51, 124, 32, 40, -1, 41, 21, 14, 18}; // 1.21.4
	if (proto >= 768) return {36, 51, 124, 32, 39, -1, 40, 21, 14, 18}; // 1.21.2 - 1.21.3
	if (proto >= 767) return {35, 49, 117, 30, 37, 38, -1, 21, 14, 18}; // 1.21 - 1.21.1
	if (proto >= 766) return {35, 49, 117, 30, 37, 38, -1, 17, 12, 16}; // 1.20.5 - 1.20.6
	if (proto >= 765) return {33, 47, 113, 27, 34, 35, -1, -1, -1, -1}; // 1.20.3 - 1.20.4
	if (proto >= 764) return {33, 47, 109, 26, 33, 34, -1, -1, -1, -1}; // 1.20.2
	if (proto >= 762) return {32, 46, 106, 24, 30, 31, -1, -1, -1, -1}; // 1.19.4 - 1.20.1
	if (proto >= 761) return {29, 42, 102, 23, 29, 30, -1, -1, -1, -1}; // 1.19.3
	if (proto >= 760) return {30, 43, 104, 24, 30, 31, -1, -1, -1, -1}; // 1.19.1 - 1.19.2
	if (proto >= 759) return {28, 41, 101, 23, 29, 30, -1, -1, -1, -1}; // 1.19
	if (proto >= 757) return {31, 44, 100, 21, 27, 28, -1, -1, -1, -1}; // 1.18 - 1.18.2
	if (proto >= 755) return {31, 44,  99, 21, 27, 28, -1, -1, -1, -1}; // 1.17 - 1.17.1
	if (proto >= 751) return {30, 43,  88, 22, 28, 29, -1, -1, -1, -1}; // 1.16.2 - 1.16.5
	if (proto >= 735) return {31, 44,  88, 22, 28, 29, -1, -1, -1, -1}; // 1.16 - 1.16.1
	if (proto >= 573) return {32, 45,  89, 21, 27, 28, -1, -1, -1, -1}; // 1.15 - 1.15.2
	if (proto >= 477) return {31, 44,  88, 21, 27, 28, -1, -1, -1, -1}; // 1.14 - 1.14.4
	return                   {-1, 43,  82, 19, 25, 26, -1, -1, -1, -1}; // 1.13 - 1.13.2
}

EntityMoveIds entityMoveIdsForProto(int proto)
{
	if (proto >= 777) return {54, 55, 57, 128, 35, 85, 103, 34, 43, 25, 2, 104, 109, 102}; // 26.3
	if (proto >= 775) return {53, 54, 56, 125, 35, 83, 101, 34, 42, 25, 2, 102, 107, 100}; // 26.1 - 26.2
	if (proto >= 773) return {51, 52, 54, 123, 35, 81,  99, 34, 41, 25, 2, 100, 105,  98}; // 1.21.9 - 1.21.11
	if (proto >= 770) return {46, 47, 49, 118, 31, 76,  94, 30, 36, 25, 2,  95, 100,  93}; // 1.21.5 - 1.21.8
	if (proto >= 768) return {47, 48, 50, 119, 32, 77,  95, 31, 37, 26, 3,  96, 101,  94}; // 1.21.2 - 1.21.4
	if (proto >= 766) return {46, 47, 48, 112, -1, 72,  90, 31, 36, 26, 3,  91,  95,  89}; // 1.20.5 - 1.21.1
	if (proto >= 765) return {44, 45, 46, 109, -1, 70,  88, 29, 34, 25, 3,  89,  93,  87}; // 1.20.3 - 1.20.4
	if (proto >= 764) return {44, 45, 46, 107, -1, 68,  86, 29, 34, 25, 3,  87,  91,  85}; // 1.20.2
	if (proto >= 762) return {43, 44, 45, 104, -1, 66,  84, 28, 33, 24, 4,  85,  89,  83}; // 1.19.4 - 1.20.1
	if (proto >= 761) return {39, 40, 41, 100, -1, 62,  80, 25, -1, -1, 3,  81,  85,  79}; // 1.19.3
	if (proto >= 760) return {40, 41, 42, 102, -1, 63,  82, 26, -1, -1, 3,  83,  87,  81}; // 1.19.1 - 1.19.2
	if (proto >= 759) return {38, 39, 40,  99, -1, 60,  79, 24, -1, -1, 3,  80,  84,  78}; // 1.19
	if (proto >= 757) return {41, 42, 43,  98, -1, 62,  79, 27, -1, -1, 6,  80,  84,  78}; // 1.18 - 1.18.2
	if (proto >= 755) return {41, 42, 43,  97, -1, 62,  79, 27, -1, -1, 6,  80,  84,  78}; // 1.17 - 1.17.1
	if (proto >= 751) return {39, 40, 41,  86, -1, 58,  70, 26, -1, -1, 5,  71,  75,  69}; // 1.16.2 - 1.16.5
	if (proto >= 735) return {40, 41, 42,  86, -1, 59,  70, 27, -1, -1, 5,  71,  75,  69}; // 1.16 - 1.16.1
	if (proto >= 573) return {41, 42, 43,  87, -1, 60,  70, 28, -1, -1, 6,  71,  75,  69}; // 1.15 - 1.15.2
	if (proto >= 477) return {40, 41, 42,  86, -1, 59,  69, 27, -1, -1, 6,  70,  74,  68}; // 1.14 - 1.14.4
	return                   {40, 41, 42,  80, -1, 57,  65, 28, -1, -1, 6,  66,  70,  64}; // 1.13 - 1.13.2
}

int16_t clampVelToShort(double v)
{
	const double clamped = std::max(-3.9, std::min(3.9, v));
	return static_cast<int16_t>(clamped * 8000.0);
}

int8_t degToByteAngle(float deg)
{
	return static_cast<int8_t>(static_cast<int32_t>(std::floor(deg * 256.0f / 360.0f)) & 0xFF);
}

int64_t steadyNowMs()
{
	return static_cast<int64_t>(
	    std::chrono::duration_cast<std::chrono::milliseconds>(
	        std::chrono::steady_clock::now().time_since_epoch()).count());
}

uint8_t legacyDimFromString(const std::string &s)
{
	std::string low = s;
	for (char &ch : low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
	if (low.find("nether") != std::string::npos) return static_cast<uint8_t>(-1);
	if (low.find("end") != std::string::npos) return 1;
	return 0;
}

std::string uuidToString(const uint8_t u[16])
{
	static const char *kHex = "0123456789abcdef";
	std::string out(32, '0');
	for (int i = 0; i < 16; ++i)
	{
		out[i * 2] = kHex[(u[i] >> 4) & 0xF];
		out[i * 2 + 1] = kHex[u[i] & 0xF];
	}
	return out;
}

// Self-contained RFC 1321 MD5 so OfflinePlayer: v3 UUID generation has zero
// dependency on mbedtls config flags across all PC and console targets.
void computeMd5(const uint8_t *msg, std::size_t len, uint8_t out[16])
{
	static const uint32_t k[64] = {
	    0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu, 0xf57c0fafu, 0x4787c62au, 0xa8304613u, 0xfd469501u,
	    0x698098d8u, 0x8b44f7afu, 0xffff5bb1u, 0x895cd7beu, 0x6b901122u, 0xfd987193u, 0xa679438eu, 0x49b40821u,
	    0xf61e2562u, 0xc040b340u, 0x265e5a51u, 0xe9b6c7aau, 0xd62f105du, 0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u,
	    0x21e1cde6u, 0xc33707d6u, 0xf4d50d87u, 0x455a14edu, 0xa9e3e905u, 0xfcefa3f8u, 0x676f02d9u, 0x8d2a4c8au,
	    0xfffa3942u, 0x8771f681u, 0x6d9d6122u, 0xfde5380cu, 0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u,
	    0x289b7ec6u, 0xeaa127fau, 0xd4ef3085u, 0x04881d05u, 0xd9d4d039u, 0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u,
	    0xf4292244u, 0x432aff97u, 0xab9423a7u, 0xfc93a039u, 0x655b59c3u, 0x8f0ccc92u, 0xffeff47du, 0x85845dd1u,
	    0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u, 0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu, 0xeb86d391u,
	};
	static const uint32_t s[64] = {
	    7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
	    5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
	    4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
	    6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21,
	};
	const std::size_t newLen = ((len + 8u) / 64u + 1u) * 64u;
	std::vector<uint8_t> buf(newLen, 0u);
	if (len > 0) std::memcpy(buf.data(), msg, len);
	buf[len] = 0x80u;
	const uint64_t bitLen = static_cast<uint64_t>(len) * 8ull;
	for (int i = 0; i < 8; ++i)
		buf[newLen - 8u + i] = static_cast<uint8_t>((bitLen >> (i * 8)) & 0xFFu);

	uint32_t a0 = 0x67452301u, b0 = 0xefcdab89u, c0 = 0x98badcfeu, d0 = 0x10325476u;
	for (std::size_t off = 0; off < newLen; off += 64u)
	{
		uint32_t m[16];
		for (int i = 0; i < 16; ++i)
		{
			const uint8_t *q = buf.data() + off + i * 4;
			m[i] = static_cast<uint32_t>(q[0]) | (static_cast<uint32_t>(q[1]) << 8) |
			       (static_cast<uint32_t>(q[2]) << 16) | (static_cast<uint32_t>(q[3]) << 24);
		}
		uint32_t A = a0, B = b0, C = c0, D = d0;
		for (uint32_t i = 0; i < 64u; ++i)
		{
			uint32_t f = 0, g = 0;
			if (i < 16u) { f = (B & C) | ((~B) & D); g = i; }
			else if (i < 32u) { f = (D & B) | ((~D) & C); g = (5u * i + 1u) % 16u; }
			else if (i < 48u) { f = B ^ C ^ D; g = (3u * i + 5u) % 16u; }
			else { f = C ^ (B | (~D)); g = (7u * i) % 16u; }
			const uint32_t dTemp = D;
			D = C; C = B;
			const uint32_t x = A + f + k[i] + m[g];
			B = B + ((x << s[i]) | (x >> (32u - s[i])));
			A = dTemp;
		}
		a0 += A; b0 += B; c0 += C; d0 += D;
	}
	const uint32_t r[4] = {a0, b0, c0, d0};
	for (int w = 0; w < 4; ++w)
		for (int b = 0; b < 4; ++b)
			out[w * 4 + b] = static_cast<uint8_t>((r[w] >> (b * 8)) & 0xFFu);
}

void buildPlayerLoginUuid(const std::string &username, uint8_t out[16])
{
	if (MicrosoftAccounts::hasAccount())
	{
		// Copy by value: 1.5.2 MicrosoftAccounts::account() returns a thread-safe snapshot by value.
		const std::string hex = MicrosoftAccounts::account().uuid;
		if (hex.size() == 32)
		{
			bool ok = true;
			for (int i = 0; i < 16; ++i)
			{
				auto hexVal = [](char ch) -> int {
					if (ch >= '0' && ch <= '9') return ch - '0';
					if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
					if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
					return -1;
				};
				const int hi = hexVal(hex[i * 2]);
				const int lo = hexVal(hex[i * 2 + 1]);
				if (hi < 0 || lo < 0) { ok = false; break; }
				out[i] = static_cast<uint8_t>((hi << 4) | lo);
			}
			if (ok)
				return;
		}
	}
	const std::string offlineKey = "OfflinePlayer:" + username;
	computeMd5(reinterpret_cast<const uint8_t *>(offlineKey.data()), offlineKey.size(), out);
	out[6] = static_cast<uint8_t>((out[6] & 0x0Fu) | 0x30u); // UUID v3
	out[8] = static_cast<uint8_t>((out[8] & 0x3Fu) | 0x80u); // RFC 4122 variant
}

enum class MetaSer
{
	Unknown,
	Byte,
	Int,
	Long,
	Float,
	String,
	Component,
	OptComponent,
	ItemStack,
	Boolean,
	Rotations,
	BlockPos,
	OptBlockPos,
	Direction,
	OptUuid,
	BlockState,
	OptBlockState,
	CompoundTag,
	Particle,
	Particles,
	VillagerData,
	OptUInt,
	Pose,
	OptGlobalPos,
	VarIntSimple,
	Vector3,
	Quaternion,
};

// Exact EntityDataSerializers ID map across 1.13 (393) .. 26.3 (777).
// Verified against PrismarineJS protocol.json (393..774) and javap on 26.2 server.jar (776).
MetaSer resolveMetaSerializer(int proto, int32_t ser)
{
	if (ser < 0)
		return MetaSer::Unknown;
	if (proto < 761) // 1.13 - 1.19.2 (no LONG at 2)
	{
		switch (ser)
		{
		case 0: return MetaSer::Byte;
		case 1: return MetaSer::Int;
		case 2: return MetaSer::Float;
		case 3: return MetaSer::String;
		case 4: return MetaSer::Component;
		case 5: return MetaSer::OptComponent;
		case 6: return MetaSer::ItemStack;
		case 7: return MetaSer::Boolean;
		case 8: return MetaSer::Rotations;
		case 9: return MetaSer::BlockPos;
		case 10: return MetaSer::OptBlockPos;
		case 11: return MetaSer::Direction;
		case 12: return MetaSer::OptUuid;
		case 13: return MetaSer::BlockState;
		case 14: return MetaSer::CompoundTag;
		case 15: return MetaSer::Particle;
		case 16: return (proto >= 477) ? MetaSer::VillagerData : MetaSer::Unknown;
		case 17: return (proto >= 477) ? MetaSer::OptUInt : MetaSer::Unknown;
		case 18: return (proto >= 477) ? MetaSer::Pose : MetaSer::Unknown;
		case 19: return (proto >= 759) ? MetaSer::VarIntSimple : MetaSer::Unknown; // CatVariant
		case 20: return (proto >= 759) ? MetaSer::VarIntSimple : MetaSer::Unknown; // FrogVariant
		case 21: return (proto >= 759) ? MetaSer::OptGlobalPos : MetaSer::Unknown;
		case 22: return (proto >= 759) ? MetaSer::VarIntSimple : MetaSer::Unknown; // PaintingVariant
		default: return MetaSer::Unknown;
		}
	}
	// 1.19.3+ (761+): LONG inserted at 2.
	switch (ser)
	{
	case 0: return MetaSer::Byte;
	case 1: return MetaSer::Int;
	case 2: return MetaSer::Long;
	case 3: return MetaSer::Float;
	case 4: return MetaSer::String;
	case 5: return MetaSer::Component;
	case 6: return MetaSer::OptComponent;
	case 7: return MetaSer::ItemStack;
	case 8: return MetaSer::Boolean;
	case 9: return MetaSer::Rotations;
	case 10: return MetaSer::BlockPos;
	case 11: return MetaSer::OptBlockPos;
	case 12: return MetaSer::Direction;
	case 13: return MetaSer::OptUuid;
	case 14: return MetaSer::BlockState;
	default: break;
	}
	if (proto == 761) // 1.19.3
	{
		switch (ser)
		{
		case 15: return MetaSer::CompoundTag;
		case 16: return MetaSer::Particle;
		case 17: return MetaSer::VillagerData;
		case 18: return MetaSer::OptUInt;
		case 19: return MetaSer::Pose;
		case 20: case 21: case 23: return MetaSer::VarIntSimple;
		case 22: return MetaSer::OptGlobalPos;
		default: return MetaSer::Unknown;
		}
	}
	if (proto <= 765) // 1.19.4 - 1.20.4: OPT_BLOCK_STATE at 15
	{
		switch (ser)
		{
		case 15: return MetaSer::OptBlockState;
		case 16: return MetaSer::CompoundTag;
		case 17: return MetaSer::Particle;
		case 18: return MetaSer::VillagerData;
		case 19: return MetaSer::OptUInt;
		case 20: return MetaSer::Pose;
		case 21: case 22: case 24: case 25: return MetaSer::VarIntSimple;
		case 23: return MetaSer::OptGlobalPos;
		case 26: return MetaSer::Vector3;
		case 27: return MetaSer::Quaternion;
		default: return MetaSer::Unknown;
		}
	}
	if (proto <= 769) // 1.20.5 - 1.21.4: PARTICLES list at 18
	{
		switch (ser)
		{
		case 15: return MetaSer::OptBlockState;
		case 16: return MetaSer::CompoundTag;
		case 17: return MetaSer::Particle;
		case 18: return MetaSer::Particles;
		case 19: return MetaSer::VillagerData;
		case 20: return MetaSer::OptUInt;
		case 21: return MetaSer::Pose;
		case 22: case 24: case 27: case 28: return MetaSer::VarIntSimple;
		case 25: return MetaSer::OptGlobalPos;
		case 29: return MetaSer::Vector3;
		case 30: return MetaSer::Quaternion;
		default: return MetaSer::Unknown;
		}
	}
	// 1.21.5 - 26.3 (770..777): COMPOUND_TAG removed at 16 (verified via javap on 26.2).
	switch (ser)
	{
	case 15: return MetaSer::OptBlockState;
	case 16: return MetaSer::Particle;
	case 17: return MetaSer::Particles;
	case 18: return MetaSer::VillagerData;
	case 19: return MetaSer::OptUInt;
	case 20: return MetaSer::Pose;
	default: return MetaSer::Unknown;
	}
}

// 1.21.9+ (773+) Vec3.LP_STREAM_CODEC (verified via javap on 26.2 net.minecraft.network.LpVec3::read):
// 0x00 = Vec3.ZERO; otherwise b0 + b1 + u32 (6 bytes) + optional VarInt scale continuation if (b0 & 4).
bool readLpVec3(ByteCursor &c, double &vx, double &vy, double &vz)
{
	const uint8_t b0 = c.u8();
	if (!c.ok)
		return false;
	if (b0 == 0)
	{
		vx = vy = vz = 0.0;
		return true;
	}
	const uint8_t b1 = c.u8();
	const uint32_t hi = c.u32();
	if (!c.ok)
		return false;
	const uint64_t packed = (static_cast<uint64_t>(hi) << 16) |
	                        (static_cast<uint64_t>(b1) << 8) |
	                        static_cast<uint64_t>(b0);
	uint64_t scale = static_cast<uint64_t>(b0 & 3u);
	if ((b0 & 4u) != 0)
	{
		const uint32_t extra = static_cast<uint32_t>(c.varint());
		if (!c.ok)
			return false;
		scale |= static_cast<uint64_t>(extra) << 2;
	}
	auto unpack = [](uint64_t bits) -> double {
		const double q = static_cast<double>(std::min<uint64_t>(bits & 32767ull, 32766ull));
		return (q * 2.0) / 32766.0 - 1.0;
	};
	const double s = static_cast<double>(scale);
	vx = unpack(packed >> 3) * s;
	vy = unpack(packed >> 18) * s;
	vz = unpack(packed >> 33) * s;
	return true;
}

void skipLpVec3(ByteCursor &c)
{
	double vx = 0.0, vy = 0.0, vz = 0.0;
	(void)readLpVec3(c, vx, vy, vz);
}

void skipVarLong(ByteCursor &c)
{
	for (int i = 0; i < 10 && c.ok; ++i)
	{
		const uint8_t b = c.u8();
		if ((b & 0x80u) == 0)
			return;
	}
	c.ok = false;
}

bool skipEntityMetadataValue(ByteCursor &c, MetaSer kind, int proto)
{
	switch (kind)
	{
	case MetaSer::Byte:
	case MetaSer::Boolean:
		(void)c.u8();
		return c.ok;
	case MetaSer::Int:
	case MetaSer::Direction:
	case MetaSer::BlockState:
	case MetaSer::OptBlockState:
	case MetaSer::OptUInt:
	case MetaSer::Pose:
	case MetaSer::VarIntSimple:
		(void)c.varint();
		return c.ok;
	case MetaSer::Long:
		skipVarLong(c);
		return c.ok;
	case MetaSer::Float:
		(void)c.f32();
		return c.ok;
	case MetaSer::String:
		(void)c.utf8String();
		return c.ok;
	case MetaSer::Component:
		return (proto >= 765) ? skipJavaNbtRoot(c, false) : (void(c.utf8String()), c.ok);
	case MetaSer::OptComponent:
		if (c.u8() == 0) return c.ok;
		return (proto >= 765) ? skipJavaNbtRoot(c, false) : (void(c.utf8String()), c.ok);
	case MetaSer::Rotations:
	case MetaSer::Vector3:
		(void)c.f32(); (void)c.f32(); (void)c.f32();
		return c.ok;
	case MetaSer::Quaternion:
		(void)c.f32(); (void)c.f32(); (void)c.f32(); (void)c.f32();
		return c.ok;
	case MetaSer::BlockPos:
		(void)c.i64();
		return c.ok;
	case MetaSer::OptBlockPos:
		if (c.u8() != 0) (void)c.i64();
		return c.ok;
	case MetaSer::OptUuid:
		if (c.u8() != 0)
		{
			uint8_t u[16];
			if (!c.bytes(u, 16)) return false;
		}
		return c.ok;
	case MetaSer::CompoundTag:
		return skipJavaNbtRoot(c, proto < 764);
	case MetaSer::Particles:
	{
		// Empty list (0 active potion particles on normal mobs) is a single 0x00 VarInt.
		const int32_t cnt = c.varint();
		return c.ok && cnt == 0;
	}
	case MetaSer::VillagerData:
		(void)c.varint(); (void)c.varint(); (void)c.varint();
		return c.ok;
	case MetaSer::OptGlobalPos:
		if (c.u8() != 0)
		{
			(void)c.utf8String();
			(void)c.i64();
		}
		return c.ok;
	default:
		return false;
	}
}

inline void dw61Byte(ByteWriter &w, uint8_t slot, int8_t val)
{
	w.u8(static_cast<uint8_t>((0u << 5) | (slot & 0x1Fu)));
	w.i8(val);
}

inline void dw61Int(ByteWriter &w, uint8_t slot, int32_t val)
{
	w.u8(static_cast<uint8_t>((2u << 5) | (slot & 0x1Fu)));
	w.i32(val);
}

inline void dw61Float(ByteWriter &w, uint8_t slot, float val)
{
	w.u8(static_cast<uint8_t>((3u << 5) | (slot & 0x1Fu)));
	w.f32(val);
}

inline void dw61String(ByteWriter &w, uint8_t slot, const std::string &s)
{
	w.u8(static_cast<uint8_t>((4u << 5) | (slot & 0x1Fu)));
	w.str16BE(truncateUtf8Safe(s, 64));
}

inline void dw61ItemStack(ByteWriter &w, uint8_t slot, int16_t id, int8_t cnt, int16_t dmg)
{
	w.u8(static_cast<uint8_t>((5u << 5) | (slot & 0x1Fu)));
	if (id < 0 || cnt <= 0)
	{
		w.i16(-1);
		return;
	}
	w.i16(id);
	w.i8(cnt);
	w.i16(dmg);
	w.i16(-1); // Protocol 61 ItemStack always ends with NBT length short (-1 = no NBT)
}

inline int32_t modernDirToHangingDir152(int32_t modernDir)
{
	// Modern Direction 3D data value: 0=Down, 1=Up, 2=North, 3=South, 4=West, 5=East
	// Native 1.5.2 EntityHanging direction: 0=South, 1=West, 2=North, 3=East
	switch (modernDir)
	{
	case 2: return 2;
	case 3: return 0;
	case 4: return 1;
	case 5: return 3;
	default: return 0;
	}
}

inline bool isAgeableNativeMob(uint8_t nativeId)
{
	switch (nativeId)
	{
	case 90: case 91: case 92: case 93: case 95: case 96: case 98:
	case 107: case 111: case 120:
		return true;
	default:
		return false;
	}
}

inline int32_t modernVillagerProfToNative152(int32_t prof)
{
	// Modern minecraft:villager_profession: 0=none, 1=armorer, 2=butcher, 3=cartographer,
	// 4=cleric, 5=farmer, 6=fisherman, 7=fletcher, 8=leatherworker, 9=librarian,
	// 10=mason, 11=nitwit, 12=shepherd, 13=toolsmith, 14=weaponsmith.
	// Native 1.5.2 EntityVillager professions: 0=farmer, 1=librarian, 2=priest, 3=smith, 4=butcher.
	switch (prof)
	{
	case 1: case 13: case 14: return 3; // smith
	case 2: case 8: return 4;           // butcher
	case 3: case 9: return 1;           // librarian
	case 4: return 2;                   // priest
	default: return 0;                  // farmer
	}
}

bool skipSlotComponents1205(ByteCursor &c, int32_t addCount, int32_t removeCount, int proto)
{
	// Best-effort skip of 1.20.5+ Data Components; returns false on unknown/complex component.
	(void)proto;
	if (addCount < 0 || addCount > 64 || removeCount < 0 || removeCount > 64)
		return false;
	for (int32_t i = 0; i < addCount; ++i)
	{
		const int32_t compId = c.varint();
		if (!c.ok) return false;
		// Most common vanilla components:
		// 0: custom_data (Tag), 1: max_stack_size (VarInt), 2: max_damage (VarInt),
		// 3: damage (VarInt), 4: unbreakable (bool if <1.21.5 else unit),
		// 5: custom_name (nameless Tag >=1.20.5), 6: item_name (Tag), 8: rarity (VarInt),
		// 15: repair_cost (VarInt), 16: creative_slot_lock (unit)
		switch (compId)
		{
		case 0: // custom_data CompoundTag (anonymous NBT)
		case 5: // custom_name ComponentTag
		case 6: // item_name ComponentTag
			if (!skipJavaNbtRoot(c, false)) return false;
			break;
		case 1:
		case 2:
		case 3:
		case 8:
		case 15:
			(void)c.varint();
			if (!c.ok) return false;
			break;
		case 4:
			if (proto < 770) (void)c.u8(); // unbreakable show_in_tooltip removed in 1.21.5
			if (!c.ok) return false;
			break;
		default:
			return false;
		}
	}
	for (int32_t i = 0; i < removeCount; ++i)
	{
		(void)c.varint();
		if (!c.ok) return false;
	}
	return c.ok;
}

} // namespace

ModernJavaAdapter::ModernJavaAdapter(int targetProto, const std::string &host, int port,
                                     const std::string &explicitPakPath)
    : targetProto_(targetProto)
    , host_(host.empty() ? "127.0.0.1" : host)
    , port_(port > 0 ? port : 25565)
    , explicitPakPath_(explicitPakPath)
{
}

ModernJavaAdapter::~ModernJavaAdapter() = default;

ProtocolCapabilities ModernJavaAdapter::capabilities() const
{
	return capabilitiesForProtocol(targetProto_);
}

bool ModernJavaAdapter::pollEncryptionActivated()
{
	if (!encryptionActivated_.load(std::memory_order_acquire) ||
	    encryptionActivationConsumed_.load(std::memory_order_acquire))
		return false;
	encryptionActivationConsumed_.store(true, std::memory_order_release);
	return true;
}

void ModernJavaAdapter::pushNative61(uint8_t id, const std::vector<uint8_t> &payload)
{
	decodeWire61Packet(id, payload.data(), payload.size(), pendingNative_);
}

void ModernJavaAdapter::pushKick(const std::string &msg)
{
	ByteWriter w;
	w.str16BE(truncateUtf8Safe(msg.empty() ? "Disconnected" : msg, 180));
	pushNative61(255, w.buf);
}

void ModernJavaAdapter::trackEntitySpawn(int32_t eid, double x, double y, double z,
                                         int8_t yaw, int8_t pitch, bool spawned, bool skip)
{
	// Keep trackedEntities_ bounded on long sessions even if a server leaks IDs.
	if (trackedEntities_.size() >= 4096)
		trackedEntities_.clear();
	TrackedEntity te{};
	te.x4096 = static_cast<int64_t>(std::llround(x * 4096.0));
	te.y4096 = static_cast<int64_t>(std::llround(y * 4096.0));
	te.z4096 = static_cast<int64_t>(std::llround(z * 4096.0));
	te.sentX32 = static_cast<int32_t>(std::floor(x * 32.0));
	te.sentY32 = static_cast<int32_t>(std::floor(std::max(0.0, std::min(255.0, y)) * 32.0));
	te.sentZ32 = static_cast<int32_t>(std::floor(z * 32.0));
	te.yaw = yaw;
	te.pitch = pitch;
	te.spawned = spawned;
	te.skip = skip;
	trackedEntities_[eid] = te;
}

void ModernJavaAdapter::emitHorseFlags(int32_t eid, ByteWriter &out, const HorseState &hs) const
{
	(void)eid;
	// 1.21.5+ keeps the saddle in its own equipment slot; 1.6.4 has it in the flags.
	const uint8_t modern = static_cast<uint8_t>(hs.flags | (hs.saddleEquip ? 0x04u : 0u));
	dw61Int(out, protocol::horsewire::kSlotFlags, protocol::horsewire::flagsFromModern(modern, hs.chested));
}

void ModernJavaAdapter::emitEntityRelativeMove(int32_t eid, TrackedEntity &te,
                                               int16_t dx4096, int16_t dy4096, int16_t dz4096,
                                               bool hasRot, int8_t yaw, int8_t pitch)
{
	te.x4096 += static_cast<int64_t>(dx4096);
	te.y4096 += static_cast<int64_t>(dy4096);
	te.z4096 += static_cast<int64_t>(dz4096);
	if (hasRot)
	{
		te.yaw = yaw;
		te.pitch = pitch;
	}
	if (!te.spawned)
		return;
	if (selfVehicleDriven_ && eid == selfVehicle_.load(std::memory_order_relaxed))
	{
		// This client drives the mount (Packet::clientDrivesVehicle): the server only echoes
		// our Vehicle Move, late, and applying it would rubber-band the horse back.
		te.sentX32 = static_cast<int32_t>(te.x4096 >> 7);
		te.sentY32 = std::max<int32_t>(0, std::min<int32_t>(255 * 32, static_cast<int32_t>(te.y4096 >> 7)));
		te.sentZ32 = static_cast<int32_t>(te.z4096 >> 7);
		return;
	}

	// Exact floor division by 128 (= 4096 / 32) avoids cumulative rounding drift.
	const int32_t nx32 = static_cast<int32_t>(te.x4096 >> 7);
	const int32_t rawY32 = static_cast<int32_t>(te.y4096 >> 7);
	const int32_t ny32 = std::max<int32_t>(0, std::min<int32_t>(255 * 32, rawY32));
	const int32_t nz32 = static_cast<int32_t>(te.z4096 >> 7);
	const int32_t ddx = nx32 - te.sentX32;
	const int32_t ddy = ny32 - te.sentY32;
	const int32_t ddz = nz32 - te.sentZ32;

	if (ddx < -128 || ddx > 127 || ddy < -128 || ddy > 127 || ddz < -128 || ddz > 127)
	{
		te.sentX32 = nx32;
		te.sentY32 = ny32;
		te.sentZ32 = nz32;
		auto pkt = std::make_unique<Packet34EntityTeleport>();
		pkt->entityId = eid;
		pkt->xPosition = nx32;
		pkt->yPosition = ny32;
		pkt->zPosition = nz32;
		pkt->yaw = static_cast<byte_t>(te.yaw);
		pkt->pitch = static_cast<byte_t>(te.pitch);
		pendingNative_.push_back(std::move(pkt));
		return;
	}

	te.sentX32 = nx32;
	te.sentY32 = ny32;
	te.sentZ32 = nz32;
	if (hasRot)
	{
		auto pkt = std::make_unique<Packet33RelEntityMoveLook>();
		pkt->entityId = eid;
		pkt->xPosition = static_cast<byte_t>(ddx);
		pkt->yPosition = static_cast<byte_t>(ddy);
		pkt->zPosition = static_cast<byte_t>(ddz);
		pkt->yaw = static_cast<byte_t>(te.yaw);
		pkt->pitch = static_cast<byte_t>(te.pitch);
		pkt->rotating = true;
		pendingNative_.push_back(std::move(pkt));
	}
	else if (ddx != 0 || ddy != 0 || ddz != 0)
	{
		auto pkt = std::make_unique<Packet31RelEntityMove>();
		pkt->entityId = eid;
		pkt->xPosition = static_cast<byte_t>(ddx);
		pkt->yPosition = static_cast<byte_t>(ddy);
		pkt->zPosition = static_cast<byte_t>(ddz);
		pkt->rotating = false;
		pendingNative_.push_back(std::move(pkt));
	}
}

void ModernJavaAdapter::emitEntityTeleport(int32_t eid, TrackedEntity &te)
{
	if (!te.spawned)
		return;
	if (selfVehicleDriven_ && eid == selfVehicle_.load(std::memory_order_relaxed))
		return; // driven by this client, see emitEntityRelativeMove
	const int32_t nx32 = static_cast<int32_t>(te.x4096 >> 7);
	const int32_t rawY32 = static_cast<int32_t>(te.y4096 >> 7);
	const int32_t ny32 = std::max<int32_t>(0, std::min<int32_t>(255 * 32, rawY32));
	const int32_t nz32 = static_cast<int32_t>(te.z4096 >> 7);
	te.sentX32 = nx32;
	te.sentY32 = ny32;
	te.sentZ32 = nz32;
	auto pkt = std::make_unique<Packet34EntityTeleport>();
	pkt->entityId = eid;
	pkt->xPosition = nx32;
	pkt->yPosition = ny32;
	pkt->zPosition = nz32;
	pkt->yaw = static_cast<byte_t>(te.yaw);
	pkt->pitch = static_cast<byte_t>(te.pitch);
	pendingNative_.push_back(std::move(pkt));
}

void ModernJavaAdapter::emitEntityVelocity(int32_t eid, int16_t vx, int16_t vy, int16_t vz)
{
	if (selfVehicleDriven_ && eid == selfVehicle_.load(std::memory_order_relaxed))
		return;
	auto pkt = std::make_unique<Packet28EntityVelocity>();
	pkt->entityId = eid;
	pkt->motionX = vx;
	pkt->motionY = vy;
	pkt->motionZ = vz;
	pendingNative_.push_back(std::move(pkt));
}

void ModernJavaAdapter::emitEntityStatus(int32_t eid, int8_t status)
{
	auto pkt = std::make_unique<Packet38EntityStatus>();
	pkt->entityId = eid;
	pkt->entityStatus = static_cast<byte_t>(status);
	pendingNative_.push_back(std::move(pkt));
}

void ModernJavaAdapter::emitEntityHurtDedup(int32_t eid)
{
	// 1.19.4+ servers send both hurt_animation and damage_event for the same hit;
	// deduplicate within 100ms (Minecraft hurt invulnerability is 500ms) so the client
	// plays the red hurt flash and hit sound exactly once per hit.
	const int64_t nowMs = steadyNowMs();
	if (eid == entityId_.load(std::memory_order_acquire))
	{
		if (nowMs - selfLastHurtMs_ < 100)
			return;
		selfLastHurtMs_ = nowMs;
		emitEntityStatus(eid, 2);
		return;
	}
	const auto it = trackedEntities_.find(eid);
	if (it == trackedEntities_.end() || it->second.skip || !it->second.spawned)
		return;
	if (nowMs - it->second.lastHurtMs < 100)
		return;
	it->second.lastHurtMs = nowMs;
	emitEntityStatus(eid, 2);
}

void ModernJavaAdapter::ensureTableLoaded()
{
	if (!table_.isLoaded())
		(void)table_.loadJava(targetProto_, explicitPakPath_);
}

DimensionBounds ModernJavaAdapter::resolveDimBoundsByName(const std::string &name) const
{
	auto it = dimByName_.find(name);
	if (it != dimByName_.end())
		return it->second;
	if (!name.empty() && name.find(':') == std::string::npos)
	{
		it = dimByName_.find("minecraft:" + name);
		if (it != dimByName_.end())
			return it->second;
	}
	if (name.find("nether") != std::string::npos)
		return {0, 128, -1};
	if (name.find("end") != std::string::npos)
		return {0, 256, 1};
	if (targetProto_ >= 757)
		return {-64, 384, 0};
	return {0, 256, 0};
}

DimensionBounds ModernJavaAdapter::resolveDimBoundsById(int32_t idx, const std::string &name) const
{
	if (idx >= 0 && static_cast<std::size_t>(idx) < dimByIndex_.size())
		return dimByIndex_[static_cast<std::size_t>(idx)];
	return resolveDimBoundsByName(name);
}

bool ModernJavaAdapter::readWireSlot(ByteCursor &c, int32_t &itemIdOut, int8_t &countOut,
                                     int16_t &damageOut)
{
	itemIdOut = -1;
	countOut = 0;
	damageOut = 0;

	if (targetProto_ >= 766) // 1.20.5+: VarInt count, if >0: VarInt id, VarInt addCount, VarInt remCount
	{
		const int32_t count = c.varint();
		if (!c.ok) return false;
		if (count <= 0) return true;
		itemIdOut = c.varint();
		countOut = static_cast<int8_t>(std::max<int32_t>(1, std::min<int32_t>(64, count)));
		const int32_t addCount = c.varint();
		const int32_t remCount = c.varint();
		if (!c.ok) return false;
		if (addCount > 0 || remCount > 0)
		{
			if (!skipSlotComponents1205(c, addCount, remCount, targetProto_))
				return false;
		}
		return true;
	}

	if (targetProto_ >= 404) // 1.13.2 - 1.20.4: bool present, VarInt id, i8 count, NBT
	{
		const bool present = c.u8() != 0;
		if (!c.ok) return false;
		if (!present) return true;
		itemIdOut = c.varint();
		countOut = c.i8();
		if (!c.ok) return false;
		return skipJavaNbtRoot(c, targetProto_ < 764);
	}

	// 1.13 (393..401): i16 itemId (-1 empty), i8 count, named NBT
	const int16_t sid = c.i16();
	if (!c.ok) return false;
	if (sid < 0) return true;
	itemIdOut = sid;
	countOut = c.i8();
	return c.ok && skipJavaNbtRoot(c, true);
}

// The .ocproto tables fold every spawn egg into the pig egg and name some items by their block:
// ModernWireFixes.h puts the right one back (creative eggs were all bats on 1.14.4, user 29-12).
static OcProtoItem withWireFix(int proto, int32_t wireId, OcProtoItem it)
{
	if (const protocol::wirefix::ModernWireFix *r = protocol::wirefix::nativeFor(proto, wireId, it.id))
	{
		it.id = r->nativeId;
		it.damage = r->damage;
	}
	return it;
}

OcProtoItem ModernJavaAdapter::mapWireItem(int32_t wireItemId) const
{
	// Items the 1.6.4 engine has (lead, name tag, horse armour, hay, carpets, clay, horse
	// eggs...) first: the pak's .ocproto tables were made for 1.5.2 and downgrade them
	// (the lead showed up as string).
	if (const protocol::ModernItem164 *m = protocol::findModernItem164(targetProto_, wireItemId))
	{
		OcProtoItem it;
		it.id = m->nativeId;
		it.damage = m->damage;
		return it;
	}
	return withWireFix(targetProto_, wireItemId, table_.mapItem(wireItemId));
}

void ModernJavaAdapter::emitNativeSlot(int32_t wireItemId, int8_t count, int16_t damage,
                                       ByteWriter &out) const
{
	if (wireItemId < 0 || count <= 0)
	{
		out.i16(-1);
		return;
	}
	OcProtoItem mapped = mapWireItem(wireItemId);
	if (!nativeItemExistsSafe(mapped.id))
		mapped = {1, 0};
	out.i16(mapped.id);
	out.i8(count);
	out.i16(mapped.damage != 0 ? mapped.damage : damage);
	// Java 1.5.2 (proto 61): ItemStack always carries an NBT length short (-1 = no NBT).
	out.i16(-1);
}

bool ModernJavaAdapter::skipNativeSlot(ByteCursor &c) const
{
	const int16_t nid = c.i16();
	if (!c.ok) return false;
	if (nid < 0) return true;
	(void)c.i8();  // count
	(void)c.i16(); // damage
	const int16_t nbtLen = c.i16(); // proto 61: always present
	if (!c.ok) return false;
	if (nbtLen > 0)
	{
		if (!c.need(static_cast<std::size_t>(nbtLen))) return false;
		c.p += nbtLen;
		c.left -= static_cast<std::size_t>(nbtLen);
	}
	return c.ok;
}

bool ModernJavaAdapter::writeNativeSlotToWire(ByteCursor &c, ByteWriter &out) const
{
	const int16_t nid = c.i16();
	if (!c.ok) return false;
	if (nid < 0)
	{
		if (targetProto_ >= 766) out.varint(0);
		else if (targetProto_ >= 404) out.u8(0);
		else out.i16(-1);
		return true;
	}
	const int8_t cnt = c.i8();
	const int16_t dmg = c.i16();
	const int16_t nbtLen = c.i16(); // proto 61: always present
	if (!c.ok) return false;
	if (nbtLen > 0)
	{
		if (!c.need(static_cast<std::size_t>(nbtLen))) return false;
		c.p += nbtLen;
		c.left -= static_cast<std::size_t>(nbtLen);
	}
	// Best-effort reverse lookup of native item: stick/stone safe or direct pass if id matches;
	// the 1.6.4 items of ModernItems164 (lead, horse armour, carpets...) map back exactly.
	// 423, our spawner minecart, is no Java item: a plain minecart.
	int32_t wireId = protocol::wirefix::wireFor(targetProto_, nid, dmg);
	if (wireId < 0)
		wireId = protocol::findModernWireItem164(targetProto_, nid, dmg);
	if (wireId < 0 && nid == 423)
		wireId = table_.findWireItem(328, 0);
	if (wireId < 0 && nid != 383)
		wireId = protocol::findModernWireItem164(targetProto_, nid, 0);
	// Everything else through the reverse of the .ocproto item table, the same table the
	// server's stacks come in through. Before, any id >= 256 went out as wire id 1 (stone) and
	// ids < 256 went out raw (a 1.6.4 block id is not a 1.13+ registry id): a creative drop of
	// apples landed on a 1.20.1 server as 3 stone (17-12), and every creative set-slot was
	// replaced by the server's echo with the wrong item.
	if (wireId < 0)
		wireId = table_.findWireItem(nid, dmg);
	if (wireId < 0)
		wireId = (nid < 256) ? static_cast<int32_t>(nid) : 1;
	if (targetProto_ >= 766)
	{
		out.varint(cnt);
		out.varint(wireId);
		out.varint(0);
		out.varint(0);
	}
	else if (targetProto_ >= 404)
	{
		out.u8(1);
		out.varint(wireId);
		out.i8(cnt);
		out.u8(0); // TAG_End
	}
	else
	{
		out.i16(static_cast<int16_t>(wireId));
		out.i8(cnt);
		out.u8(0);
	}
	return true;
}

void ModernJavaAdapter::writeTranslated(Packet *packet, std::ostream &os)
{
	if (packet == nullptr)
		return;
	const int_t pid = packet->getPacketId();
	const int curStage = stage_.load(std::memory_order_acquire);
	if (curStage == static_cast<int>(Stage::Idle))
	{
		if (pid == 2) // Packet2ClientProtocol (proto 61)
		{
			auto *cp = static_cast<Packet2ClientProtocol *>(packet);
			const std::string rawUser = cp->username;
			const std::size_t semi = rawUser.find(';');
			username_ = (semi != std::string::npos) ? rawUser.substr(0, semi) : rawUser;
			if (username_.empty()) username_ = "Player";
			ensureTableLoaded();

			ByteWriter hs;
			hs.varint(targetProto_);
			hs.utf8String(host_);
			hs.u16(static_cast<uint16_t>(port_));
			hs.varint(2); // Login
			if (!writeNettyFrame(os, -1, 0x00, hs.buf.data(), hs.buf.size()))
				throw std::runtime_error("ModernJava handshake write failed");

			ByteWriter ls;
			ls.utf8String(truncateUtf8Safe(username_, 16));
			if (targetProto_ >= 764) // 1.20.2+: mandatory 16-byte UUID
			{
				uint8_t u[16] = {};
				buildPlayerLoginUuid(truncateUtf8Safe(username_, 16), u);
				ls.bytes(u, 16);
			}
			else if (targetProto_ >= 761) // 1.19.3..1.20.1
			{
				ls.u8(0); // hasPlayerUuid = false
			}
			else if (targetProto_ >= 759) // 1.19..1.19.2
			{
				ls.u8(0); // hasSigData = false
				if (targetProto_ >= 760)
					ls.u8(0); // hasUuid = false
			}
			if (!writeNettyFrame(os, -1, 0x00, ls.buf.data(), ls.buf.size(), true))
				throw std::runtime_error("ModernJava LoginStart write failed");

			stage_.store(static_cast<int>(Stage::Login), std::memory_order_release);
		}
		return;
	}

	if (curStage != static_cast<int>(Stage::Play))
		return;

	// Proto-61 client packets that do not map to modern Play serverbound frames.
	if (pid == 203 || pid == 204 || pid == 252)
		return;
	if (pid == 205)
	{
		// Packet205ClientCommand: 0 = initial login ready (already handled), 1 = respawn.
		auto *cc = static_cast<Packet205ClientCommand *>(packet);
		if (cc->forceRespawn != 1)
			return;
	}

	uint8_t nativeId = 0;
	std::vector<uint8_t> rawPayload;
	if (!encodePacket61ToWire61(packet, nativeId, rawPayload))
		return;
	writePlay(nativeId, rawPayload.data(), rawPayload.size(), os);
}

std::unique_ptr<Packet> ModernJavaAdapter::readTranslated(std::istream &is, std::ostream &os)
{
	while (pendingNative_.empty())
	{
		uint32_t wireId = 0;
		std::vector<uint8_t> payload;
		const int thresh = compressionThreshold_.load(std::memory_order_acquire);
		if (!readNettyFrame(is, thresh, wireId, payload))
			return nullptr;

		const int curStage = stage_.load(std::memory_order_acquire);
		if (curStage == static_cast<int>(Stage::Login))
		{
			handleLogin(wireId, payload.data(), payload.size(), os);
			// Yield immediately when AES-128-CFB8 was activated so NetworkManager
			// wraps cryptoInputStream_/cryptoOutputStream_ before reading the next frame.
			if (encryptionActivated_.load(std::memory_order_acquire) &&
			    !encryptionActivationConsumed_.load(std::memory_order_acquire))
				return nullptr;
		}
		else if (curStage == static_cast<int>(Stage::Configuration))
			handleConfiguration(wireId, payload.data(), payload.size(), os);
		else if (curStage == static_cast<int>(Stage::Play))
			handlePlay(wireId, payload.data(), payload.size(), os);
	}

	std::unique_ptr<Packet> out = std::move(pendingNative_.front());
	pendingNative_.pop_front();
	return out;
}

void ModernJavaAdapter::handleLogin(uint32_t id, const uint8_t *payload, std::size_t len,
                                    std::ostream &os)
{
	const int thresh = compressionThreshold_.load(std::memory_order_acquire);
	ByteCursor c(payload, len);

	if (id == 0x00) // Disconnect
	{
		pushKick(chatJsonToLegacy(c.utf8String()));
		return;
	}
	if (id == 0x01) // EncryptionRequest
	{
		encryption_ = std::make_unique<EncryptionAdapter_189>();
		if (!encryption_->setupEncryption(c.p, c.left, false))
			throw std::runtime_error("Failed to process encryption request");

		bool shouldAuth = true;
		if (targetProto_ >= 766)
		{
			(void)c.utf8String(64);
			const int32_t pkLen = c.varint();
			if (pkLen > 0) c.skip(static_cast<std::size_t>(pkLen));
			const int32_t tkLen = c.varint();
			if (tkLen > 0) c.skip(static_cast<std::size_t>(tkLen));
			if (c.ok && c.left >= 1)
				shouldAuth = (c.u8() != 0);
		}

		if (shouldAuth)
		{
			if (!MicrosoftAccounts::hasAccount())
				throw std::runtime_error("Online-mode server requires signed-in Microsoft account");
			std::string errMsg;
			if (!MicrosoftAccounts::ensureFreshToken(errMsg) ||
			    !MicrosoftAccounts::joinServer(encryption_->sessionHash(), errMsg))
				throw std::runtime_error("Session joinServer failed: " + errMsg);
		}

		std::vector<uint8_t> resp = encryption_->encryptionResponse();
		if (targetProto_ >= 759 && targetProto_ < 761)
		{
			// 1.19..1.19.2 inserts u8 hasVerifyToken = 1 between encSecret and encToken
			ByteCursor rc(resp.data(), resp.size());
			const int32_t secLen = rc.varint();
			if (rc.ok && secLen >= 0 && rc.need(static_cast<std::size_t>(secLen)))
			{
				const std::size_t insertPos = static_cast<std::size_t>(rc.p - resp.data()) +
				                              static_cast<std::size_t>(secLen);
				resp.insert(resp.begin() + static_cast<std::ptrdiff_t>(insertPos), uint8_t(1));
			}
		}

		if (!writeNettyFrame(os, thresh, 0x01, resp.data(), resp.size(), true))
			throw std::runtime_error("EncryptionResponse write failed");

		encryptionActivated_.store(true, std::memory_order_release);
		return;
	}
	if (id == 0x02) // LoginSuccess -> transition to Configuration (>=764) or Play (<764)
	{
		if (targetProto_ >= 764)
		{
			(void)writeNettyFrame(os, thresh, 0x03, nullptr, 0, false); // LOGIN_ACKNOWLEDGED
			stage_.store(static_cast<int>(Stage::Configuration), std::memory_order_release);

			ByteWriter brand;
			brand.utf8String("minecraft:brand");
			brand.utf8String("vanilla");
			const uint32_t cfgCustomId = (targetProto_ >= 766) ? 0x02u : 0x01u;
			(void)writeNettyFrame(os, thresh, cfgCustomId, brand.buf.data(), brand.buf.size(), false);

			ByteWriter info;
			info.utf8String("en_us");
			info.i8(6); // view distance
			info.varint(0); // chat mode
			info.u8(1); // chat colors
			info.u8(0x7F); // skin parts
			info.varint(1); // main hand right
			info.u8(0); // text filtering
			info.u8(1); // allow server listings
			if (targetProto_ >= 768) info.varint(0); // particle status
			(void)writeNettyFrame(os, thresh, 0x00, info.buf.data(), info.buf.size(), true);
		}
		else
		{
			// Proto 61: empty Packet252SharedKey completes the client login handshake.
			ByteWriter hw; hw.i16(0); hw.i16(0);
			pushNative61(252, hw.buf);
			stage_.store(static_cast<int>(Stage::Play), std::memory_order_release);
		}
		return;
	}
	if (id == 0x03) // SetCompression
	{
		compressionThreshold_.store(c.varint(), std::memory_order_release);
		return;
	}
	if (id == 0x04) // LoginPluginRequest
	{
		const int32_t msgId = c.varint();
		(void)c.utf8String();
		ByteWriter resp;
		resp.varint(msgId);
		resp.u8(0); // Not understood
		(void)writeNettyFrame(os, thresh, 0x02, resp.buf.data(), resp.buf.size(), true);
		return;
	}
	if (id == 0x05 && targetProto_ >= 766) // CookieRequest (Login, 1.20.5+)
	{
		const std::string key = c.utf8String();
		if (c.ok && !key.empty())
		{
			ByteWriter resp;
			resp.utf8String(key);
			resp.u8(0); // hasPayload = false
			(void)writeNettyFrame(os, thresh, 0x04, resp.buf.data(), resp.buf.size(), true);
		}
	}
}

void ModernJavaAdapter::handleConfiguration(uint32_t id, const uint8_t *payload, std::size_t len,
                                            std::ostream &os)
{
	const ModernWireTable tbl = tableForModernProto(targetProto_);
	const int thresh = compressionThreshold_.load(std::memory_order_acquire);
	ByteCursor c(payload, len);

	if (tbl.cfgCookieRequest >= 0 && static_cast<int>(id) == tbl.cfgCookieRequest && tbl.sbCfgCookieResponse >= 0)
	{
		const std::string key = c.utf8String();
		if (c.ok && !key.empty())
		{
			ByteWriter resp;
			resp.utf8String(key);
			resp.u8(0);
			(void)writeNettyFrame(os, thresh, static_cast<uint32_t>(tbl.sbCfgCookieResponse),
			                      resp.buf.data(), resp.buf.size(), true);
		}
		return;
	}
	if (static_cast<int>(id) == tbl.cfgDisconnect)
	{
		const std::string reason = (targetProto_ >= 765)
		    ? extractJavaNbtTextComponent(c, false)
		    : chatJsonToLegacy(c.utf8String());
		pushKick(reason);
		return;
	}
	if (static_cast<int>(id) == tbl.cfgKeepAlive)
	{
		ByteWriter r; r.i64(c.i64());
		if (c.ok) (void)writeNettyFrame(os, thresh, tbl.sbCfgKeepAlive, r.buf.data(), r.buf.size(), true);
		return;
	}
	if (static_cast<int>(id) == tbl.cfgPing)
	{
		ByteWriter r; r.i32(c.i32());
		if (c.ok) (void)writeNettyFrame(os, thresh, tbl.sbCfgPong, r.buf.data(), r.buf.size(), true);
		return;
	}
	if (static_cast<int>(id) == tbl.cfgRegistryData)
	{
		if (targetProto_ >= 766) // 1.20.5+: String registryId, VarInt count, [String key, bool hasTag, optTag]
		{
			const std::string regId = c.utf8String();
			const int32_t count = c.varint();
			if (c.ok && count >= 0 && count <= 4096 &&
			    (regId == "minecraft:dimension_type" || regId == "dimension_type"))
			{
				dimByIndex_.clear();
				for (int32_t i = 0; i < count && c.ok; ++i)
				{
					const std::string key = c.utf8String();
					const bool hasTag = c.u8() != 0;
					DimensionBounds db = resolveDimBoundsByName(key);
					if (hasTag) (void)readJavaDimensionTag(c, false, db);
					dimByName_[key] = db;
					dimByIndex_.push_back(db);
				}
			}
		}
		else // 1.20.2 - 1.20.4: single nameless NBT RegistryCodec
		{
			(void)readJavaDimensionCodec(c, false, dimByName_);
		}
		return;
	}
	if (tbl.cfgKnownPacks >= 0 && static_cast<int>(id) == tbl.cfgKnownPacks)
	{
		// Reply 0 known packs so server sends full NBT dimension registry_data
		ByteWriter r; r.varint(0);
		(void)writeNettyFrame(os, thresh, tbl.sbCfgKnownPacks, r.buf.data(), r.buf.size(), true);
		return;
	}
	if (tbl.cfgResourcePack >= 0 && static_cast<int>(id) == tbl.cfgResourcePack)
	{
		if (targetProto_ >= 765)
		{
			uint8_t uuid[16];
			if (c.bytes(uuid, 16))
			{
				ByteWriter r; r.bytes(uuid, 16); r.varint(3); // accepted
				(void)writeNettyFrame(os, thresh, tbl.sbCfgResourcePack, r.buf.data(), r.buf.size(), true);
			}
		}
		else
		{
			ByteWriter r; r.varint(3);
			(void)writeNettyFrame(os, thresh, tbl.sbCfgResourcePack, r.buf.data(), r.buf.size(), true);
		}
		return;
	}
	if (tbl.cfgCodeOfConduct >= 0 && static_cast<int>(id) == tbl.cfgCodeOfConduct)
	{
		(void)writeNettyFrame(os, thresh, 9, nullptr, 0, true); // ACCEPT_CODE_OF_CONDUCT
		return;
	}
	if (static_cast<int>(id) == tbl.cfgFinish)
	{
		(void)writeNettyFrame(os, thresh, tbl.sbCfgFinish, nullptr, 0, true);
		ByteWriter hw; hw.i16(0); hw.i16(0);
		pushNative61(252, hw.buf);
		stage_.store(static_cast<int>(Stage::Play), std::memory_order_release);
		return;
	}
}

void ModernJavaAdapter::handlePlay(uint32_t id, const uint8_t *payload, std::size_t len,
                                   std::ostream &os)
{
	const ModernWireTable tbl = tableForModernProto(targetProto_);
	const int thresh = compressionThreshold_.load(std::memory_order_acquire);
	const int wid = static_cast<int>(id);
	ByteCursor c(payload, len);

	if (tbl.cbStartConfig >= 0 && wid == tbl.cbStartConfig)
	{
		if (tbl.sbConfigAck >= 0)
			(void)writeNettyFrame(os, thresh, static_cast<uint32_t>(tbl.sbConfigAck), nullptr, 0, true);
		stage_.store(static_cast<int>(Stage::Configuration), std::memory_order_release);
		return;
	}
	if (tbl.cbCookieRequest >= 0 && wid == tbl.cbCookieRequest && tbl.sbCookieResponse >= 0)
	{
		const std::string key = c.utf8String();
		if (c.ok && !key.empty())
		{
			ByteWriter r; r.utf8String(key); r.u8(0);
			(void)writeNettyFrame(os, thresh, static_cast<uint32_t>(tbl.sbCookieResponse), r.buf.data(), r.buf.size(), true);
		}
		return;
	}
	if (wid == tbl.cbKeepAlive)
	{
		ByteWriter r; r.i64(c.i64());
		if (c.ok) (void)writeNettyFrame(os, thresh, tbl.sbKeepAlive, r.buf.data(), r.buf.size(), true);
		return;
	}
	if (tbl.cbPing >= 0 && wid == tbl.cbPing)
	{
		ByteWriter r; r.i32(c.i32());
		if (c.ok && tbl.sbPong >= 0)
			(void)writeNettyFrame(os, thresh, tbl.sbPong, r.buf.data(), r.buf.size(), true);
		return;
	}
	if (tbl.cbChunkBatchFinished >= 0 && wid == tbl.cbChunkBatchFinished)
	{
		ByteWriter r; r.f32(20.0f);
		(void)writeNettyFrame(os, thresh, tbl.sbChunkBatchReceived, r.buf.data(), r.buf.size(), true);
		return;
	}
	if (wid == tbl.cbDisconnect)
	{
		const std::string reason = (targetProto_ >= 765)
		    ? extractJavaNbtTextComponent(c, false)
		    : chatJsonToLegacy(c.utf8String());
		pushKick(reason);
		return;
	}
	if (wid == tbl.cbJoinGame)
	{
		const int32_t eid = c.i32();
		uint8_t gm = 0;
		int32_t dim = 0;
		DimensionBounds bounds{targetProto_ >= 757 ? -64 : 0, targetProto_ >= 757 ? 384 : 256, 0};

		if (targetProto_ >= 764) // 1.20.2+: eid, bool hardcore, worlds, maxP, view, sim, red, resp, limCraft, dimType, worldName, seed, gm
		{
			(void)c.u8(); // hardcore
			const int32_t wc = c.varint();
			for (int32_t i = 0; i < wc && c.ok; ++i) (void)c.utf8String();
			(void)c.varint(); (void)c.varint(); (void)c.varint();
			(void)c.u8(); (void)c.u8(); (void)c.u8();
			if (targetProto_ >= 766)
			{
				const int32_t dimTypeId = c.varint();
				const std::string wname = c.utf8String();
				(void)c.i64();
				gm = static_cast<uint8_t>(c.u8() & 0x7);
				bounds = resolveDimBoundsById(dimTypeId, wname);
				dim = legacyDimFromString(wname);
			}
			else
			{
				const std::string dimType = c.utf8String();
				const std::string wname = c.utf8String();
				(void)c.i64();
				gm = static_cast<uint8_t>(c.u8() & 0x7);
				bounds = resolveDimBoundsByName(dimType);
				dim = legacyDimFromString(wname);
			}
		}
		else if (targetProto_ >= 751) // 1.16.2 - 1.20.1
		{
			(void)c.u8(); // hardcore
			gm = static_cast<uint8_t>(c.u8() & 0x7);
			(void)c.i8(); // prevGamemode
			const int32_t wc = c.varint();
			for (int32_t i = 0; i < wc && c.ok; ++i) (void)c.utf8String();
			(void)readJavaDimensionCodec(c, true, dimByName_);
			if (targetProto_ >= 759)
			{
				const std::string dimType = c.utf8String();
				const std::string wname = c.utf8String();
				bounds = resolveDimBoundsByName(dimType);
				dim = legacyDimFromString(wname);
			}
			else
			{
				(void)readJavaDimensionTag(c, true, bounds);
				const std::string wname = c.utf8String();
				dim = legacyDimFromString(wname);
			}
		}
		else if (targetProto_ >= 735) // 1.16 - 1.16.1
		{
			gm = static_cast<uint8_t>(c.u8() & 0x7);
			(void)c.u8();
			const int32_t wc = c.varint();
			for (int32_t i = 0; i < wc && c.ok; ++i) (void)c.utf8String();
			(void)skipJavaNbtRoot(c, true);
			const std::string dimType = c.utf8String();
			dim = legacyDimFromString(dimType);
		}
		else // 1.13 - 1.15.2
		{
			gm = static_cast<uint8_t>(c.u8() & 0x7);
			dim = c.i32();
		}

		if (!c.ok) return;
		currentMinY_ = bounds.minY;
		currentHeight_ = (bounds.height > 0 && bounds.height <= 4096) ? bounds.height : 256;
		entityId_.store(eid, std::memory_order_release);
		dimension_.store(dim, std::memory_order_release);
		{
			std::lock_guard<PlatformMutex> guard(stateLock_);
			openWindows_.clear();
			containerStateIds_.clear();
			entityMappings_.clear();
		}
		pendingObjects_.clear();
		trackedEntities_.clear();
		vehiclePassengers_.clear();
		horseStates_.clear();
		selfVehicle_.store(-1, std::memory_order_relaxed);
		selfVehicleDriven_ = false;
		selfLastHurtMs_ = 0;

		// Java 1.5.2 (proto 61) Packet1Login: no username, u8 mode, i8 dim, u8 diff, u8 height, u8 maxPlayers.
		ByteWriter w;
		w.i32(eid);
		w.str16BE("default");
		w.u8(gm == 1 ? 1 : 0);
		w.i8(static_cast<int8_t>(dim));
		w.u8(1);
		w.u8(128);
		w.u8(20);
		pushNative61(1, w.buf);

		if (targetProto_ < 764 && tbl.cbJoinGame >= 0)
		{
			if (tbl.sbCustomPayload >= 0)
			{
				ByteWriter brand;
				brand.utf8String("minecraft:brand");
				brand.utf8String("vanilla");
				(void)writeNettyFrame(os, thresh, static_cast<uint32_t>(tbl.sbCustomPayload),
				                      brand.buf.data(), brand.buf.size(), false);
			}
			// Send Play ClientInformation so pre-1.20.2 servers stream chunks immediately.
			if (tbl.sbClientInfo >= 0)
			{
				ByteWriter ci;
				ci.utf8String("en_us");
				ci.i8(6);
				ci.varint(0);
				ci.u8(1);
				ci.u8(0x7F);
				ci.varint(1);
				if (targetProto_ >= 755) ci.u8(0);
				if (targetProto_ >= 757) ci.u8(1);
				(void)writeNettyFrame(os, thresh, static_cast<uint32_t>(tbl.sbClientInfo),
				                      ci.buf.data(), ci.buf.size(), true);
			}
		}
		return;
	}
	if (wid == tbl.cbRespawn)
	{
		int32_t dim = 0;
		uint8_t gm = 0;
		DimensionBounds bounds{targetProto_ >= 757 ? -64 : 0, targetProto_ >= 757 ? 384 : 256, 0};
		if (targetProto_ >= 766)
		{
			const int32_t dimTypeId = c.varint();
			const std::string wname = c.utf8String();
			(void)c.i64();
			gm = static_cast<uint8_t>(c.u8() & 0x7);
			bounds = resolveDimBoundsById(dimTypeId, wname);
			dim = legacyDimFromString(wname);
		}
		else if (targetProto_ >= 759)
		{
			const std::string dimType = c.utf8String();
			const std::string wname = c.utf8String();
			(void)c.i64();
			gm = static_cast<uint8_t>(c.u8() & 0x7);
			bounds = resolveDimBoundsByName(dimType);
			dim = legacyDimFromString(wname);
		}
		else if (targetProto_ >= 751)
		{
			(void)readJavaDimensionTag(c, true, bounds);
			const std::string wname = c.utf8String();
			(void)c.i64();
			gm = static_cast<uint8_t>(c.u8() & 0x7);
			dim = legacyDimFromString(wname);
		}
		else if (targetProto_ >= 735)
		{
			const std::string dimType = c.utf8String();
			(void)c.utf8String();
			(void)c.i64();
			gm = static_cast<uint8_t>(c.u8() & 0x7);
			dim = legacyDimFromString(dimType);
		}
		else
		{
			dim = c.i32();
			if (targetProto_ >= 573) (void)c.i64();
			if (targetProto_ < 477) (void)c.u8();
			gm = static_cast<uint8_t>(c.u8() & 0x7);
		}
		if (!c.ok) return;
		currentMinY_ = bounds.minY;
		currentHeight_ = (bounds.height > 0 && bounds.height <= 4096) ? bounds.height : 256;
		dimension_.store(dim, std::memory_order_release);
		{
			std::lock_guard<PlatformMutex> guard(stateLock_);
			openWindows_.clear();
			containerStateIds_.clear();
			// Clear entities from the previous dimension so old EIDs cannot linger in entityMappings_.
			entityMappings_.clear();
		}
		pendingObjects_.clear();
		trackedEntities_.clear();
		vehiclePassengers_.clear();
		horseStates_.clear();
		selfVehicle_.store(-1, std::memory_order_relaxed);
		selfVehicleDriven_ = false;
		selfLastHurtMs_ = 0;

		ByteWriter w;
		w.i32(dim); w.u8(1); w.u8(gm == 1 ? 1 : 0); w.i16(256); w.str16BE("default");
		pushNative61(9, w.buf);
		return;
	}
	if (tbl.cbChat >= 0 && wid == tbl.cbChat)
	{
		const std::string txt = chatJsonToLegacy(c.utf8String());
		if (c.ok && !txt.empty())
		{
			ByteWriter w; w.str16BE(truncateUtf8Safe(txt, 119));
			pushNative61(3, w.buf);
		}
		return;
	}
	if ((tbl.cbSystemChat >= 0 && wid == tbl.cbSystemChat) ||
	    (tbl.cbDisguisedChat >= 0 && wid == tbl.cbDisguisedChat))
	{
		std::string txt;
		if (targetProto_ >= 765)
			txt = extractJavaNbtTextComponent(c, false);
		else
			txt = chatJsonToLegacy(c.utf8String());
		if (!txt.empty())
		{
			ByteWriter w; w.str16BE(truncateUtf8Safe(txt, 119));
			pushNative61(3, w.buf);
		}
		return;
	}
	{
		const GameEventIds ge = gameEventIdsForProto(targetProto_);
		if (static_cast<int>(wid) == ge.gameEvent)
		{
			const uint8_t reason = c.u8();
			const float value = c.f32();
			if (!c.ok) return;
			// 1.5.2 Packet70: 1 = start rain, 2 = stop rain, 3 = game mode, 6 = arrow hit.
			// Modern swapped the rain pair (1 = stop, 2 = start).
			int8_t outReason = -1;
			int8_t outMode = 0;
			if (reason == 1) outReason = 2;
			else if (reason == 2) outReason = 1;
			else if (reason == 3)
			{
				outReason = 3;
				const int mode = static_cast<int>(value);
				outMode = static_cast<int8_t>(mode == 3 ? 2 : (mode < 0 || mode > 2 ? 0 : mode)); // spectator -> adventure
			}
			else if (reason == 6) outReason = 6;
			if (outReason >= 0)
			{
				ByteWriter w; w.i8(outReason); w.i8(outMode);
				pushNative61(70, w.buf);
			}
			return;
		}
		if (static_cast<int>(wid) == ge.abilities)
		{
			// Same flag bits in both (1 invulnerable, 2 flying, 4 may fly, 8 instabuild);
			// 1.5.2 carries the two speeds as bytes scaled by 255.
			const uint8_t flags = c.u8();
			const float fly = c.f32();
			const float walk = c.f32();
			if (!c.ok) return;
			auto toByte = [](float v) { return static_cast<int8_t>(std::max(-128.0f, std::min(127.0f, v * 255.0f))); };
			ByteWriter w; w.u8(flags & 0x0Fu); w.i8(toByte(fly)); w.i8(toByte(walk));
			pushNative61(202, w.buf);
			return;
		}
	}
	if (wid == tbl.cbSetTime)
	{
		const int64_t worldAge = c.i64();
		const int64_t timeOfDay = c.i64();
		ByteWriter w; w.i64(worldAge); w.i64(timeOfDay);
		if (c.ok) pushNative61(4, w.buf);
		return;
	}
	if (wid == tbl.cbSpawnPos)
	{
		int32_t x = 0, y = 0, z = 0;
		if (targetProto_ >= 477) c.position114(x, y, z);
		else c.position18(x, y, z);
		y = std::max<int32_t>(0, std::min<int32_t>(255, y));
		if (!c.ok) return;
		ByteWriter w; w.i32(x); w.i32(y); w.i32(z);
		pushNative61(6, w.buf);
		return;
	}
	if (wid == tbl.cbSetHealth)
	{
		const float hp = c.f32();
		const int32_t food = c.varint();
		const float sat = c.f32();
		if (!c.ok) return;
		ByteWriter w;
		w.i16(static_cast<int16_t>(std::max(0.0f, std::min(20.0f, hp + 0.5f))));
		w.i16(static_cast<int16_t>(std::max<int32_t>(0, std::min<int32_t>(20, food))));
		w.f32(sat);
		pushNative61(8, w.buf);
		return;
	}
	if (wid == tbl.cbPlayerPos)
	{
		int32_t tpId = 0;
		double x = 0, y = 0, z = 0;
		float yaw = 0, pitch = 0;
		uint32_t flags = 0;
		if (targetProto_ >= 768) // 1.21.2+: VarInt tpId, f64 x,y,z, f64 dx,dy,dz, f32 yaw,pitch, i32 flags
		{
			tpId = c.varint();
			x = c.f64(); y = c.f64(); z = c.f64();
			(void)c.f64(); (void)c.f64(); (void)c.f64();
			yaw = c.f32(); pitch = c.f32();
			flags = static_cast<uint32_t>(c.i32());
		}
		else
		{
			x = c.f64(); y = c.f64(); z = c.f64();
			yaw = c.f32(); pitch = c.f32();
			flags = c.u8();
			tpId = c.varint();
			if (targetProto_ >= 755 && targetProto_ < 762)
				(void)c.u8(); // 1.17..1.19.3 dismountVehicle
		}
		if (!c.ok) return;
		if (flags & 0x01u) x += lastX_;
		if (flags & 0x02u) y += lastY_;
		if (flags & 0x04u) z += lastZ_;
		if (flags & 0x08u) yaw += lastYaw_;
		if (flags & 0x10u) pitch += lastPitch_;
		y = std::max(0.5, std::min(254.0, y));
		lastX_ = x; lastY_ = y; lastZ_ = z;
		lastYaw_ = yaw; lastPitch_ = pitch;
		hasSpawnedPos_ = true;

		// Acknowledge teleport immediately so server sends chunks!
		ByteWriter tp; tp.varint(tpId);
		(void)writeNettyFrame(os, thresh, tbl.sbTeleportConfirm, tp.buf.data(), tp.buf.size(), true);

		ByteWriter w;
		w.f64(x);
		w.f64(y);
		w.f64(y + 1.62);
		w.f64(z);
		w.f32(yaw);
		w.f32(pitch);
		w.u8(0);
		pushNative61(13, w.buf);
		return;
	}
	if (wid == tbl.cbForgetChunk)
	{
		int32_t cx = 0, cz = 0;
		if (targetProto_ >= 764) // 1.20.2+: packed i64 ChunkPos (z<<32 | (uint32)x) — ChunkPos.asLong
		{
			const uint64_t lp = c.u64();
			cx = static_cast<int32_t>(static_cast<uint32_t>(lp & 0xFFFFFFFFull));
			cz = static_cast<int32_t>(static_cast<uint32_t>(lp >> 32));
		}
		else
		{
			cx = c.i32();
			cz = c.i32();
		}
		if (!c.ok) return;
		enqueueChunkUnload61(pendingNative_, cx, cz);
		return;
	}
	if (wid == tbl.cbBlockUpdate)
	{
		int32_t x = 0, y = 0, z = 0;
		if (targetProto_ >= 477) c.position114(x, y, z);
		else c.position18(x, y, z);
		const uint32_t state = static_cast<uint32_t>(c.varint());
		if (!c.ok || y < 0 || y > 255) return;
		const uint16_t packed = table_.mapBlockState(state);
		const uint16_t bid = static_cast<uint16_t>(packed >> 4);
		const uint8_t meta = static_cast<uint8_t>(packed & 0xF);
		// Java 1.5.2 (proto 61): Packet53BlockChange carries 16-bit blockId directly (handles IDs >= 256).
		ByteWriter w;
		w.i32(x); w.u8(static_cast<uint8_t>(y)); w.i32(z); w.u16(bid); w.u8(meta);
		pushNative61(53, w.buf);
		return;
	}
	if (wid == tbl.cbMultiBlock)
	{
		if (targetProto_ >= 751) // 1.16.2+: SectionPos i64, [opt bool suppressLight], VarInt count, VarLong[]
		{
			const uint64_t secPos = c.u64();
			const int32_t sx = static_cast<int32_t>(static_cast<int64_t>(secPos) >> 42);
			int32_t sy = static_cast<int32_t>(static_cast<int64_t>(secPos << 44) >> 44);
			const int32_t sz = static_cast<int32_t>(static_cast<int64_t>(secPos << 22) >> 42);
			if (targetProto_ < 763) (void)c.u8(); // suppressLightUpdates removed in 1.20
			const int32_t count = c.varint();
			if (!c.ok || count <= 0 || count > 4096) return;
			if (sy < 0 || sy >= 16) return; // Safely clip Y < 0 or Y > 255!
			ByteWriter w;
			w.i32(sx); w.i32(sz);
			w.i16(0); w.i32(0); // patched after loop
			uint16_t emitted = 0;
			for (int32_t i = 0; i < count && c.ok; ++i)
			{
				const uint64_t packedRec = static_cast<uint64_t>(c.varlong());
				const uint32_t lx = static_cast<uint32_t>((packedRec >> 8) & 0xF);
				const uint32_t lz = static_cast<uint32_t>((packedRec >> 4) & 0xF);
				const uint32_t ly = static_cast<uint32_t>(packedRec & 0xF);
				const uint32_t st = static_cast<uint32_t>(packedRec >> 12);
				const uint16_t mapped = table_.mapBlockState(st);
				const uint32_t wy = static_cast<uint32_t>(sy * 16) + ly;
				const uint32_t bid = static_cast<uint32_t>(mapped >> 4);
				const uint32_t meta = static_cast<uint32_t>(mapped & 0xF);
				w.u32((lx << 28) | (lz << 24) | ((wy & 0xFF) << 16) | ((bid & 0xFFF) << 4) | meta);
				++emitted;
			}
			if (emitted > 0)
			{
				w.buf[8] = static_cast<uint8_t>((emitted >> 8) & 0xFF);
				w.buf[9] = static_cast<uint8_t>(emitted & 0xFF);
				const uint32_t ds = static_cast<uint32_t>(emitted) * 4u;
				w.buf[10] = static_cast<uint8_t>((ds >> 24) & 0xFF);
				w.buf[11] = static_cast<uint8_t>((ds >> 16) & 0xFF);
				w.buf[12] = static_cast<uint8_t>((ds >> 8) & 0xFF);
				w.buf[13] = static_cast<uint8_t>(ds & 0xFF);
				pushNative61(52, w.buf);
			}
		}
		else // 1.13 - 1.16.1
		{
			const int32_t cx = c.i32(), cz = c.i32();
			const int32_t count = c.varint();
			if (!c.ok || count <= 0 || count > 4096) return;
			ByteWriter w;
			w.i32(cx); w.i32(cz); w.i16(static_cast<int16_t>(count)); w.i32(count * 4);
			for (int32_t i = 0; i < count && c.ok; ++i)
			{
				const uint8_t xz = c.u8();
				const uint8_t y = c.u8();
				const uint32_t st = static_cast<uint32_t>(c.varint());
				const uint16_t mapped = table_.mapBlockState(st);
				const uint32_t lx = (xz >> 4) & 0xF;
				const uint32_t lz = xz & 0xF;
				w.u32((lx << 28) | (lz << 24) | (static_cast<uint32_t>(y) << 16) |
				      ((static_cast<uint32_t>(mapped >> 4) & 0xFFF) << 4) | (mapped & 0xF));
			}
			if (c.ok) pushNative61(52, w.buf);
		}
		return;
	}
	if (wid == tbl.cbChunk)
	{
		const int32_t cx = c.i32();
		const int32_t cz = c.i32();
		bool groundUp = true;
		uint64_t maskBits = 0xFFFFull;
		const int32_t minSec = currentMinY_ / 16;
		const int32_t totalSections = (targetProto_ >= 755)
		                                  ? std::max<int32_t>(1, currentHeight_ / 16)
		                                  : 16;

		if (targetProto_ < 755)
			groundUp = c.u8() != 0;

		if (targetProto_ >= 757) // 1.18+: no bitmask (all sections sent in LevelChunkWithLight)
		{
			groundUp = true;
			maskBits = (totalSections >= 64) ? ~0ull : ((1ull << totalSections) - 1ull);
		}
		else if (targetProto_ >= 755) // 1.17: BitSet primaryMask (VarInt longCount + u64[])
		{
			const int32_t lcnt = c.varint();
			if (!c.ok || lcnt < 0 || lcnt > 8) return;
			maskBits = 0;
			for (int32_t i = 0; i < lcnt; ++i)
			{
				const uint64_t lv = c.u64();
				if (i == 0) maskBits = lv;
			}
		}
		else
		{
			if (targetProto_ >= 735 && targetProto_ < 751)
				(void)c.u8(); // 1.16..1.16.1 ignoreOldLightData
			maskBits = static_cast<uint64_t>(c.varint());
		}

		// Heightmaps
		if (targetProto_ >= 770) // 1.21.5+ HEIGHTMAP_ARRAY: VarInt cnt, [VarInt type, VarInt len, i64[]]
		{
			const int32_t hmCnt = c.varint();
			if (!c.ok || hmCnt < 0 || hmCnt > 64) return;
			for (int32_t i = 0; i < hmCnt && c.ok; ++i)
			{
				(void)c.varint();
				const int32_t lcnt = c.varint();
				if (lcnt < 0 || lcnt > 256 || !c.need(static_cast<std::size_t>(lcnt) * 8u)) return;
				c.p += static_cast<std::size_t>(lcnt) * 8u;
				c.left -= static_cast<std::size_t>(lcnt) * 8u;
			}
		}
		else if (targetProto_ >= 477)
		{
			if (!skipJavaNbtRoot(c, targetProto_ < 764)) return;
		}

		// Biomes before chunkData in 1.15..1.17.1
		if (targetProto_ >= 751 && targetProto_ < 757)
		{
			const int32_t bcnt = c.varint();
			if (!c.ok || bcnt < 0 || bcnt > 4096) return;
			for (int32_t i = 0; i < bcnt; ++i) (void)c.varint();
		}
		else if (targetProto_ >= 573 && targetProto_ < 751 && groundUp)
		{
			if (!c.need(1024u * 4u)) return;
			c.p += 1024u * 4u;
			c.left -= 1024u * 4u;
		}

		const int32_t dataSize = c.varint();
		if (!c.ok || dataSize < 0 || static_cast<std::size_t>(dataSize) > 8u * 1024u * 1024u ||
		    !c.need(static_cast<std::size_t>(dataSize)))
			return;
		ByteCursor dc(c.p, static_cast<std::size_t>(dataSize));
		c.p += dataSize;
		c.left -= static_cast<std::size_t>(dataSize);

		PalettedSectionFormat secFmt;
		secFmt.globalBpb = (targetProto_ >= 735) ? 15 : 14;
		secFmt.nonSpanning = (targetProto_ >= 751);
		secFmt.allowSingleValued = (targetProto_ >= 757);
		secFmt.hasLongLenForSingle = (targetProto_ >= 757 && targetProto_ < 770);
		secFmt.hasLongArrayLength = (targetProto_ < 770);

		std::vector<DecodedSectionBlocks> nativeSecs(16);
		bool hasNativeSec[16] = {};
		uint16_t nativePrimaryMask = 0;
		uint16_t nativeAddMask = 0;
		std::vector<uint8_t> secBlockLight113(16 * 2048, 0);
		std::vector<uint8_t> secSkyLight113(16 * 2048, dimension_.load() == 0 ? 0xFF : 0x00);

		for (int32_t s = 0; s < totalSections && s < 64 && dc.ok; ++s)
		{
			if ((maskBits & (1ull << s)) == 0)
				continue;
			if (targetProto_ >= 477)
				(void)dc.i16(); // nonAirBlocksCount
			if (targetProto_ >= 775)
				(void)dc.i16(); // 26.1+ fluidCount

			DecodedSectionBlocks decoded;
			if (!decodePalettedBlockSectionEx(
			        dc, secFmt,
			        [this](uint32_t stateId) -> uint16_t { return table_.mapBlockState(stateId); },
			        decoded))
				return;

			if (targetProto_ < 477) // 1.13 inline blockLight + skyLight
			{
				if (minSec + s >= 0 && minSec + s < 16)
				{
					const int ns = minSec + s;
					if (!dc.bytes(&secBlockLight113[ns * 2048], 2048)) return;
					if (dimension_.load() == 0 && !dc.bytes(&secSkyLight113[ns * 2048], 2048)) return;
				}
				else
				{
					if (!dc.need(2048)) return;
					dc.p += 2048; dc.left -= 2048;
					if (dimension_.load() == 0)
					{
						if (!dc.need(2048)) return;
						dc.p += 2048; dc.left -= 2048;
					}
				}
			}
			if (targetProto_ >= 757)
			{
				if (!skipPalettedBiomeSection(dc, 6, secFmt.hasLongLenForSingle, secFmt.hasLongArrayLength))
					return;
			}

			const int32_t worldSec = minSec + s;
			// Modern servers send every section, air ones included. Marking an all-air section present
			// made the client allocate its block storage anyway (~10 KB x 16 sections x every column):
			// on a 1.20.1 server free RAM fell from 20 MB to 0 and the game died with "bad allocation"
			// (user 15-12). Java 1.5.2 servers never send empty sections, so leave them out like they do.
			bool allAir = !decoded.hasHighIds;
			for (int i = 0; allAir && i < 4096; ++i)
				allAir = (decoded.lowIds[i] == 0);
			if (allAir)
				continue;
			if (worldSec >= 0 && worldSec < 16)
			{
				nativeSecs[worldSec] = decoded;
				hasNativeSec[worldSec] = true;
				nativePrimaryMask |= static_cast<uint16_t>(1u << worldSec);
				if (decoded.hasHighIds)
					nativeAddMask |= static_cast<uint16_t>(1u << worldSec);
			}
		}

		// Assemble Heritage Packet51MapChunk planar buffers for [0..15]
		int presentCount = 0;
		int addCount = 0;
		for (int s = 0; s < 16; ++s)
		{
			if (hasNativeSec[s]) ++presentCount;
			if (nativeAddMask & (1u << s)) ++addCount;
		}
		if (presentCount == 0 && !groundUp)
			return;

		std::vector<uint8_t> raw;
		raw.reserve(static_cast<std::size_t>(presentCount) * 10240u +
		            static_cast<std::size_t>(addCount) * 2048u + 256u);
		for (int s = 0; s < 16; ++s)
			if (hasNativeSec[s])
				raw.insert(raw.end(), nativeSecs[s].lowIds, nativeSecs[s].lowIds + 4096);
		for (int s = 0; s < 16; ++s)
			if (hasNativeSec[s])
				raw.insert(raw.end(), nativeSecs[s].metaNibbles, nativeSecs[s].metaNibbles + 2048);
		for (int s = 0; s < 16; ++s)
			if (hasNativeSec[s])
				raw.insert(raw.end(), &secBlockLight113[s * 2048], &secBlockLight113[s * 2048] + 2048);
		for (int s = 0; s < 16; ++s)
			if (hasNativeSec[s])
				raw.insert(raw.end(), &secSkyLight113[s * 2048], &secSkyLight113[s * 2048] + 2048);
		for (int s = 0; s < 16; ++s)
			if (nativeAddMask & (1u << s))
				raw.insert(raw.end(), nativeSecs[s].addNibbles, nativeSecs[s].addNibbles + 2048);

		enqueueChunkColumn61(pendingNative_, cx, cz, groundUp, nativePrimaryMask, nativeAddMask,
		                     raw, nullptr);
		return;
	}
	if (wid == tbl.cbAddPlayer && tbl.cbAddPlayer >= 0)
	{
		const int32_t eid = c.varint();
		uint8_t uuid[16];
		if (!c.bytes(uuid, 16)) return;
		const double x = c.f64(), y = c.f64(), z = c.f64();
		const int8_t yaw = c.i8(), pitch = c.i8();
		if (!c.ok || y < -16.0 || y > 272.0) return;
		const std::string key = uuidToString(uuid);
		std::string nm = "Player";
		const auto it = playerNames_.find(key);
		if (it != playerNames_.end()) nm = it->second;
		ByteWriter w;
		w.i32(eid); w.str16BE(truncateUtf8Safe(nm, 16));
		w.i32(static_cast<int32_t>(std::floor(x * 32.0)));
		w.i32(static_cast<int32_t>(std::floor(std::max(0.0, std::min(255.0, y)) * 32.0)));
		w.i32(static_cast<int32_t>(std::floor(z * 32.0)));
		w.i8(yaw); w.i8(pitch); w.i16(0);
		w.u8(0x7F); // Proto 61 Packet20NamedEntitySpawn DataWatcher terminator
		trackEntitySpawn(eid, x, y, z, yaw, pitch, true, false);
		pushNative61(20, w.buf);
		return;
	}
	if (wid == tbl.cbAddEntity)
	{
		const int32_t eid = c.varint();
		uint8_t uuid[16];
		if (!c.bytes(uuid, 16)) return;
		const int32_t type = (targetProto_ >= 477) ? c.varint() : static_cast<int32_t>(c.i8());
		const double x = c.f64(), y = c.f64(), z = c.f64();
		int16_t vx = 0, vy = 0, vz = 0;
		if (targetProto_ >= 773) // 1.21.9+ LpVec3 movement precedes rotations
		{
			double dvx = 0.0, dvy = 0.0, dvz = 0.0;
			if (!readLpVec3(c, dvx, dvy, dvz)) return;
			vx = clampVelToShort(dvx);
			vy = clampVelToShort(dvy);
			vz = clampVelToShort(dvz);
		}
		const int8_t pitch = c.i8(), yaw = c.i8();
		const int8_t headYaw = (targetProto_ >= 759) ? c.i8() : yaw;
		const int32_t data = (targetProto_ >= 477) ? c.varint() : c.i32();
		if (targetProto_ < 773 && c.left >= 6)
		{
			vx = c.i16(); vy = c.i16(); vz = c.i16();
		}
		if (!c.ok) return;

		// Per-protocol minecraft:entity_type table (393..777). In 1.13 (<477), cbAddEntity still
		// carries pre-1.14 object IDs while mobs arrive via cbAddMob.
		const ModernEntityMapping mapped = (targetProto_ >= 477)
		                                       ? lookupModernEntityType(targetProto_, type)
		                                       : lookupLegacyObject113(type);
		{
			std::lock_guard<PlatformMutex> guard(stateLock_);
			entityMappings_[eid] = mapped;
		}
		if (mapped.kind == ModernEntityKind::Skip || y < -16.0 || y > 272.0)
		{
			trackEntitySpawn(eid, x, y, z, yaw, pitch, false, true);
			return;
		}
		const int32_t fx = static_cast<int32_t>(std::floor(x * 32.0));
		const int32_t fy = static_cast<int32_t>(std::floor(std::max(0.0, std::min(255.0, y)) * 32.0));
		const int32_t fz = static_cast<int32_t>(std::floor(z * 32.0));

		if (mapped.kind == ModernEntityKind::Item)
		{
			// Defer Packet21PickupSpawn until ClientboundSetEntityDataPacket delivers ItemEntity.DATA_ITEM.
			if (pendingObjects_.size() >= 512)
				pendingObjects_.clear();
			PendingObject po{};
			po.eid = eid;
			po.nativeObjType = 21;
			po.x = x; po.y = y; po.z = z;
			po.hasVel = (vx != 0 || vy != 0 || vz != 0);
			po.vx = vx; po.vy = vy; po.vz = vz;
			pendingObjects_[eid] = po;
			trackEntitySpawn(eid, x, y, z, yaw, pitch, false, false);
			return;
		}
		if (mapped.kind == ModernEntityKind::ExpOrb)
		{
			// 1.21.5+ (770+) spawns ExperienceOrb via AddEntity + SetEntityData(DATA_VALUE).
			if (pendingObjects_.size() >= 512)
				pendingObjects_.clear();
			PendingObject po{};
			po.eid = eid;
			po.nativeObjType = 26;
			po.x = x; po.y = y; po.z = z;
			po.hasVel = (vx != 0 || vy != 0 || vz != 0);
			po.vx = vx; po.vy = vy; po.vz = vz;
			pendingObjects_[eid] = po;
			trackEntitySpawn(eid, x, y, z, yaw, pitch, false, false);
			return;
		}
		trackEntitySpawn(eid, x, y, z, yaw, pitch, true, false);
		if (mapped.kind == ModernEntityKind::Player)
		{
			// 1.20.2+ (764+) merged SpawnPlayer into AddEntity (type == minecraft:player).
			const std::string key = uuidToString(uuid);
			std::string nm = "Player";
			const auto it = playerNames_.find(key);
			if (it != playerNames_.end()) nm = it->second;
			ByteWriter w;
			w.i32(eid); w.str16BE(truncateUtf8Safe(nm, 16));
			w.i32(fx); w.i32(fy); w.i32(fz);
			w.i8(yaw); w.i8(pitch); w.i16(0);
			w.u8(0x7F); // Proto 61 Packet20NamedEntitySpawn DataWatcher terminator
			pushNative61(20, w.buf);
			return;
		}
		if (mapped.kind == ModernEntityKind::NonAttackableArrow)
		{
			ByteWriter w;
			w.i32(eid); w.i8(60); // EntityArrow
			w.i32(fx); w.i32(fy); w.i32(fz);
			w.i8(pitch); w.i8(yaw);
			w.i32(0); // throwerEntityId = 0 (no trailing velocity shorts)
			pushNative61(23, w.buf);
			return;
		}
		if (mapped.kind == ModernEntityKind::FallingBlock)
		{
			const uint16_t packed = table_.mapBlockState(static_cast<uint32_t>(data));
			int32_t bid = static_cast<int32_t>(packed >> 4);
			const int32_t meta = static_cast<int32_t>(packed & 0xF);
			if (bid <= 0) bid = 12; // Sand fallback if mapped to air
			const int32_t data61 = (meta << 16) | (bid & 0xFFFF);
			ByteWriter w;
			w.i32(eid); w.i8(70); // EntityFallingSand
			w.i32(fx); w.i32(fy); w.i32(fz);
			w.i8(pitch); w.i8(yaw);
			w.i32(data61);
			if (data61 > 0) { w.i16(vx); w.i16(vy); w.i16(vz); }
			pushNative61(23, w.buf);
			return;
		}
		if (mapped.kind == ModernEntityKind::ItemFrame)
		{
			// Emit direct wire-61 Packet23 type 71 (bypassing Legacy29Bridge which maps wire-29 71 -> gravel).
			const int32_t dir61 = modernDirToHangingDir152(data);
			ByteWriter w;
			w.i32(eid); w.i8(71); // EntityItemFrame
			w.i32(fx); w.i32(fy); w.i32(fz);
			w.i8(pitch); w.i8(yaw);
			w.i32(dir61);
			if (dir61 > 0) { w.i16(0); w.i16(0); w.i16(0); }
			pushNative61(23, w.buf);
			return;
		}
		if (mapped.kind == ModernEntityKind::Object)
		{
			int32_t data61 = 0;
			if (mapped.nativeId == 10) // Minecart subtype (0=rideable..5=hopper)
				data61 = (targetProto_ < 477) ? data : static_cast<int32_t>(mapped.variant);
			else if (mapped.nativeId == 63 || mapped.nativeId == 64 || mapped.nativeId == 66)
				data61 = 1; // Fireball/SmallFireball/WitherSkull consume velocity shorts
			ByteWriter w;
			w.i32(eid); w.i8(static_cast<int8_t>(mapped.nativeId));
			w.i32(fx); w.i32(fy); w.i32(fz);
			w.i8(pitch); w.i8(yaw);
			w.i32(data61);
			if (data61 > 0) { w.i16(vx); w.i16(vy); w.i16(vz); }
			pushNative61(23, w.buf);
			return;
		}
		if (mapped.kind == ModernEntityKind::Mob)
		{
			ByteWriter w;
			w.i32(eid); w.u8(mapped.nativeId);
			w.i32(fx); w.i32(fy); w.i32(fz);
			w.i8(yaw); w.i8(pitch); w.i8(headYaw);
			w.i16(vx); w.i16(vy); w.i16(vz);
			// Apply subtype DataWatcher defaults (wither_skeleton, zombie_villager, cat)
			if (mapped.nativeId == protocol::horsewire::kNativeHorseMobId)
			{
				// Java 1.6.4 EntityHorse type (horse, donkey, mule, zombie, skeleton) in slot 19.
				dw61Byte(w, protocol::horsewire::kSlotType, static_cast<int8_t>(mapped.variant));
				horseStates_[eid] = HorseState();
			}
			else if (mapped.nativeId == 51 && mapped.variant == 1) dw61Byte(w, 13, 1);      // Wither Skeleton
			else if (mapped.nativeId == 54 && mapped.variant == 1) dw61Byte(w, 13, 1); // Zombie Villager
			else if (mapped.nativeId == 98 && mapped.variant == 1) dw61Byte(w, 18, 1); // Cat skin on Ocelot
			w.u8(0x7Fu);
			pushNative61(24, w.buf);
			return;
		}
		return;
	}
	if (tbl.cbAddExpOrb >= 0 && wid == tbl.cbAddExpOrb)
	{
		// Pre-1.21.5 (<770) dedicated ClientboundAddExperienceOrbPacket carries xpValue directly.
		const int32_t eid = c.varint();
		const double x = c.f64(), y = c.f64(), z = c.f64();
		const int16_t xp = c.i16();
		if (!c.ok || y < -16.0 || y > 272.0) return;
		{
			std::lock_guard<PlatformMutex> guard(stateLock_);
			entityMappings_[eid] = {ModernEntityKind::ExpOrb, 0, 0};
		}
		const int32_t fx = static_cast<int32_t>(std::floor(x * 32.0));
		const int32_t fy = static_cast<int32_t>(std::floor(std::max(0.0, std::min(255.0, y)) * 32.0));
		const int32_t fz = static_cast<int32_t>(std::floor(z * 32.0));
		ByteWriter w;
		w.i32(eid); w.i32(fx); w.i32(fy); w.i32(fz);
		w.i16(xp > 0 ? xp : 1);
		trackEntitySpawn(eid, x, y, z, 0, 0, true, false);
		pushNative61(26, w.buf);
		return;
	}
	if (tbl.cbSetEntityData >= 0 && wid == tbl.cbSetEntityData)
	{
		const int32_t eid = c.varint();
		if (!c.ok) return;
		const auto pit = pendingObjects_.find(eid);
		if (pit != pendingObjects_.end())
		{
			const PendingObject po = pit->second;
			// Use trackedEntities_ position if movement/teleport arrived before metadata.
			int32_t fx = static_cast<int32_t>(std::floor(po.x * 32.0));
			int32_t fy = static_cast<int32_t>(std::floor(std::max(0.0, std::min(255.0, po.y)) * 32.0));
			int32_t fz = static_cast<int32_t>(std::floor(po.z * 32.0));
			auto markDeferredSpawned = [&]() {
				auto tit = trackedEntities_.find(eid);
				if (tit != trackedEntities_.end())
				{
					tit->second.spawned = true;
					tit->second.sentX32 = fx;
					tit->second.sentY32 = fy;
					tit->second.sentZ32 = fz;
				}
				if (po.hasVel)
					emitEntityVelocity(eid, po.vx, po.vy, po.vz);
			};
			{
				const auto tit = trackedEntities_.find(eid);
				if (tit != trackedEntities_.end())
				{
					fx = static_cast<int32_t>(tit->second.x4096 >> 7);
					fy = std::max<int32_t>(0, std::min<int32_t>(255 * 32, static_cast<int32_t>(tit->second.y4096 >> 7)));
					fz = static_cast<int32_t>(tit->second.z4096 >> 7);
				}
			}
			// ItemEntity.DATA_ITEM index: 6 in 1.13, 7 in 1.14-1.16.5, 8 in 1.17-26.3 (verified in 26.2 jar).
			const uint8_t itemMetaIdx = (targetProto_ >= 755) ? 8u : ((targetProto_ >= 477) ? 7u : 6u);
			bool parseAborted = false;
			while (c.ok && c.left > 0)
			{
				const uint8_t idx = c.u8();
				if (!c.ok || idx == 0xFFu)
					break;
				const int32_t ser = c.varint();
				if (!c.ok)
				{
					parseAborted = true;
					break;
				}
				const MetaSer mk = resolveMetaSerializer(targetProto_, ser);
				if (po.nativeObjType == 21 && idx == itemMetaIdx && mk == MetaSer::ItemStack)
				{
					int32_t wireItemId = -1; int8_t cnt = 1; int16_t dmg = 0;
					(void)readWireSlot(c, wireItemId, cnt, dmg);
					if (wireItemId >= 0)
					{
						OcProtoItem mapped = mapWireItem(wireItemId);
						if (!nativeItemExistsSafe(mapped.id))
							mapped = {1, 0};
						// Java 1.5.2 (proto 61): dropped items spawn as Packet23(type=2) + Packet40(slot 10 = ItemStack61).
						ByteWriter w;
						w.i32(eid); w.i8(2);
						w.i32(fx); w.i32(fy); w.i32(fz);
						w.i8(0); w.i8(0); w.i32(0);
						pushNative61(23, w.buf);

						ByteWriter mw;
						mw.i32(eid);
						mw.u8(static_cast<uint8_t>((5u << 5) | 10u));
						mw.i16(mapped.id);
						mw.u8(static_cast<uint8_t>(cnt > 0 ? cnt : 1));
						mw.i16(mapped.damage != 0 ? mapped.damage : dmg);
						mw.i16(-1);
						mw.u8(0x7F);
						pushNative61(40, mw.buf);
						markDeferredSpawned();
						pendingObjects_.erase(pit);
					}
					return;
				}
				if (po.nativeObjType == 26 && idx == 8u && mk == MetaSer::Int)
				{
					const int32_t xp = c.varint();
					if (!c.ok)
					{
						parseAborted = true;
						break;
					}
					const int16_t clampedXp = static_cast<int16_t>(std::max<int32_t>(1, std::min<int32_t>(32767, xp)));
					ByteWriter w;
					w.i32(eid); w.i32(fx); w.i32(fy); w.i32(fz);
					w.i16(clampedXp);
					pushNative61(26, w.buf);
					markDeferredSpawned();
					pendingObjects_.erase(pit);
					return;
				}
				if (mk == MetaSer::ItemStack)
				{
					int32_t dummyId = -1; int8_t dummyCnt = 0; int16_t dummyDmg = 0;
					if (!readWireSlot(c, dummyId, dummyCnt, dummyDmg))
					{
						parseAborted = true;
						break;
					}
				}
				else if (!skipEntityMetadataValue(c, mk, targetProto_))
				{
					parseAborted = true;
					break;
				}
			}
			if (parseAborted || po.nativeObjType == 26)
			{
				if (po.nativeObjType == 21)
				{
					ByteWriter w;
					w.i32(eid); w.i8(2);
					w.i32(fx); w.i32(fy); w.i32(fz);
					w.i8(0); w.i8(0); w.i32(0);
					pushNative61(23, w.buf);

					ByteWriter mw;
					mw.i32(eid);
					mw.u8(static_cast<uint8_t>((5u << 5) | 10u));
					mw.i16(1); mw.u8(1); mw.i16(0); mw.i16(-1);
					mw.u8(0x7F);
					pushNative61(40, mw.buf);
				}
				else if (po.nativeObjType == 26)
				{
					ByteWriter w;
					w.i32(eid); w.i32(fx); w.i32(fy); w.i32(fz);
					w.i16(1);
					pushNative61(26, w.buf);
				}
				markDeferredSpawned();
				pendingObjects_.erase(pit);
			}
			return;
		}

		// Translate tracked Mob / ItemFrame metadata to native 1.5.2 protocol-61 Packet40EntityMetadata.
		ModernEntityMapping mapped{};
		{
			std::lock_guard<PlatformMutex> guard(stateLock_);
			const auto it = entityMappings_.find(eid);
			if (it == entityMappings_.end())
				return;
			mapped = it->second;
		}
		if (mapped.kind != ModernEntityKind::Mob && mapped.kind != ModernEntityKind::ItemFrame)
			return;

		// Mob subclass SynchedEntityData base offset:
		// 1.13: 12, 1.14: 14, 1.15-1.16.5: 15, 1.17-26.3: 16.
		const uint8_t mobBase = (targetProto_ >= 755) ? 16u :
		                        (targetProto_ >= 573) ? 15u :
		                        (targetProto_ >= 477) ? 14u : 12u;
		const uint8_t frameBase = (targetProto_ >= 755) ? 8u : ((targetProto_ >= 477) ? 7u : 6u);

		ByteWriter out;
		out.i32(eid);
		int emitted = 0;

		while (c.ok && c.left > 0)
		{
			const uint8_t idx = c.u8();
			if (!c.ok || idx == 0xFFu)
				break;
			const int32_t ser = c.varint();
			if (!c.ok)
				break;
			const MetaSer mk = resolveMetaSerializer(targetProto_, ser);
			bool consumed = false;

			// Base Entity shared flags (index 0: fire|sneak|sprint|invis)
			if (idx == 0u && mk == MetaSer::Byte)
			{
				const uint8_t flags = c.u8();
				consumed = true;
				if (c.ok)
				{
					dw61Byte(out, 0, static_cast<int8_t>(flags & 0x2Bu));
					++emitted;
				}
			}
			else if (mapped.kind == ModernEntityKind::Mob && idx == 2u && mk == MetaSer::OptComponent)
			{
				const bool present = (c.u8() != 0);
				std::string name;
				if (present)
					name = (targetProto_ >= 765) ? extractJavaNbtTextComponent(c, false) : chatJsonToLegacy(c.utf8String());
				consumed = true;
				if (c.ok && present && !name.empty())
				{
					// Horses skip the 61 metadata remap on the client (1.6.4 layout: name in 10).
					dw61String(out, mapped.nativeId == protocol::horsewire::kNativeHorseMobId ? 10 : 5, name);
					++emitted;
				}
			}
			else if (mapped.kind == ModernEntityKind::Mob && idx == 3u && mk == MetaSer::Boolean)
			{
				const uint8_t vis = c.u8();
				consumed = true;
				if (c.ok)
				{
					dw61Byte(out, mapped.nativeId == protocol::horsewire::kNativeHorseMobId ? 11 : 6, vis ? 1 : 0);
					++emitted;
				}
			}
			else if (mapped.kind == ModernEntityKind::ItemFrame)
			{
				if (idx == frameBase && mk == MetaSer::ItemStack)
				{
					int32_t wireId = -1; int8_t cnt = 1; int16_t dmg = 0;
					const bool okSlot = readWireSlot(c, wireId, cnt, dmg);
					consumed = true;
					if (wireId >= 0)
					{
						OcProtoItem itm = mapWireItem(wireId);
						if (!nativeItemExistsSafe(itm.id)) itm = {1, 0};
						dw61ItemStack(out, 2, itm.id, cnt > 0 ? cnt : 1, itm.damage != 0 ? itm.damage : dmg);
						++emitted;
					}
					if (!okSlot) break;
				}
				else if (idx == frameBase + 1u && mk == MetaSer::Int)
				{
					const int32_t rot = c.varint();
					consumed = true;
					if (c.ok)
					{
						dw61Byte(out, 3, static_cast<int8_t>((rot >> 1) & 3));
						++emitted;
					}
				}
			}
			else if (mapped.kind == ModernEntityKind::Mob)
			{
				const uint8_t nid = mapped.nativeId;
				if (nid == 50) // Creeper: swell state + charged
				{
					if (idx == mobBase && mk == MetaSer::Int)
					{
						const int32_t st = c.varint();
						consumed = true;
						if (c.ok) { dw61Byte(out, 16, static_cast<int8_t>(st >= 0 ? 1 : -1)); ++emitted; }
					}
					else if (idx == mobBase + 1u && mk == MetaSer::Boolean)
					{
						const uint8_t pow = c.u8();
						consumed = true;
						if (c.ok) { dw61Byte(out, 17, pow ? 1 : 0); ++emitted; }
					}
				}
				else if (nid == 54) // Zombie (and Drowned/Husk/ZombieVillager): baby flag
				{
					if (idx == mobBase && mk == MetaSer::Boolean)
					{
						const uint8_t baby = c.u8();
						consumed = true;
						if (c.ok) { dw61Byte(out, 12, baby ? 1 : 0); ++emitted; }
					}
				}
				else if (nid == 55 || nid == 62) // Slime / MagmaCube: size (26.2/776+ AbstractCubeMob extends AgeableMob -> +2)
				{
					const uint8_t slimeSizeIdx = (targetProto_ >= 776) ? static_cast<uint8_t>(mobBase + 2u) : mobBase;
					if (idx == slimeSizeIdx && mk == MetaSer::Int)
					{
						const int32_t sz = std::max<int32_t>(1, std::min<int32_t>(12, c.varint()));
						consumed = true;
						if (c.ok) { dw61Byte(out, 16, static_cast<int8_t>(sz)); ++emitted; }
					}
				}
				else if (nid == 58) // Enderman: carried block + screaming
				{
					if (idx == mobBase && (mk == MetaSer::OptBlockState || mk == MetaSer::BlockState))
					{
						const int32_t st = c.varint();
						consumed = true;
						if (c.ok)
						{
							if (st <= 0)
							{
								dw61Byte(out, 16, 0); dw61Byte(out, 17, 0);
							}
							else
							{
								const uint16_t p = table_.mapBlockState(static_cast<uint32_t>(st));
								const uint16_t bid = p >> 4;
								dw61Byte(out, 16, static_cast<int8_t>(bid < 256 ? bid : 1));
								dw61Byte(out, 17, static_cast<int8_t>(p & 0xF));
							}
							++emitted;
						}
					}
					else if (idx == mobBase + 1u && mk == MetaSer::Boolean)
					{
						const uint8_t scr = c.u8();
						consumed = true;
						if (c.ok) { dw61Byte(out, 18, scr ? 1 : 0); ++emitted; }
					}
				}
				else if (nid == 65 || nid == 61) // Bat (hanging) / Blaze (onFire)
				{
					if (idx == mobBase && mk == MetaSer::Byte)
					{
						const uint8_t fl = c.u8();
						consumed = true;
						if (c.ok) { dw61Byte(out, 16, static_cast<int8_t>(fl)); ++emitted; }
					}
				}
				else if (nid == 56) // Ghast: charging
				{
					if (idx == mobBase && mk == MetaSer::Boolean)
					{
						const uint8_t ch = c.u8();
						consumed = true;
						if (c.ok) { dw61Byte(out, 16, ch ? 1 : 0); ++emitted; }
					}
				}
				else if (nid == 109) // Piglin: AbstractPiglin has immune at mobBase+0, baby at mobBase+1
				{
					if (idx == mobBase + 1u && mk == MetaSer::Boolean)
					{
						const uint8_t baby = c.u8();
						consumed = true;
						if (c.ok) { dw61Byte(out, 17, baby ? 1 : 0); ++emitted; }
					}
				}
				else if (nid == protocol::horsewire::kNativeHorseMobId)
				{
					// AbstractHorse -> Java 1.6.4 EntityHorse (protocol/HorseWire.h). Health sits
					// at 7 (1.13), 8 (1.14-1.16), 9 (1.17+); baby at mobBase; 26.1+ inserted
					// AGE_LOCKED after it. Then the status byte, the owner UUID until 1.19.3, and
					// the horse variant (horse) or chest boolean (donkey, mule, llama). 1.13 still
					// has the armor int after the variant; 1.14+ sends armor as equipment.
					using namespace protocol::horsewire;
					const uint8_t ageShift = (targetProto_ >= 775) ? 1u : 0u;
					const uint8_t healthIdx = (targetProto_ >= 755) ? 9u : ((targetProto_ >= 477) ? 8u : 7u);
					const uint8_t flagsIdx = static_cast<uint8_t>(mobBase + 1u + ageShift);
					const uint8_t variantIdx = static_cast<uint8_t>(flagsIdx + ((targetProto_ < 762) ? 2u : 1u));
					const bool isHorseType = mapped.variant == kHorse;
					HorseState &hs = horseStates_[eid];
					if (idx == mobBase && mk == MetaSer::Boolean)
					{
						const uint8_t baby = c.u8();
						consumed = true;
						if (c.ok) { dw61Int(out, kSlotAge, baby ? -24000 : 0); ++emitted; }
					}
					else if (idx == healthIdx && mk == MetaSer::Float)
					{
						const float hp = c.f32();
						consumed = true;
						if (c.ok) { dw61Float(out, kSlotHealth, hp); ++emitted; }
					}
					else if (idx == flagsIdx && mk == MetaSer::Byte)
					{
						hs.flags = c.u8();
						consumed = true;
						if (c.ok) { emitHorseFlags(eid, out, hs); ++emitted; }
					}
					else if (idx == variantIdx && isHorseType && mk == MetaSer::Int)
					{
						const int32_t variant = c.varint();
						consumed = true;
						if (c.ok) { dw61Int(out, kSlotVariant, variant); ++emitted; }
					}
					else if (idx == variantIdx && !isHorseType && mk == MetaSer::Boolean)
					{
						hs.chested = c.u8() != 0;
						consumed = true;
						if (c.ok) { emitHorseFlags(eid, out, hs); ++emitted; }
					}
					else if (targetProto_ < 477 && isHorseType && idx == variantIdx + 1u && mk == MetaSer::Int)
					{
						const int32_t armor = c.varint();
						consumed = true;
						if (c.ok) { dw61Int(out, kSlotArmor, armor >= 0 && armor <= 3 ? armor : 0); ++emitted; }
					}
				}
				else if (isAgeableNativeMob(nid))
				{
					// 26.1+ (775+) inserted AgeableMob.AGE_LOCKED at mobBase+1 (verified in 26.2 jar).
					const uint8_t ageShift = (targetProto_ >= 775) ? 1u : 0u;
					if (idx == mobBase && mk == MetaSer::Boolean)
					{
						const uint8_t baby = c.u8();
						consumed = true;
						if (c.ok) { dw61Int(out, 12, baby ? -24000 : 0); ++emitted; }
					}
					else if (nid == 91 && idx == mobBase + 1u + ageShift && mk == MetaSer::Byte) // Sheep wool color + sheared
					{
						const uint8_t wool = c.u8();
						consumed = true;
						if (c.ok) { dw61Byte(out, 16, static_cast<int8_t>(wool & 0x1Fu)); ++emitted; }
					}
					else if (nid == 90 && idx == mobBase + 1u + ageShift && mk == MetaSer::Boolean) // Pig saddle
					{
						const uint8_t sad = c.u8();
						consumed = true;
						if (c.ok) { dw61Byte(out, 16, sad ? 1 : 0); ++emitted; }
					}
					else if (nid == 120 && idx == mobBase + 2u + ageShift && mk == MetaSer::VillagerData) // Villager profession
					{
						(void)c.varint(); // villager type
						const int32_t prof = c.varint();
						(void)c.varint(); // level
						consumed = true;
						if (c.ok) { dw61Int(out, 16, modernVillagerProfToNative152(prof)); ++emitted; }
					}
				}
			}

			if (!consumed)
			{
				if (mk == MetaSer::ItemStack)
				{
					int32_t dId = -1; int8_t dCnt = 0; int16_t dDmg = 0;
					if (!readWireSlot(c, dId, dCnt, dDmg))
						break;
				}
				else if (!skipEntityMetadataValue(c, mk, targetProto_))
				{
					break;
				}
			}
		}

		if (emitted > 0)
		{
			out.u8(0x7Fu);
			pushNative61(40, out.buf);
		}
		return;
	}
	if (tbl.cbAddMob >= 0 && wid == tbl.cbAddMob)
	{
		const int32_t eid = c.varint();
		uint8_t uuid[16];
		if (!c.bytes(uuid, 16)) return;
		const int32_t type = c.varint();
		const double x = c.f64(), y = c.f64(), z = c.f64();
		const int8_t yaw = c.i8(), pitch = c.i8(), hyaw = c.i8();
		int16_t vx = 0, vy = 0, vz = 0;
		if (c.left >= 6) { vx = c.i16(); vy = c.i16(); vz = c.i16(); }
		if (!c.ok || y < -16.0 || y > 272.0) return;

		const ModernEntityMapping mapped = lookupModernEntityType(targetProto_, type);
		{
			std::lock_guard<PlatformMutex> guard(stateLock_);
			entityMappings_[eid] = mapped;
		}
		if (mapped.kind != ModernEntityKind::Mob)
		{
			trackEntitySpawn(eid, x, y, z, yaw, pitch, false, true);
			return;
		}
		trackEntitySpawn(eid, x, y, z, yaw, pitch, true, false);
		ByteWriter w;
		w.i32(eid); w.u8(mapped.nativeId);
		w.i32(static_cast<int32_t>(std::floor(x * 32.0)));
		w.i32(static_cast<int32_t>(std::floor(std::max(0.0, std::min(255.0, y)) * 32.0)));
		w.i32(static_cast<int32_t>(std::floor(z * 32.0)));
		w.i8(yaw); w.i8(pitch); w.i8(hyaw);
		w.i16(vx); w.i16(vy); w.i16(vz);
		if (mapped.nativeId == protocol::horsewire::kNativeHorseMobId)
		{
			dw61Byte(w, protocol::horsewire::kSlotType, static_cast<int8_t>(mapped.variant));
			horseStates_[eid] = HorseState();
		}
		else if (mapped.nativeId == 51 && mapped.variant == 1) dw61Byte(w, 13, 1);      // Wither Skeleton
		else if (mapped.nativeId == 54 && mapped.variant == 1) dw61Byte(w, 13, 1); // Zombie Villager
		else if (mapped.nativeId == 98 && mapped.variant == 1) dw61Byte(w, 18, 1); // Cat skin on Ocelot
		w.u8(0x7Fu);
		pushNative61(24, w.buf);
		return;
	}
	// High-frequency entity movement, rotation, velocity, combat status, animation,
	// equipment, and mounting packets (393..777). Construct Packet* objects directly
	// to avoid std::istringstream overhead on 20 pkt/s/mob traffic.
	{
		const EntityMoveIds em = entityMoveIdsForProto(targetProto_);
		auto recordMovePerf = [](const std::chrono::steady_clock::time_point &t0) {
#if MC_LOG_LEVEL >= 2
			const uint64_t us = static_cast<uint64_t>(
			    std::chrono::duration_cast<std::chrono::microseconds>(
			        std::chrono::steady_clock::now() - t0).count());
			static uint32_t s_cnt = 0;
			static uint64_t s_us = 0;
			++s_cnt;
			s_us += us;
			if (s_cnt == 100 || (s_cnt % 500) == 0)
			{
				MC_LOG_DEBUG("moveperf", "entity-pkt n=%u avg=%.2fus total=%.2fms\n",
				             s_cnt, static_cast<double>(s_us) / static_cast<double>(s_cnt),
				             static_cast<double>(s_us) / 1000.0);
			}
#else
			(void)t0;
#endif
		};

		if (wid == em.movePos)
		{
			const auto t0 = std::chrono::steady_clock::now();
			const int32_t eid = c.varint();
			const int16_t dx = c.i16(), dy = c.i16(), dz = c.i16();
			(void)c.u8(); // onGround
			if (!c.ok) return;
			const auto it = trackedEntities_.find(eid);
			if (it != trackedEntities_.end() && !it->second.skip)
				emitEntityRelativeMove(eid, it->second, dx, dy, dz, false, 0, 0);
			recordMovePerf(t0);
			return;
		}
		if (wid == em.movePosRot)
		{
			const auto t0 = std::chrono::steady_clock::now();
			const int32_t eid = c.varint();
			const int16_t dx = c.i16(), dy = c.i16(), dz = c.i16();
			const int8_t yaw = c.i8(), pitch = c.i8();
			(void)c.u8(); // onGround
			if (!c.ok) return;
			const auto it = trackedEntities_.find(eid);
			if (it != trackedEntities_.end() && !it->second.skip)
				emitEntityRelativeMove(eid, it->second, dx, dy, dz, true, yaw, pitch);
			recordMovePerf(t0);
			return;
		}
		if (wid == em.moveRot)
		{
			const auto t0 = std::chrono::steady_clock::now();
			const int32_t eid = c.varint();
			const int8_t yaw = c.i8(), pitch = c.i8();
			(void)c.u8(); // onGround
			if (!c.ok) return;
			const auto it = trackedEntities_.find(eid);
			if (it != trackedEntities_.end() && !it->second.skip)
			{
				it->second.yaw = yaw;
				it->second.pitch = pitch;
				if (it->second.spawned)
				{
					auto pkt = std::make_unique<Packet32EntityLook>();
					pkt->entityId = eid;
					pkt->yaw = static_cast<byte_t>(yaw);
					pkt->pitch = static_cast<byte_t>(pitch);
					pkt->rotating = true;
					pendingNative_.push_back(std::move(pkt));
				}
			}
			recordMovePerf(t0);
			return;
		}
		if (wid == em.teleport || (em.posSync >= 0 && wid == em.posSync))
		{
			const auto t0 = std::chrono::steady_clock::now();
			const int32_t eid = c.varint();
			const double x = c.f64(), y = c.f64(), z = c.f64();
			double dvx = 0.0, dvy = 0.0, dvz = 0.0;
			int8_t yaw = 0, pitch = 0;
			uint32_t flags = 0;
			bool hasVelDelta = false;
			if (targetProto_ >= 768)
			{
				// 1.21.2+ (768+): teleport_entity and entity_position_sync carry f64 dx,dy,dz + f32 yaw,pitch.
				dvx = c.f64(); dvy = c.f64(); dvz = c.f64();
				const float yawDeg = c.f32();
				const float pitchDeg = c.f32();
				if (wid == em.teleport)
					flags = static_cast<uint32_t>(c.i32());
				(void)c.u8(); // onGround
				yaw = degToByteAngle(yawDeg);
				pitch = degToByteAngle(pitchDeg);
				hasVelDelta = (std::fabs(dvx) + std::fabs(dvy) + std::fabs(dvz) > 1e-4);
			}
			else
			{
				yaw = c.i8();
				pitch = c.i8();
				(void)c.u8(); // onGround
			}
			if (!c.ok) return;
			const auto it = trackedEntities_.find(eid);
			if (it != trackedEntities_.end() && !it->second.skip)
			{
				TrackedEntity &te = it->second;
				if (flags & 0x01u) te.x4096 += static_cast<int64_t>(std::llround(x * 4096.0));
				else te.x4096 = static_cast<int64_t>(std::llround(x * 4096.0));
				if (flags & 0x02u) te.y4096 += static_cast<int64_t>(std::llround(y * 4096.0));
				else te.y4096 = static_cast<int64_t>(std::llround(y * 4096.0));
				if (flags & 0x04u) te.z4096 += static_cast<int64_t>(std::llround(z * 4096.0));
				else te.z4096 = static_cast<int64_t>(std::llround(z * 4096.0));
				if (flags & 0x08u) te.yaw = static_cast<int8_t>(te.yaw + yaw);
				else te.yaw = yaw;
				if (flags & 0x10u) te.pitch = static_cast<int8_t>(te.pitch + pitch);
				else te.pitch = pitch;
				emitEntityTeleport(eid, te);
				if (hasVelDelta && te.spawned)
					emitEntityVelocity(eid, clampVelToShort(dvx), clampVelToShort(dvy), clampVelToShort(dvz));
			}
			recordMovePerf(t0);
			return;
		}
		if (wid == em.rotateHead)
		{
			const auto t0 = std::chrono::steady_clock::now();
			const int32_t eid = c.varint();
			const int8_t headYaw = c.i8();
			if (!c.ok) return;
			const auto it = trackedEntities_.find(eid);
			if (it != trackedEntities_.end() && !it->second.skip && it->second.spawned)
			{
				auto pkt = std::make_unique<Packet35EntityHeadRotation>();
				pkt->entityId = eid;
				pkt->headRotationYaw = static_cast<byte_t>(headYaw);
				pendingNative_.push_back(std::move(pkt));
			}
			recordMovePerf(t0);
			return;
		}
		if (wid == em.velocity)
		{
			const auto t0 = std::chrono::steady_clock::now();
			const int32_t eid = c.varint();
			int16_t vx = 0, vy = 0, vz = 0;
			if (targetProto_ >= 773)
			{
				double dvx = 0.0, dvy = 0.0, dvz = 0.0;
				if (!readLpVec3(c, dvx, dvy, dvz)) return;
				vx = clampVelToShort(dvx);
				vy = clampVelToShort(dvy);
				vz = clampVelToShort(dvz);
			}
			else
			{
				vx = c.i16(); vy = c.i16(); vz = c.i16();
				if (!c.ok) return;
			}
			if (eid == entityId_.load(std::memory_order_acquire))
			{
				emitEntityVelocity(eid, vx, vy, vz);
			}
			else
			{
				const auto it = trackedEntities_.find(eid);
				if (it != trackedEntities_.end() && !it->second.skip)
				{
					if (it->second.spawned)
					{
						emitEntityVelocity(eid, vx, vy, vz);
					}
					else
					{
						const auto pit = pendingObjects_.find(eid);
						if (pit != pendingObjects_.end())
						{
							pit->second.hasVel = true;
							pit->second.vx = vx;
							pit->second.vy = vy;
							pit->second.vz = vz;
						}
					}
				}
			}
			recordMovePerf(t0);
			return;
		}
		if (wid == em.status)
		{
			const auto t0 = std::chrono::steady_clock::now();
			const int32_t eid = c.i32();
			const int8_t st = c.i8();
			if (!c.ok) return;
			if (st == 2)
			{
				emitEntityHurtDedup(eid);
			}
			else if (eid == entityId_.load(std::memory_order_acquire))
			{
				emitEntityStatus(eid, st);
			}
			else
			{
				const auto it = trackedEntities_.find(eid);
				if (it != trackedEntities_.end() && !it->second.skip && it->second.spawned)
					emitEntityStatus(eid, st);
			}
			recordMovePerf(t0);
			return;
		}
		if (em.hurtAnim >= 0 && wid == em.hurtAnim)
		{
			const auto t0 = std::chrono::steady_clock::now();
			const int32_t eid = c.varint();
			(void)c.f32(); // yaw
			if (!c.ok) return;
			emitEntityHurtDedup(eid);
			recordMovePerf(t0);
			return;
		}
		if (em.damageEvent >= 0 && wid == em.damageEvent)
		{
			const auto t0 = std::chrono::steady_clock::now();
			const int32_t eid = c.varint();
			if (!c.ok) return;
			emitEntityHurtDedup(eid);
			recordMovePerf(t0);
			return;
		}
		if (wid == em.animate)
		{
			const auto t0 = std::chrono::steady_clock::now();
			const int32_t eid = c.varint();
			const uint8_t anim = c.u8();
			if (!c.ok) return;
			const bool isSelf = (eid == entityId_.load(std::memory_order_acquire));
			const auto it = isSelf ? trackedEntities_.end() : trackedEntities_.find(eid);
			if (isSelf || (it != trackedEntities_.end() && !it->second.skip && it->second.spawned))
			{
				// Map modern ClientboundAnimatePacket -> 1.5.2 Packet18Animation:
				// 0/3 swing -> 1, 1 hurt (<1.19.4) -> 2, 2 leave bed -> 3, 4 crit -> 6, 5 magic crit -> 7.
				int32_t nativeAnim = -1;
				if (anim == 0 || anim == 3) nativeAnim = 1;
				else if (anim == 1 && targetProto_ < 762) nativeAnim = 2;
				else if (anim == 2) nativeAnim = 3;
				else if (anim == 4) nativeAnim = 6;
				else if (anim == 5) nativeAnim = 7;
				if (nativeAnim > 0)
				{
					auto pkt = std::make_unique<Packet18Animation>();
					pkt->entityId = eid;
					pkt->animate = nativeAnim;
					pendingNative_.push_back(std::move(pkt));
				}
			}
			recordMovePerf(t0);
			return;
		}
		if (wid == em.equipment)
		{
			const auto t0 = std::chrono::steady_clock::now();
			const int32_t eid = c.varint();
			if (!c.ok) return;
			const auto it = trackedEntities_.find(eid);
			const bool visible = (it != trackedEntities_.end() && !it->second.skip && it->second.spawned);
			const auto hsIt = horseStates_.find(eid);
			auto emitSlot5 = [&](int32_t modernSlot, int32_t wireItemId, int8_t cnt, int16_t dmg) {
				if (!visible) return;
				if (hsIt != horseStates_.end())
				{
					// Horse armor: chest slot (1.14 - 1.20.4), body slot 6 (1.20.5+); the
					// saddle got slot 7 in 1.21.5. Java 1.6.4 keeps both in the horse metadata.
					const bool present = wireItemId >= 0 && cnt > 0;
					ByteWriter mw;
					mw.i32(eid);
					if (targetProto_ >= 770 && modernSlot == 7)
					{
						hsIt->second.saddleEquip = present;
						emitHorseFlags(eid, mw, hsIt->second);
					}
					else if (modernSlot == ((targetProto_ >= 766) ? 6 : 4))
						// iron, golden, diamond -> 1.6.4 armor 1..3; leather/copper have none there.
						dw61Int(mw, protocol::horsewire::kSlotArmor,
						        present ? protocol::horsewire::armorFromNativeItem(mapWireItem(wireItemId).id) : 0);
					else
						return;
					mw.u8(0x7Fu);
					pushNative61(40, mw.buf);
					return;
				}
				// Modern equipment slots: 0=mainhand, 1=offhand (no 1.5.2 equiv),
				// 2=feet, 3=legs, 4=chest, 5=head -> 1.5.2 Packet5 slots 0, 1, 2, 3, 4.
				int16_t nativeSlot = -1;
				if (modernSlot == 0) nativeSlot = 0;
				else if (modernSlot >= 2 && modernSlot <= 5) nativeSlot = static_cast<int16_t>(modernSlot - 1);
				if (nativeSlot < 0) return;
				ByteWriter w;
				w.i32(eid);
				w.i16(nativeSlot);
				if (wireItemId < 0 || cnt <= 0)
				{
					w.i16(-1);
				}
				else
				{
					OcProtoItem mapped = mapWireItem(wireItemId);
					if (!nativeItemExistsSafe(mapped.id))
						mapped = {1, 0};
					w.i16(mapped.id);
					w.i8(cnt);
					w.i16(mapped.damage != 0 ? mapped.damage : dmg);
					w.i16(-1); // Proto 61 Packet5PlayerInventory always carries NBT length short
				}
				pushNative61(5, w.buf);
			};
			if (targetProto_ >= 735) // 1.16+: top-bit-terminated array of (i8 slot, Slot item)
			{
				for (int guard = 0; guard < 16 && c.ok && c.left > 0; ++guard)
				{
					const uint8_t rawSlot = c.u8();
					if (!c.ok) break;
					int32_t itemId = -1; int8_t cnt = 0; int16_t dmg = 0;
					if (!readWireSlot(c, itemId, cnt, dmg)) break;
					emitSlot5(static_cast<int32_t>(rawSlot & 0x7Fu), itemId, cnt, dmg);
					if ((rawSlot & 0x80u) == 0) break;
				}
			}
			else // 1.13 - 1.15.2: single (VarInt slot, Slot item)
			{
				const int32_t slot = c.varint();
				int32_t itemId = -1; int8_t cnt = 0; int16_t dmg = 0;
				if (c.ok && readWireSlot(c, itemId, cnt, dmg))
					emitSlot5(slot, itemId, cnt, dmg);
			}
			recordMovePerf(t0);
			return;
		}
		if (wid == em.passengers)
		{
			const auto t0 = std::chrono::steady_clock::now();
			const int32_t vehicleId = c.varint();
			const int32_t count = c.varint();
			if (!c.ok || count < 0 || count > 64) return;
			std::vector<int32_t> newPass;
			newPass.reserve(static_cast<std::size_t>(count));
			for (int32_t i = 0; i < count && c.ok; ++i)
				newPass.push_back(c.varint());
			if (!c.ok) return;
			const int32_t selfId = entityId_.load(std::memory_order_acquire);
			auto canAttach = [&](int32_t pid) {
				if (pid == selfId) return true;
				const auto pit = trackedEntities_.find(pid);
				return pit != trackedEntities_.end() && !pit->second.skip && pit->second.spawned;
			};
			const auto vit = vehiclePassengers_.find(vehicleId);
			if (vit != vehiclePassengers_.end())
			{
				for (int32_t oldPid : vit->second)
				{
					if (std::find(newPass.begin(), newPass.end(), oldPid) == newPass.end() && canAttach(oldPid))
					{
						auto pkt = std::make_unique<Packet39AttachEntity>();
						pkt->entityId = oldPid;
						pkt->vehicleEntityId = -1;
						pendingNative_.push_back(std::move(pkt));
					}
				}
			}
			const auto vtit = trackedEntities_.find(vehicleId);
			const bool vehicleOk = (vehicleId == selfId) ||
			                       (vtit != trackedEntities_.end() && !vtit->second.skip && vtit->second.spawned);
			if (vehicleOk)
			{
				for (int32_t pid : newPass)
				{
					if (canAttach(pid))
					{
						auto pkt = std::make_unique<Packet39AttachEntity>();
						pkt->entityId = pid;
						pkt->vehicleEntityId = vehicleId;
						pendingNative_.push_back(std::move(pkt));
					}
				}
			}
			if (std::find(newPass.begin(), newPass.end(), selfId) != newPass.end())
			{
				// Horses and boats are driven by this client on 1.9+ (Vehicle Move).
				ModernEntityMapping vm{};
				{
					std::lock_guard<PlatformMutex> guard(stateLock_);
					const auto mit = entityMappings_.find(vehicleId);
					if (mit != entityMappings_.end())
						vm = mit->second;
				}
				selfVehicle_.store(vehicleId, std::memory_order_relaxed);
				selfVehicleDriven_ = (vm.kind == ModernEntityKind::Mob && vm.nativeId == protocol::horsewire::kNativeHorseMobId) ||
				                     (vm.kind == ModernEntityKind::Object && vm.nativeId == 1);
			}
			else if (selfVehicle_.load(std::memory_order_relaxed) == vehicleId)
			{
				selfVehicle_.store(-1, std::memory_order_relaxed);
				selfVehicleDriven_ = false;
			}
			if (newPass.empty())
				vehiclePassengers_.erase(vehicleId);
			else
				vehiclePassengers_[vehicleId] = std::move(newPass);
			recordMovePerf(t0);
			return;
		}
		if (wid == em.attach)
		{
			// 1.9+ set_entity_link is the lead: leashed mob, holder (player or knot), -1 to
			// untie. Java 1.6.4 Packet39 with attachState 1.
			const int32_t leashed = c.i32();
			const int32_t holder = c.i32();
			if (!c.ok) return;
			auto pkt = std::make_unique<Packet39AttachEntity>();
			pkt->entityId = leashed;
			// Untie comes as holder 0 (ClientboundSetEntityLinkPacket writes 0 for null), 1.6.4 uses -1.
			pkt->vehicleEntityId = holder == 0 ? -1 : holder;
			pkt->attachState = 1;
			pendingNative_.push_back(std::move(pkt));
			return;
		}
	}
	if (wid == tbl.cbRemoveEntities)
	{
		const int32_t count = (targetProto_ == 755) ? 1 : c.varint();
		std::vector<int32_t> batch;
		batch.reserve(static_cast<std::size_t>(std::max<int32_t>(0, std::min<int32_t>(count, 127))));
		auto flushBatch = [&]() {
			if (batch.empty()) return;
			ByteWriter w;
			w.u8(static_cast<uint8_t>(batch.size()));
			for (int32_t idVal : batch) w.i32(idVal);
			pushNative61(29, w.buf);
			batch.clear();
		};
		for (int32_t i = 0; i < count && c.ok; ++i)
		{
			const int32_t eid = c.varint();
			if (!c.ok) break;
			{
				std::lock_guard<PlatformMutex> guard(stateLock_);
				entityMappings_.erase(eid);
			}
			pendingObjects_.erase(eid);
			trackedEntities_.erase(eid);
			vehiclePassengers_.erase(eid);
			horseStates_.erase(eid);
			batch.push_back(eid);
			if (batch.size() == 127)
				flushBatch();
		}
		flushBatch();
		return;
	}
	{
		const HorseIds hid = horseIdsForProto(targetProto_);
		if (hid.cbVehicleMove >= 0 && wid == hid.cbVehicleMove)
		{
			// The server refused our Vehicle Move: put the mount where it says.
			const double x = c.f64(), y = c.f64(), z = c.f64();
			const float yaw = c.f32(), pitch = c.f32();
			const int32_t veh = selfVehicle_.load(std::memory_order_relaxed);
			if (!c.ok || veh < 0) return;
			const auto it = trackedEntities_.find(veh);
			if (it == trackedEntities_.end()) return;
			TrackedEntity &te = it->second;
			te.x4096 = static_cast<int64_t>(std::floor(x * 4096.0));
			te.y4096 = static_cast<int64_t>(std::floor(y * 4096.0));
			te.z4096 = static_cast<int64_t>(std::floor(z * 4096.0));
			te.yaw = degToByteAngle(yaw);
			te.pitch = degToByteAngle(pitch);
			const bool driven = selfVehicleDriven_;
			selfVehicleDriven_ = false; // let this one through
			emitEntityTeleport(veh, te);
			selfVehicleDriven_ = driven;
			return;
		}
		if (hid.cbAttributes >= 0 && wid == hid.cbAttributes)
		{
			// Horses only (speed, jump strength, max health -> Java 1.6.4 Packet44); the
			// player's own attributes stay as in the 61 dialect.
			const int32_t eid = c.varint();
			if (!c.ok || horseStates_.find(eid) == horseStates_.end()) return;
			const int32_t count = (targetProto_ >= 755) ? c.varint() : c.i32();
			if (!c.ok || count < 0 || count > 64) return;
			ByteWriter body;
			int32_t kept = 0;
			for (int32_t i = 0; i < count && c.ok; ++i)
			{
				std::string name;
				if (targetProto_ >= 766)
				{
					const int32_t key = c.varint();
					if (key == hid.attrSpeed) name = "generic.movementSpeed";
					else if (key == hid.attrJump) name = "horse.jumpStrength";
					else if (key == hid.attrMaxHealth) name = "generic.maxHealth";
				}
				else
					name = protocol::horsewire::attributeName164(c.utf8String());
				const double base = c.f64();
				const int32_t mods = c.varint();
				if (!c.ok || mods < 0 || mods > 64) return;
				ByteWriter one;
				one.str16BE(name);
				one.f64(base);
				int16_t keptMods = 0;
				ByteWriter modBytes;
				for (int32_t m = 0; m < mods && c.ok; ++m)
				{
					if (targetProto_ >= 767)
					{
						// 1.21+: modifiers are named by a resource id, not a UUID; 1.6.4 cannot
						// match them, and horses carry none of their own.
						(void)c.utf8String();
						(void)c.f64();
						(void)c.i8();
						continue;
					}
					const int64_t msb = c.i64();
					const int64_t lsb = c.i64();
					const double amount = c.f64();
					const int8_t op = c.i8();
					modBytes.i64(msb); modBytes.i64(lsb); modBytes.f64(amount); modBytes.i8(op);
					++keptMods;
				}
				if (!c.ok) return;
				if (name.empty()) continue;
				one.i16(keptMods);
				one.bytes(modBytes.buf.data(), modBytes.buf.size());
				body.bytes(one.buf.data(), one.buf.size());
				++kept;
			}
			if (kept == 0) return;
			ByteWriter w;
			w.i32(eid); w.i32(kept);
			w.bytes(body.buf.data(), body.buf.size());
			pushNative61(44, w.buf);
			return;
		}
		if (hid.cbHorseScreen >= 0 && wid == hid.cbHorseScreen)
		{
			// Horse/donkey/mule inventory -> Java 1.6.4 Packet100 type 11 with the horse id.
			const int32_t wId = (targetProto_ >= 768) ? c.varint() : static_cast<int32_t>(c.u8());
			const int32_t slots = c.varint();
			const int32_t horseId = c.i32();
			if (!c.ok) return;
			uint8_t type = 0;
			{
				std::lock_guard<PlatformMutex> guard(stateLock_);
				const auto mit = entityMappings_.find(horseId);
				if (mit != entityMappings_.end()) type = mit->second.variant;
				openWindows_[static_cast<uint8_t>(wId)] = WindowKind::Generic;
			}
			ByteWriter w; w.u8(static_cast<uint8_t>(wId)); w.u8(11);
			w.str16BE(protocol::horsewire::windowTitleKey(type));
			w.u8(static_cast<uint8_t>(std::max<int32_t>(0, std::min<int32_t>(255, slots))));
			w.u8(0); // not provided: the client translates the entity.*.name key
			w.i32(horseId);
			pushNative61(100, w.buf);
			return;
		}
	}
	if (wid == tbl.cbOpenScreen)
	{
		const uint8_t nativeWid = static_cast<uint8_t>(c.varint());
		int32_t slotCount = 27;
		WindowKind wk = WindowKind::Generic;
		uint8_t nativeType = 0;
		if (targetProto_ >= 477)
		{
			const int32_t mt = c.varint();
			// 1.21+ (767+) inserted crafter_3x3 at menu ID 7, shifting brewing/crafting/enchantment/furnace by +1
			// (verified against 26.2 registries.json minecraft:menu).
			const int32_t shift = (targetProto_ >= 767) ? 1 : 0;
			if (mt >= 0 && mt <= 5) { slotCount = (mt + 1) * 9; nativeType = 0; }
			else if (mt == 11 + shift) { slotCount = 10; nativeType = 1; wk = WindowKind::Crafting; }
			else if (mt == 13 + shift) { slotCount = 3; nativeType = 2; wk = WindowKind::Furnace; }
			else if (mt == 12 + shift) { slotCount = 2; nativeType = 4; wk = WindowKind::Enchantment; }
			else if (mt == 10 + shift) { slotCount = 4; nativeType = 5; wk = WindowKind::Brewing; }
		}
		else
		{
			const std::string wt = c.utf8String();
			(void)c.utf8String(); // title
			slotCount = static_cast<int32_t>(c.u8());
			if (wt == "EntityHorse")
			{
				// 1.13: the horse inventory is still Open Window + the horse entity id.
				const int32_t horseId = c.i32();
				if (!c.ok) return;
				uint8_t type = 0;
				{
					std::lock_guard<PlatformMutex> guard(stateLock_);
					const auto mit = entityMappings_.find(horseId);
					if (mit != entityMappings_.end()) type = mit->second.variant;
					openWindows_[nativeWid] = WindowKind::Generic;
				}
				ByteWriter hw; hw.u8(nativeWid); hw.u8(11);
				hw.str16BE(protocol::horsewire::windowTitleKey(type));
				hw.u8(static_cast<uint8_t>(std::max<int32_t>(0, std::min<int32_t>(255, slotCount))));
				hw.u8(0);
				hw.i32(horseId);
				pushNative61(100, hw.buf);
				return;
			}
			if (wt.find("crafting") != std::string::npos || wt.find("workbench") != std::string::npos)
			{ nativeType = 1; wk = WindowKind::Crafting; }
			else if (wt.find("furnace") != std::string::npos)
			{ nativeType = 2; wk = WindowKind::Furnace; }
			else if (wt.find("enchant") != std::string::npos)
			{ nativeType = 4; wk = WindowKind::Enchantment; }
		}
		{
			std::lock_guard<PlatformMutex> guard(stateLock_);
			openWindows_[nativeWid] = wk;
		}
		ByteWriter w; w.u8(nativeWid); w.u8(nativeType); w.str16BE("Container");
		w.u8(static_cast<uint8_t>(std::max<int32_t>(1, std::min<int32_t>(54, slotCount))));
		w.u8(0); // Proto 61 Packet100OpenWindow: useProvidedWindowTitle = false
		pushNative61(100, w.buf);
		return;
	}
	if (wid == tbl.cbCloseScreen)
	{
		// 1.21.2+ (768+) uses ByteBufCodecs.CONTAINER_ID (VarInt), verified in 26.2 jar.
		const int32_t wId = (targetProto_ >= 768) ? c.varint() : static_cast<int32_t>(c.u8());
		if (!c.ok) return;
		{
			std::lock_guard<PlatformMutex> guard(stateLock_);
			openWindows_.erase(static_cast<uint8_t>(wId));
			containerStateIds_.erase(wId);
		}
		ByteWriter w; w.u8(static_cast<uint8_t>(wId));
		pushNative61(101, w.buf);
		return;
	}
	if (wid == tbl.cbWindowData)
	{
		const int32_t wId = (targetProto_ >= 768) ? c.varint() : static_cast<int32_t>(c.u8());
		int16_t prop = c.i16();
		const int16_t val = c.i16();
		if (!c.ok) return;
		bool isFurnace = false;
		{
			std::lock_guard<PlatformMutex> guard(stateLock_);
			const auto it = openWindows_.find(static_cast<uint8_t>(wId));
			isFurnace = (it != openWindows_.end() && it->second == WindowKind::Furnace);
		}
		if (isFurnace)
		{
			if (prop == 0) prop = 1; else if (prop == 1) prop = 2; else if (prop == 2) prop = 0;
		}
		ByteWriter w; w.u8(static_cast<uint8_t>(wId)); w.i16(prop); w.i16(val);
		pushNative61(105, w.buf);
		return;
	}
	if (wid == tbl.cbSetSlot)
	{
		// 1.21.2+ (768+) encodes containerId as VarInt (including -1 = cursor slot, 5 bytes on wire!).
		const int32_t wId = (targetProto_ >= 768) ? c.varint() : static_cast<int32_t>(c.i8());
		if (targetProto_ >= 756)
		{
			const int32_t stateId = c.varint();
			if (c.ok && wId >= 0)
			{
				std::lock_guard<PlatformMutex> guard(stateLock_);
				containerStateIds_[wId] = stateId;
			}
		}
		int16_t slot = c.i16();
		int32_t itemId = -1; int8_t cnt = 0; int16_t dmg = 0;
		if (!readWireSlot(c, itemId, cnt, dmg)) return;
		bool isEnchant = false;
		if (wId >= 0)
		{
			std::lock_guard<PlatformMutex> guard(stateLock_);
			const auto it = openWindows_.find(static_cast<uint8_t>(wId));
			isEnchant = (it != openWindows_.end() && it->second == WindowKind::Enchantment);
		}
		if (isEnchant)
		{
			if (slot == 1) return;
			if (slot >= 2) slot = static_cast<int16_t>(slot - 1);
		}
		ByteWriter w; w.u8(static_cast<uint8_t>(static_cast<int8_t>(wId))); w.i16(slot);
		emitNativeSlot(itemId, cnt, dmg, w);
		pushNative61(103, w.buf);
		return;
	}
	if (tbl.cbSetCursorItem >= 0 && wid == tbl.cbSetCursorItem)
	{
		// 1.21.2+ (768+) split cursor slot updates out of SetSlot(-1,-1) into ClientboundSetCursorItemPacket.
		int32_t itemId = -1; int8_t cnt = 0; int16_t dmg = 0;
		if (!readWireSlot(c, itemId, cnt, dmg)) return;
		ByteWriter w; w.u8(static_cast<uint8_t>(-1)); w.i16(-1);
		emitNativeSlot(itemId, cnt, dmg, w);
		pushNative61(103, w.buf);
		return;
	}
	if (wid == tbl.cbSetContent)
	{
		const int32_t wId = (targetProto_ >= 768) ? c.varint() : static_cast<int32_t>(c.u8());
		if (targetProto_ >= 756)
		{
			const int32_t stateId = c.varint();
			if (c.ok && wId >= 0)
			{
				std::lock_guard<PlatformMutex> guard(stateLock_);
				containerStateIds_[wId] = stateId;
			}
		}
		const int32_t count = (targetProto_ >= 756) ? c.varint() : static_cast<int32_t>(c.i16());
		if (!c.ok || count < 0 || count > 256) return;
		std::vector<int32_t> ids(static_cast<std::size_t>(count), -1);
		std::vector<int8_t> cnts(static_cast<std::size_t>(count), 0);
		std::vector<int16_t> dmgs(static_cast<std::size_t>(count), 0);
		int32_t decodedCount = 0;
		for (int32_t i = 0; i < count; ++i)
		{
			if (!readWireSlot(c, ids[i], cnts[i], dmgs[i]))
				break;
			++decodedCount;
		}
		if (decodedCount == count)
		{
			ByteWriter w; w.u8(static_cast<uint8_t>(wId)); w.i16(static_cast<int16_t>(count));
			for (int32_t i = 0; i < count; ++i)
				emitNativeSlot(ids[i], cnts[i], dmgs[i], w);
			pushNative61(104, w.buf);
			// 1.17.1+ (756+) trails SetContent with the carried cursor ItemStack; sync it to native windowId=-1.
			if (targetProto_ >= 756 && c.left > 0)
			{
				int32_t curId = -1; int8_t curCnt = 0; int16_t curDmg = 0;
				if (readWireSlot(c, curId, curCnt, curDmg))
				{
					ByteWriter cw; cw.u8(static_cast<uint8_t>(-1)); cw.i16(-1);
					emitNativeSlot(curId, curCnt, curDmg, cw);
					pushNative61(103, cw.buf);
				}
			}
		}
		else
		{
			// Emit decoded prefix individually if a complex 1.20.5 component stopped mid-array
			for (int32_t i = 0; i < decodedCount; ++i)
			{
				ByteWriter w; w.u8(static_cast<uint8_t>(wId)); w.i16(static_cast<int16_t>(i));
				emitNativeSlot(ids[i], cnts[i], dmgs[i], w);
				pushNative61(103, w.buf);
			}
		}
		return;
	}
	if (tbl.cbHeldItem >= 0 && wid == tbl.cbHeldItem)
	{
		// The server keeps the selected hotbar slot in the player's save and sends it on join.
		// It used to be swallowed (Packet16 was serverbound-only in the 1.2.5 base), so after a
		// reconnect the client showed slot 0 while the server still had, e.g., slot 3: B/Q
		// dropped from an empty slot on the server and nothing fell, and blocks placed were
		// the wrong ones (17-12, 1.20.1). Packet16 is clientbound too since 1.3 (Java
		// NetClientHandler.handleBlockItemSwitch), and our client handles it.
		const int32_t held = (targetProto_ >= 768) ? c.varint() : static_cast<int32_t>(c.i8());
		if (c.ok && held >= 0 && held < 9)
		{
			ByteWriter w;
			w.i16(static_cast<int16_t>(held));
			pushNative61(16, w.buf);
		}
		return;
	}
	if (tbl.cbPlayerInfoUpdate >= 0 && wid == tbl.cbPlayerInfoUpdate)
	{
		const uint8_t mask = c.u8();
		const int32_t count = c.varint();
		for (int32_t i = 0; i < count && i < 1024 && c.ok; ++i)
		{
			uint8_t u[16];
			if (!c.bytes(u, 16)) break;
			const std::string key = uuidToString(u);
			std::string name;
			int32_t ping = 0;
			if (mask & 0x01u)
			{
				name = c.utf8String();
				const int32_t pc = c.varint();
				for (int32_t p = 0; p < pc && c.ok; ++p)
				{
					(void)c.utf8String(); (void)c.utf8String();
					if (c.u8()) (void)c.utf8String();
				}
				if (!name.empty()) playerNames_[key] = name;
			}
			if (mask & 0x02u)
			{
				if (c.u8())
				{
					uint8_t su[16];
					if (!c.bytes(su, 16)) break;
					(void)c.i64();
					const int32_t kl = c.varint();
					if (kl < 0 || !c.need(static_cast<std::size_t>(kl))) break;
					c.p += kl; c.left -= static_cast<std::size_t>(kl);
					const int32_t sl = c.varint();
					if (sl < 0 || !c.need(static_cast<std::size_t>(sl))) break;
					c.p += sl; c.left -= static_cast<std::size_t>(sl);
				}
			}
			if (mask & 0x04u) (void)c.varint();
			if (mask & 0x08u) (void)c.u8();
			if (mask & 0x10u) ping = c.varint();
			if (mask & 0x20u) { if (c.u8()) { if (targetProto_ >= 765) (void)skipJavaNbtRoot(c, false); else (void)c.utf8String(); } }
			if (mask & 0x40u) (void)c.varint();
			if (mask & 0x80u) (void)c.u8();
			const auto it = playerNames_.find(key);
			if (it != playerNames_.end() && ((mask & 0x01u) || (mask & 0x10u)))
			{
				ByteWriter w;
				w.str16BE(truncateUtf8Safe(it->second, 16));
				w.u8(1);
				w.i16(static_cast<int16_t>(std::max<int32_t>(0, std::min<int32_t>(32767, ping))));
				pushNative61(201, w.buf);
			}
		}
		return;
	}
	if (tbl.cbPlayerInfoRemove >= 0 && wid == tbl.cbPlayerInfoRemove)
	{
		const int32_t count = c.varint();
		for (int32_t i = 0; i < count && c.ok; ++i)
		{
			uint8_t u[16];
			if (!c.bytes(u, 16)) break;
			const auto it = playerNames_.find(uuidToString(u));
			if (it != playerNames_.end())
			{
				ByteWriter w;
				w.str16BE(truncateUtf8Safe(it->second, 16)); w.u8(0); w.i16(0);
				pushNative61(201, w.buf);
				playerNames_.erase(it);
			}
		}
		return;
	}
	if (tbl.cbPlayerInfo >= 0 && wid == tbl.cbPlayerInfo)
	{
		const int32_t action = c.varint();
		const int32_t count = c.varint();
		for (int32_t i = 0; i < count && i < 1024 && c.ok; ++i)
		{
			uint8_t u[16];
			if (!c.bytes(u, 16)) break;
			const std::string key = uuidToString(u);
			if (action == 0)
			{
				const std::string name = c.utf8String();
				const int32_t pc = c.varint();
				for (int32_t p = 0; p < pc && c.ok; ++p)
				{
					(void)c.utf8String(); (void)c.utf8String();
					if (c.u8()) (void)c.utf8String();
				}
				(void)c.varint();
				const int32_t ping = c.varint();
				if (c.u8()) (void)c.utf8String();
				if (targetProto_ >= 759 && c.u8())
				{
					(void)c.i64();
					const int32_t kl = c.varint(); if (kl > 0 && c.need(kl)) { c.p += kl; c.left -= kl; }
					const int32_t sl = c.varint(); if (sl > 0 && c.need(sl)) { c.p += sl; c.left -= sl; }
				}
				if (!c.ok) break;
				if (!name.empty()) playerNames_[key] = name;
				ByteWriter w; w.str16BE(truncateUtf8Safe(name.empty() ? "Player" : name, 16));
				w.u8(1); w.i16(static_cast<int16_t>(std::max<int32_t>(0, std::min<int32_t>(32767, ping))));
				pushNative61(201, w.buf);
			}
			else if (action == 1) (void)c.varint();
			else if (action == 2)
			{
				const int32_t ping = c.varint();
				const auto it = playerNames_.find(key);
				if (it != playerNames_.end())
				{
					ByteWriter w; w.str16BE(truncateUtf8Safe(it->second, 16));
					w.u8(1); w.i16(static_cast<int16_t>(std::max<int32_t>(0, std::min<int32_t>(32767, ping))));
					pushNative61(201, w.buf);
				}
			}
			else if (action == 3) { if (c.u8()) (void)c.utf8String(); }
			else if (action == 4)
			{
				const auto it = playerNames_.find(key);
				if (it != playerNames_.end())
				{
					ByteWriter w; w.str16BE(truncateUtf8Safe(it->second, 16));
					w.u8(0); w.i16(0);
					pushNative61(201, w.buf);
					playerNames_.erase(it);
				}
			}
		}
		return;
	}
	if (tbl.cbResourcePack >= 0 && wid == tbl.cbResourcePack)
	{
		if (targetProto_ >= 765)
		{
			uint8_t u[16];
			if (c.bytes(u, 16))
			{
				for (int st : {3, 0})
				{
					ByteWriter r; r.bytes(u, 16); r.varint(st);
					(void)writeNettyFrame(os, thresh, tbl.sbResourcePack, r.buf.data(), r.buf.size(), true);
				}
			}
		}
		else
		{
			const std::string url = c.utf8String();
			const std::string hash = c.utf8String();
			(void)url; (void)hash;
			for (int st : {3, 0})
			{
				ByteWriter r; r.varint(st);
				(void)writeNettyFrame(os, thresh, tbl.sbResourcePack, r.buf.data(), r.buf.size(), true);
			}
		}
		return;
	}
}

void ModernJavaAdapter::writePlay(uint8_t nativeId, const uint8_t *payload, std::size_t len,
                                  std::ostream &os)
{
	const ModernWireTable tbl = tableForModernProto(targetProto_);
	const int thresh = compressionThreshold_.load(std::memory_order_acquire);
	ByteCursor c(payload, len);

	switch (nativeId)
	{
	case 0:
	{
		ByteWriter w; w.i64(static_cast<int64_t>(c.i32()));
		(void)writeNettyFrame(os, thresh, tbl.sbKeepAlive, w.buf.data(), w.buf.size(), true);
		break;
	}
	case 3:
	{
		std::string msg = truncateUtf8Safe(c.str16BE(119), 256);
		if (targetProto_ < 759)
		{
			ByteWriter w; w.utf8String(msg);
			(void)writeNettyFrame(os, thresh, tbl.sbChat, w.buf.data(), w.buf.size(), true);
			break;
		}
		// 1.19+ (user 15-12: "/gamemode 1" on 1.20.1 kicked us, "readerIndex(13) + length(8) exceeds
		// writerIndex(13)"): chat carries timestamp + salt + signature/last-seen fields, and "/commands"
		// go in their own packet without the slash. Ids: ChatCommand sits right before Chat in
		// 1.19-1.20.4 and two before it from 1.20.5 (chat_command, chat_command_signed, chat).
		// Unsigned everywhere: our offline/unsigned client has no chat session key.
		const int64_t ts = static_cast<int64_t>(std::time(nullptr)) * 1000;
		auto lastSeen = [&](ByteWriter &w) {
			if (targetProto_ >= 761)
			{
				w.varint(0);          // last-seen offset
				w.u8(0); w.u8(0); w.u8(0); // fixed BitSet(20) acknowledged = none
				if (targetProto_ >= 770)
					w.u8(0);          // 1.21.5+ checksum (0 = not checked)
			}
			else if (targetProto_ >= 760)
			{
				w.varint(0);          // last-seen entries
				w.u8(0);              // no last-received message
			}
		};
		if (!msg.empty() && msg[0] == '/')
		{
			ByteWriter w; w.utf8String(msg.substr(1));
			if (targetProto_ < 766)
			{
				w.i64(ts); w.i64(0);      // timestamp, salt
				w.varint(0);              // argument signatures
				if (targetProto_ < 761)
					w.u8(0);              // signed preview
				lastSeen(w);
			}
			const int cmdId = tbl.sbChat - (targetProto_ >= 766 ? 2 : 1);
			(void)writeNettyFrame(os, thresh, cmdId, w.buf.data(), w.buf.size(), true);
			break;
		}
		ByteWriter w; w.utf8String(msg);
		w.i64(ts); w.i64(0);              // timestamp, salt
		if (targetProto_ >= 761)
			w.u8(0);                      // no signature
		else
		{
			w.varint(0);                  // empty signature
			w.u8(0);                      // signed preview
		}
		lastSeen(w);
		(void)writeNettyFrame(os, thresh, tbl.sbChat, w.buf.data(), w.buf.size(), true);
		break;
	}
	case 7:
	{
		(void)c.i32();
		const int32_t targetEid = c.i32();
		const int32_t act = c.u8();
		if (!c.ok) break;
		if (act == 1)
		{
			// ServerGamePacketListenerImpl::handleAttack (26.2 jar) and handleInteract (<26.2)
			// immediately disconnect with "multiplayer.disconnect.invalid_entity_attacked" if
			// the client attacks self, ItemEntity, ExperienceOrb, or non-attackable AbstractArrow
			// (arrow/spectral_arrow/trident). Filter those here as defense-in-depth.
			if (targetEid <= 0 || targetEid == entityId_.load(std::memory_order_acquire))
				break;
			bool blocked = false;
			{
				std::lock_guard<PlatformMutex> guard(stateLock_);
				const auto it = entityMappings_.find(targetEid);
				if (it != entityMappings_.end() && it->second.isNonAttackable())
					blocked = true;
			}
			if (blocked)
				break;
		}
		if (targetProto_ >= 776)
		{
			// 26.2 (checked in the 26.2 server jar, user 14-12: hitting a pig got us kicked with
			// "Failed to decode packet serverbound/minecraft:interact"): attacking moved to its own
			// packet ServerboundAttackPacket (id 1, just VarInt entityId), and Interact became
			// VarInt entityId, VarInt hand, LpVec3 location (one 0 byte = zero vector), bool sneaking.
			ByteWriter w; w.varint(targetEid);
			if (act == 1)
			{
				(void)writeNettyFrame(os, thresh, 1, w.buf.data(), w.buf.size());
				break;
			}
			w.varint(0); // main hand
			w.u8(0);     // LpVec3 zero
			w.u8(0);     // not sneaking
			(void)writeNettyFrame(os, thresh, tbl.sbInteract, w.buf.data(), w.buf.size());
			break;
		}
		ByteWriter w; w.varint(targetEid); w.varint(act == 1 ? 1 : 0);
		// The hand follows "interact" since 1.9, not since 1.16: a 1.14.4 server kicked us with
		// "readerIndex(3) + length(1) exceeds writerIndex(3)" on opening a chest minecart.
		if (act == 0) w.varint(0);
		if (targetProto_ >= 755) w.u8(0); // sneaking boolean
		(void)writeNettyFrame(os, thresh, tbl.sbInteract, w.buf.data(), w.buf.size());
		break;
	}
	case 19:
	{
		// Java 1.6.4 Packet19 with the horse actions (Packet::hasHorseWire): 6 charged jump
		// (aux = power 0..100) -> start_riding_jump, 7 -> open_inventory. 1.21.9 dropped
		// the sneak actions, so both moved down by two. Sneak/sprint stay unsent, as before.
		(void)c.i32();
		const uint8_t action = c.u8();
		const int32_t aux = c.left >= 4 ? c.i32() : 0;
		const HorseIds hid = horseIdsForProto(targetProto_);
		if (!c.ok || hid.sbEntityAction < 0 || (action != 6 && action != 7)) break;
		const int base = (targetProto_ >= 773) ? 3 : 5;
		ByteWriter w;
		w.varint(entityId_.load(std::memory_order_acquire));
		w.varint(action == 6 ? base : base + 2);
		w.varint(action == 6 ? std::max<int32_t>(0, std::min<int32_t>(100, aux)) : 0);
		(void)writeNettyFrame(os, thresh, hid.sbEntityAction, w.buf.data(), w.buf.size());
		break;
	}
	case 27:
	{
		// Java 1.6.4 Packet27 while riding -> Steer Vehicle (< 1.21.2: strafe, forward,
		// 1 jump / 2 dismount) or Player Input (1.21.2+: key bits, shift dismounts), then
		// Vehicle Move with the position of the horse/boat this client drives.
		const float strafe = c.f32();
		const float forward = c.f32();
		const bool jump = c.u8() != 0;
		const bool sneak = c.u8() != 0;
		const bool hasPos = c.left >= 1 && c.u8() != 0;
		if (!c.ok) break;
		const HorseIds hid = horseIdsForProto(targetProto_);
		if (hid.sbInput >= 0)
		{
			int flags = 0;
			if (forward > 0.05f) flags |= 0x01;
			else if (forward < -0.05f) flags |= 0x02;
			if (strafe > 0.05f) flags |= 0x04;      // moveStrafing > 0 is left
			else if (strafe < -0.05f) flags |= 0x08;
			if (jump) flags |= 0x10;
			if (sneak) flags |= 0x20;
			if (flags != lastInputFlags_)
			{
				// Vanilla sends it on change only.
				ByteWriter w; w.u8(static_cast<uint8_t>(flags));
				(void)writeNettyFrame(os, thresh, hid.sbInput, w.buf.data(), w.buf.size());
				lastInputFlags_ = flags;
			}
		}
		else if (hid.sbSteer >= 0)
		{
			ByteWriter w;
			w.f32(strafe); w.f32(forward);
			w.u8(static_cast<uint8_t>((jump ? 1 : 0) | (sneak ? 2 : 0)));
			(void)writeNettyFrame(os, thresh, hid.sbSteer, w.buf.data(), w.buf.size());
		}
		if (hasPos && hid.sbVehicleMove >= 0)
		{
			const double vx = c.f64(), vy = c.f64(), vz = c.f64();
			const float vyaw = c.f32(), vpitch = c.f32();
			const bool vground = c.u8() != 0;
			if (!c.ok) break;
			ByteWriter w;
			w.f64(vx); w.f64(vy); w.f64(vz); w.f32(vyaw); w.f32(vpitch);
			if (targetProto_ >= 770) w.u8(vground ? 1 : 0); // 1.21.5 added on-ground
			(void)writeNettyFrame(os, thresh, hid.sbVehicleMove, w.buf.data(), w.buf.size());
		}
		break;
	}
	case 10: case 11: case 12: case 13:
	{
		if (nativeId != 12 && lastInputFlags_ != 0)
		{
			// Off the mount again: 1.21.2+ keeps the last Player Input (a held shift would
			// leave us sneaking server-side), so release the keys once.
			const HorseIds hid = horseIdsForProto(targetProto_);
			if (hid.sbInput >= 0)
			{
				ByteWriter rw; rw.u8(0);
				(void)writeNettyFrame(os, thresh, hid.sbInput, rw.buf.data(), rw.buf.size());
			}
			lastInputFlags_ = 0;
		}
		double x = 0, y = 0, z = 0; float yaw = 0, pitch = 0;
		const bool hasPos = (nativeId == 11 || nativeId == 13);
		const bool hasRot = (nativeId == 12 || nativeId == 13);
		if (hasPos) { x = c.f64(); y = c.f64(); (void)c.f64(); z = c.f64(); }
		if (hasRot) { yaw = c.f32(); pitch = c.f32(); }
		const uint8_t g = c.u8();
		if (!c.ok) break;
		ByteWriter w;
		int sid = tbl.sbStatusOnly;
		if (hasPos && hasRot) { sid = tbl.sbPosRot; w.f64(x); w.f64(y); w.f64(z); w.f32(yaw); w.f32(pitch); }
		else if (hasPos) { sid = tbl.sbPos; w.f64(x); w.f64(y); w.f64(z); }
		else if (hasRot) { sid = tbl.sbRot; w.f32(yaw); w.f32(pitch); }
		w.u8(g);
		(void)writeNettyFrame(os, thresh, sid, w.buf.data(), w.buf.size());
		break;
	}
	case 14:
	{
		const int32_t st = c.u8();
		const int32_t x = c.i32(), y = c.u8(), z = c.i32(), face = c.u8();
		ByteWriter w; w.varint(st);
		// 1.13 still packs block positions as x,y,z; 1.14 moved y to the low bits.
		if (targetProto_ >= 477) w.position114(x, y, z);
		else w.position18(x, y, z);
		w.u8(static_cast<uint8_t>(face));
		if (targetProto_ >= 759) w.varint(0); // sequence
		(void)writeNettyFrame(os, thresh, tbl.sbPlayerAction, w.buf.data(), w.buf.size());
		break;
	}
	case 15:
	{
		const int32_t x = c.i32(), y = c.u8(), z = c.i32();
		const int8_t dir = c.i8();
		float cx = 0.5f, cy = 0.5f, cz = 0.5f;
		if (skipNativeSlot(c) && c.left >= 3)
		{
			cx = std::max(0.0f, std::min(1.0f, static_cast<float>(c.u8()) / 16.0f));
			cy = std::max(0.0f, std::min(1.0f, static_cast<float>(c.u8()) / 16.0f));
			cz = std::max(0.0f, std::min(1.0f, static_cast<float>(c.u8()) / 16.0f));
		}
		if (x == -1 && y == 255 && z == -1 && dir == -1)
		{
			ByteWriter w; w.varint(0);
			if (targetProto_ >= 759) w.varint(0);
			if (targetProto_ >= 768) { w.f32(lastYaw_); w.f32(lastPitch_); }
			(void)writeNettyFrame(os, thresh, tbl.sbUseItem, w.buf.data(), w.buf.size());
		}
		else
		{
			ByteWriter w;
			if (targetProto_ >= 477)
			{
				w.varint(0); // hand first in 1.14+!
				w.position114(x, y, z);
				w.varint(dir);
				w.f32(cx); w.f32(cy); w.f32(cz);
				w.u8(0); // insideBlock
				if (targetProto_ >= 768) w.u8(0); // worldBorderHit
				if (targetProto_ >= 759) w.varint(0); // sequence
			}
			else
			{
				w.position18(x, y, z); w.varint(dir); w.varint(0);
				w.f32(cx); w.f32(cy); w.f32(cz);
			}
			(void)writeNettyFrame(os, thresh, tbl.sbUseItemOn, w.buf.data(), w.buf.size());
		}
		break;
	}
	case 16:
	{
		const int16_t slot = c.i16();
		if (!c.ok || tbl.sbHeldItem < 0) break;
		ByteWriter w; w.i16(slot);
		(void)writeNettyFrame(os, thresh, tbl.sbHeldItem, w.buf.data(), w.buf.size());
		break;
	}
	case 101:
	{
		const uint8_t wid = c.u8();
		if (!c.ok) break;
		{
			std::lock_guard<PlatformMutex> guard(stateLock_);
			openWindows_.erase(wid);
			containerStateIds_.erase(static_cast<int32_t>(wid));
		}
		ByteWriter w;
		if (targetProto_ >= 768) w.varint(static_cast<int32_t>(wid));
		else w.u8(wid);
		(void)writeNettyFrame(os, thresh, tbl.sbWindowClose, w.buf.data(), w.buf.size());
		break;
	}
	case 102:
	{
		const uint8_t wid = c.u8();
		int16_t slot = c.i16();
		const int8_t btn = c.i8();
		const int16_t act = c.i16();
		// Proto 61 Packet102WindowClick carries click mode byte (0..6) directly.
		const int32_t clickMode = std::max<int32_t>(0, std::min<int32_t>(6, static_cast<int32_t>(c.u8())));
		if (!c.ok) break;
		bool isEnchant = false;
		int32_t stateId = 0;
		{
			std::lock_guard<PlatformMutex> guard(stateLock_);
			const auto it = openWindows_.find(wid);
			isEnchant = (it != openWindows_.end() && it->second == WindowKind::Enchantment);
			const auto stIt = containerStateIds_.find(static_cast<int32_t>(wid));
			if (stIt != containerStateIds_.end())
				stateId = stIt->second;
		}
		if (isEnchant && slot >= 1)
			slot = static_cast<int16_t>(slot + 1);
		ByteWriter w;
		// 1.21.2+ (768+) uses ByteBufCodecs.CONTAINER_ID (VarInt) for containerId.
		if (targetProto_ >= 768) w.varint(static_cast<int32_t>(wid));
		else w.u8(wid);
		if (targetProto_ >= 756) w.varint(stateId);
		w.i16(slot); w.i8(btn);
		if (targetProto_ < 755) w.i16(act);
		w.varint(clickMode);
		if (targetProto_ >= 755) w.varint(0); // changedSlots count = 0
		if (targetProto_ >= 770)
		{
			// 1.21.5+ (770..777, verified in 26.2 ServerboundContainerClickPacket & HashedStack):
			// carriedItem switched from ItemStack (VarInt count first) to HashedStack
			// (ByteBufCodecs.optional: 0x00 = EMPTY, 0x01 + VarInt itemId + VarInt count + patchMap).
			// Sending writeNativeSlotToWire() wrote count>0 as the boolean + leftover bytes and
			// triggered "Failed to decode packet 'serverbound/minecraft:container_click'".
			// Native 1.5.2 Packet102 carries the clicked slot's old stack, not the cursor stack;
			// send HashedStack.EMPTY (0x00) so the server executes clicked() and broadcasts the
			// authoritative cursor via ClientboundSetCursorItemPacket.
			if (!skipNativeSlot(c))
				break;
			w.u8(0); // HashedStack.EMPTY
			(void)writeNettyFrame(os, thresh, tbl.sbWindowClick, w.buf.data(), w.buf.size());
		}
		else if (targetProto_ >= 766)
		{
			// 1.20.5 - 1.21.4: ItemStack.OPTIONAL_STREAM_CODEC (VarInt count = 0 => empty);
			// avoids passing unmapped native item IDs to the item registry codec.
			if (!skipNativeSlot(c))
				break;
			w.varint(0); // ItemStack.EMPTY
			(void)writeNettyFrame(os, thresh, tbl.sbWindowClick, w.buf.data(), w.buf.size());
		}
		else if (writeNativeSlotToWire(c, w))
		{
			(void)writeNettyFrame(os, thresh, tbl.sbWindowClick, w.buf.data(), w.buf.size());
		}
		break;
	}
	case 107:
	{
		const int16_t slot = c.i16();
		// Slot -1 is the creative "throw this stack" request (GuiContainerCreative drop outside the
		// window). 1.13+ servers still read any negative slot as a drop (handleSetCreativeModeSlot:
		// "slot < 0" -> player.drop), so it must pass; it used to be filtered out and creative drops
		// never reached a 1.20.1 server (user 17-12).
		if (slot < -1 || slot > 44) break;
		ByteWriter w; w.i16(slot);
		if (writeNativeSlotToWire(c, w))
			(void)writeNettyFrame(os, thresh, tbl.sbCreativeSlot, w.buf.data(), w.buf.size());
		break;
	}
	case 130:
	{
		const int32_t x = c.i32(), y = c.i16(), z = c.i32();
		ByteWriter w;
		if (targetProto_ >= 477) w.position114(x, y, z);
		else w.position18(x, y, z);
		if (targetProto_ >= 763) w.u8(1); // isFrontText
		for (int i = 0; i < 4; ++i) w.utf8String(c.str16BE(15));
		(void)writeNettyFrame(os, thresh, tbl.sbSignUpdate, w.buf.data(), w.buf.size());
		break;
	}
	case 9:
		// Our client asks to respawn with Packet9Respawn (the 1.2.5 way, EntityClientPlayerMP::respawnPlayer),
		// not with Packet205. Without this case a 1.13+ server never got the request and the death screen
		// came back on every "Respawn" press (user 15-12, 1.20.1 server).
	case 205:
	{
		ByteWriter w; w.varint(0);
		(void)writeNettyFrame(os, thresh, tbl.sbClientCmd, w.buf.data(), w.buf.size());
		break;
	}
	default:
		break;
	}
}

} // namespace protocol

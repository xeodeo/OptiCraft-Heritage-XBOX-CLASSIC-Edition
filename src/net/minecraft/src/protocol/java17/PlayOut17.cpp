#include "protocol/java17/Play17.h"

#include "ItemStack.h"
#include "Packet0KeepAlive.h"
#include "Packet3Chat.h"
#include "Packet7UseEntity.h"
#include "Packet10Flying.h"
#include "Packet14BlockDig.h"
#include "Packet15Place.h"
#include "Packet16BlockItemSwitch.h"
#include "Packet18Animation.h"
#include "Packet19EntityAction.h"
#include "Packet27PlayerInput.h"
#include "Packet101CloseWindow.h"
#include "Packet102WindowClick.h"
#include "Packet106Transaction.h"
#include "Packet107CreativeSetSlot.h"
#include "Packet108EnchantItem.h"
#include "Packet130UpdateSign.h"
#include "Packet202PlayerAbilities.h"
#include "Packet203AutoComplete.h"
#include "Packet204ClientInfo.h"
#include "Packet205ClientCommand.h"
#include "Packet250CustomPayload.h"
#include "protocol/java17/Data17.h"

#include <algorithm>
#include "platform/NetCodeSection.h"
#if PLATFORM_XBOX
// Code from here on goes to the OCPROTO section, freed outside multiplayer
// (platform/NetCodeSection.h, buzon 244). After the includes on purpose: inline
// functions of shared headers must stay in .text.
#pragma code_seg("OCPROTO")
#endif

namespace protocol
{
namespace java17
{

bool writePlay(Packet &packet, uint32_t &id, ByteWriter &w)
{
	switch (packet.getPacketId())
	{
	case 0: // C00PacketKeepAlive
		id = 0x00;
		w.i32(static_cast<Packet0KeepAlive &>(packet).randomId);
		return true;
	case 3: // C01PacketChatMessage: the server drops a player who sends over 100 characters
		id = 0x01;
		writeString(w, truncateUtf8Safe(static_cast<Packet3Chat &>(packet).message, 100));
		return true;
	case 7: // C02PacketUseEntity: 0 interact, 1 attack
	{
		const auto &p = static_cast<Packet7UseEntity &>(packet);
		id = 0x02;
		w.i32(p.targetEntity);
		w.i8(static_cast<int8_t>(p.isLeftClick));
		return true;
	}
	case 10: // C03PacketPlayer and its three subclasses
	case 11:
	case 12:
	case 13:
	{
		const auto &p = static_cast<Packet10Flying &>(packet);
		const int kind = packet.getPacketId() - 10; // bit 0 position, bit 1 look
		id = 0x03 + static_cast<uint32_t>(kind);
		if (kind & 1)
		{
			w.f64(p.xPosition);
			w.f64(p.yPosition); // feet
			w.f64(p.stance);    // eyes
			w.f64(p.zPosition);
		}
		if (kind & 2)
		{
			w.f32(p.yaw);
			w.f32(p.pitch);
		}
		w.u8(p.onGround ? 1 : 0);
		return true;
	}
	case 14: // C07PacketPlayerDigging
	{
		const auto &p = static_cast<Packet14BlockDig &>(packet);
		id = 0x07;
		w.i8(static_cast<int8_t>(p.status));
		w.i32(p.xPosition);
		w.u8(static_cast<uint8_t>(p.yPosition));
		w.i32(p.zPosition);
		w.i8(static_cast<int8_t>(p.face));
		return true;
	}
	case 15: // C08PacketPlayerBlockPlacement
	{
		const auto &p = static_cast<Packet15Place &>(packet);
		id = 0x08;
		w.i32(p.xPosition);
		w.u8(static_cast<uint8_t>(p.yPosition));
		w.i32(p.zPosition);
		w.i8(static_cast<int8_t>(p.direction));
		writeStack(w, p.itemStack);
		w.i8(static_cast<int8_t>(static_cast<int>(p.xOffset * 16.0f)));
		w.i8(static_cast<int8_t>(static_cast<int>(p.yOffset * 16.0f)));
		w.i8(static_cast<int8_t>(static_cast<int>(p.zOffset * 16.0f)));
		return true;
	}
	case 16: // C09PacketHeldItemChange
		id = 0x09;
		w.i16(static_cast<int16_t>(static_cast<Packet16BlockItemSwitch &>(packet).id));
		return true;
	case 18: // C0APacketAnimation
	{
		const auto &p = static_cast<Packet18Animation &>(packet);
		id = 0x0A;
		w.i32(p.entityId);
		w.i8(static_cast<int8_t>(p.animate));
		return true;
	}
	case 19: // C0BPacketEntityAction: 6 is the horse jump, with its power
	{
		const auto &p = static_cast<Packet19EntityAction &>(packet);
		id = 0x0B;
		w.i32(p.entityId);
		w.i8(static_cast<int8_t>(p.state));
		w.i32(p.auxData);
		return true;
	}
	case 27: // C0CPacketInput
	{
		const auto &p = static_cast<Packet27PlayerInput &>(packet);
		id = 0x0C;
		w.f32(p.strafe);
		w.f32(p.forward);
		w.u8(p.jump ? 1 : 0);
		w.u8(p.sneak ? 1 : 0);
		return true;
	}
	case 101: // C0DPacketCloseWindow
		id = 0x0D;
		w.i8(static_cast<int8_t>(static_cast<Packet101CloseWindow &>(packet).windowId));
		return true;
	case 102: // C0EPacketClickWindow
	{
		const auto &p = static_cast<Packet102WindowClick &>(packet);
		id = 0x0E;
		w.i8(static_cast<int8_t>(p.window_Id));
		w.i16(static_cast<int16_t>(p.inventorySlot));
		w.i8(static_cast<int8_t>(p.mouseClick));
		w.i16(p.action);
		w.i8(static_cast<int8_t>(p.holdingShift));
		writeStack(w, p.itemStack);
		return true;
	}
	case 106: // C0FPacketConfirmTransaction
	{
		const auto &p = static_cast<Packet106Transaction &>(packet);
		id = 0x0F;
		w.i8(static_cast<int8_t>(p.windowId));
		w.i16(p.action);
		w.i8(p.accepted ? 1 : 0);
		return true;
	}
	case 107: // C10PacketCreativeInventoryAction: slot -1 throws the stack
	{
		const auto &p = static_cast<Packet107CreativeSetSlot &>(packet);
		id = 0x10;
		w.i16(static_cast<int16_t>(p.slot));
		writeStack(w, p.itemStack);
		return true;
	}
	case 108: // C11PacketEnchantItem
	{
		const auto &p = static_cast<Packet108EnchantItem &>(packet);
		id = 0x11;
		w.i8(static_cast<int8_t>(p.windowId));
		w.i8(static_cast<int8_t>(p.enchantment));
		return true;
	}
	case 130: // C12PacketUpdateSign
	{
		const auto &p = static_cast<Packet130UpdateSign &>(packet);
		id = 0x12;
		w.i32(p.xPosition);
		w.i16(static_cast<int16_t>(p.yPosition));
		w.i32(p.zPosition);
		for (const jstring &line : p.signLines)
			writeString(w, truncateUtf8Safe(line, 15));
		return true;
	}
	case 202: // C13PacketPlayerAbilities
	{
		const auto &p = static_cast<Packet202PlayerAbilities &>(packet);
		id = 0x13;
		w.u8(static_cast<uint8_t>((p.disableDamage ? 1 : 0) | (p.isFlying ? 2 : 0) | (p.allowFlying ? 4 : 0) |
		                          (p.isCreativeMode ? 8 : 0)));
		w.f32(p.flySpeed);
		w.f32(p.walkSpeed);
		return true;
	}
	case 203: // C14PacketTabComplete
		id = 0x14;
		writeString(w, static_cast<Packet203AutoComplete &>(packet).text);
		return true;
	case 204: // C15PacketClientSettings
	{
		const auto &p = static_cast<Packet204ClientInfo &>(packet);
		id = 0x15;
		writeString(w, truncateUtf8Safe(p.language, 7));
		// The other field is the 1.6.4 setting (0 far .. 3 tiny); 1.7 sends the radius in chunks.
		w.i8(static_cast<int8_t>(p.renderDistanceChunks > 0 ? p.renderDistanceChunks : 16 >> (p.renderDistance & 3)));
		w.i8(static_cast<int8_t>(p.chatVisible));
		w.u8(p.chatColours ? 1 : 0);
		w.i8(static_cast<int8_t>(p.gameDifficulty));
		w.u8(p.showCape ? 1 : 0);
		return true;
	}
	case 205: // C16PacketClientStatus: 0 respawn, 1 ask for statistics, 2 inventory opened
	{
		// Java 1.5.2 numbers: 0 is "login finished", which 1.7.10 does not send, and 1 the
		// respawn. The two new states follow as 2 and 3.
		const int command = static_cast<Packet205ClientCommand &>(packet).forceRespawn;
		if (command < 1 || command > 3)
			return false;
		id = 0x16;
		w.i8(static_cast<int8_t>(command - 1));
		return true;
	}
	case 250: // C17PacketCustomPayload
	{
		const auto &p = static_cast<Packet250CustomPayload &>(packet);
		const std::size_t length = std::min<std::size_t>(p.data.size(), 32766);
		id = 0x17;
		writeString(w, truncateUtf8Safe(p.channel, 20));
		w.i16(static_cast<int16_t>(length));
		w.bytes(reinterpret_cast<const uint8_t *>(p.data.data()), length);
		return true;
	}
	default: // 2, 252, 253: login of older versions. 255: Java 1.7.10 just closes the socket.
		return false;
	}
}

} // namespace java17
} // namespace protocol

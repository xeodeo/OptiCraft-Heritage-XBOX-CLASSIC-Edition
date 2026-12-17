#pragma once
// 1.13+ servers through ModernJavaAdapter: items the 1.6.4 engine has natively (lead, name
// tag, horse armour, saddle, hay, carpets, hardened/stained clay, coal block, horse eggs).
// The pak's .ocproto item tables were made for 1.5.2 and downgrade them (lead -> string),
// so this table is looked up first. Generated data: scripts/proto/gen_items164.py.
#include <cstdint>

namespace protocol
{
struct ModernItem164
{
	int32_t wireId;
	int16_t nativeId;
	int16_t damage;
};

// nullptr when the item is not one of them (use the .ocproto table).
const ModernItem164 *findModernItem164(int proto, int32_t wireId);
// Reverse (creative inventory, clicks): -1 when not in the table.
int32_t findModernWireItem164(int proto, int16_t nativeId, int16_t damage);
} // namespace protocol

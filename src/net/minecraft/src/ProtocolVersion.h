#pragma once

#include "java/Type.h"
#include "protocol/ProtocolRegistry.h"

#include <cstddef>
#include <string>
#include <vector>

struct ProtocolVersionInfo
{
	int_t protocolId;
	const char *displayName;
	bool supported;
};

namespace ProtocolVersions
{
	constexpr int_t kAutoVersion = protocol::kAutoProtocol;
	constexpr int_t kDefaultVersion = protocol::kDefaultProtocol;

	inline bool isEnabledForAdapter(int id)
	{
		// Native 1.2.5 (29), Pre-Netty Legacy (Beta 1.7.3 - 1.6.4),
		// Pre-Flattening Netty (1.7.2 - 1.12.2), Modern Java (1.13 - 26.3),
		// and Bedrock Edition (RakNet UDP + Offline Auth)
		if (protocol::isNativeWireProtocol(id) || id == protocol::kProtocol189 ||
		    protocol::isPreNettyProtocol(id) ||
		    protocol::isPreFlatteningNettyProtocol(id) ||
		    protocol::isModernJavaProtocol(id) ||
		    protocol::isBedrockProtocol(id))
			return true;
		return false;
	}

	inline const std::vector<ProtocolVersionInfo> &all()
	{
		static const std::vector<ProtocolVersionInfo> kVersions = [] {
			std::vector<ProtocolVersionInfo> out;
			for (const auto &d : protocol::allProtocols())
			{
				if (d.id == protocol::kAutoProtocol)
					continue;
				out.push_back({static_cast<int_t>(d.id), d.name,
				               d.supported && isEnabledForAdapter(d.id)});
			}
			return out;
		}();
		return kVersions;
	}

	inline int_t count()
	{
		return static_cast<int_t>(all().size());
	}

	inline int_t indexOf(int_t protocolId)
	{
		const auto &versions = all();
		for (std::size_t i = 0; i < versions.size(); i++)
		{
			if (versions[i].protocolId == protocolId)
				return static_cast<int_t>(i);
		}
		return -1;
	}

	inline int_t resolveSupported(int_t protocolId)
	{
		if (isEnabledForAdapter(static_cast<int>(protocolId)))
			return protocolId;
		const int_t index = indexOf(protocolId);
		return index >= 0 && all()[static_cast<std::size_t>(index)].supported
			? protocolId : kDefaultVersion;
	}

	inline std::string displayName(int_t protocolId)
	{
		if (protocolId == kAutoVersion)
			return "Auto (Detect)";
		if (const auto *d = protocol::findProtocol(static_cast<int>(protocolId)))
			return d->name;
		if (protocol::isBedrockProtocol(static_cast<int>(protocolId)))
			return "Bedrock (" + std::to_string(static_cast<int>(protocolId - protocol::kBedrockAutoProtocol)) + ")";
		return "Unknown (" + std::to_string(static_cast<int>(protocolId)) + ")";
	}

	inline std::string displayBadge(int_t protocolId)
	{
		if (protocolId == kAutoVersion)
			return "AUTO";
		if (const auto *d = protocol::findProtocol(static_cast<int>(protocolId)))
			return d->badge;
		if (protocol::isBedrockProtocol(static_cast<int>(protocolId)))
			return "BE";
		return std::to_string(static_cast<int>(protocolId));
	}

	inline const char *eraLabel(protocol::ProtocolEra era)
	{
		switch (era)
		{
		case protocol::ProtocolEra::ModernJava: return "Modern";
		case protocol::ProtocolEra::PreFlattening: return "1.7-1.12";
		case protocol::ProtocolEra::Legacy: return "Legacy";
		case protocol::ProtocolEra::Bedrock: return "Bedrock";
		case protocol::ProtocolEra::Auto:
		default:
			return "All";
		}
	}
}

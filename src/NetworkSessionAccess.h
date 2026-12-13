#pragma once

#ifdef _WIN32
#define OV_HAS_NETWORK 1
#include "NetworkTypes.h"
#else
#define OV_HAS_NETWORK 0
#include "NetworkIdentity.h"
#endif

namespace NNetwork
{
	struct SDynamicNetworkData;
	struct SRemotePlayer
	{
		NetworkPlayerId playerId;
		const wchar_t* playerName;
		bool isHost;
	};
	using RemotePlayers = std::array<SRemotePlayer, MaximumNetworkPlayers>;
	// Names are borrowed until the next session update.
	std::uint32_t Network_GetRemotePlayers(RemotePlayers& players);
	bool Network_GetConnectionQuality(NetworkPlayerId playerId, ModernConnectionQuality& quality);
#if OV_HAS_NETWORK
	bool Network_IsHost();
	bool Network_IsInSession();
#else
	// Offline games have no host role, remote identities or active transport.
	inline constexpr bool Network_IsHost() { return false; }
	inline constexpr bool Network_IsInSession() { return false; }
#endif
	void ConvertNetworkWideToUtf8(char* destination, const wchar_t* source, std::int32_t capacity);
	bool SendDynamicNetworkChatMessage(SDynamicNetworkData* data, NetworkPlayerId recipient, const wchar_t* text);
	void CopyNetworkUtf8ToWide(wchar_t* destination, const char* source, std::int32_t capacity);
	char* Network_GetCallsign();
	void Network_SetCallsign(const char* callsign);
	std::int32_t Network_GetCallsignBufferSize();
	bool Network_GetPlayerName(NetworkPlayerId playerId, char* destination);
	void Network_ShutDown();
	void Network_InitializeCallsign();
}

extern NNetwork::SDynamicNetworkData gDynamicNetworkData;

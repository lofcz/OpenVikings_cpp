#pragma once

#ifdef _WIN32
#include "NetworkTypes.h"
#else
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
	bool Network_IsHost();
	void ConvertNetworkWideToUtf8(char* destination, const wchar_t* source, std::int32_t capacity);
	bool SendDynamicNetworkChatMessage(SDynamicNetworkData* data, NetworkPlayerId recipient, const wchar_t* text);
	void CopyNetworkUtf8ToWide(wchar_t* destination, const char* source, std::int32_t capacity);
	char* Network_GetCallsign();
	bool Network_IsInSession();
	bool Network_GetPlayerName(NetworkPlayerId playerId, char* destination);
	void Network_ShutDown();
	void Network_InitializeCallsign();
}

extern NNetwork::SDynamicNetworkData gDynamicNetworkData;

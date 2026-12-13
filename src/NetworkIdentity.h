#pragma once

#include <cstdint>

using NetworkPlayerId = std::uint32_t;

#ifdef _WIN32
#include <guiddef.h>
using NetworkGuid = GUID;
#else
struct NetworkGuid
{
	std::uint32_t Data1;
	std::uint16_t Data2, Data3;
	std::uint8_t Data4[8];
};
#endif
static_assert(sizeof(NetworkGuid) == 16);

namespace NNetwork
{
	struct SSessionSummary
	{
		wchar_t* name;
		NetworkGuid instance;
	};

	static_assert(sizeof(SSessionSummary) == (sizeof(void*) == 8 ? 24 : 20));
}

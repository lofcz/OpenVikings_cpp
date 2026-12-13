#pragma once

#include <cstddef>
#include <cstdint>

namespace NXBasics
{
	class CBitmap;
	class CFont;
	class CPalette;
}

namespace NC2Logic
{
	struct SGameControlStartupPlayerStorage
	{
		std::uint32_t type, colorId, networkPlayerId;
	};

	struct alignas(4) SGameControlStartupData
	{
		SGameControlStartupData();
		void Reset();

		// GUIDs remain fixed byte arrays so no member constructor changes the native reset sequence.
		std::uint32_t mMode;
		std::byte mSingleMapGuid[16];
		std::uint32_t mSavegameId;
		std::byte mMultiplayerMapGuid[16];
		std::uint32_t mLocalNetworkPlayerId;
		SGameControlStartupPlayerStorage mPlayers[20];
		std::uint32_t mDifficultyLevel;
	};

	static_assert(sizeof(SGameControlStartupData) == 288);
	static_assert(alignof(SGameControlStartupData) == 4);
}

namespace NMasterControlProgram
{
	struct SPreIngameFmvStorage
	{
		std::uint8_t fmvRequested;
		char fmvStem[200];
		std::uint8_t fmvActive, cursorHideRequested;
		std::byte unresolvedCB;
		NXBasics::CBitmap* screenBitmap;
	};

	struct STitleScreenStorage
	{
		std::uint8_t fmvMode;
		char fmvStem[200];
		std::uint8_t fmvActive, cursorHideRequested, nextIntroPending, prePictureSequence, postPictureSequence;
		std::byte unresolvedCE[2];
		std::uint32_t pictureIndex, pictureStartedAtMilliseconds;
		NXBasics::CBitmap* pictureBitmap;
		NXBasics::CBitmap* screenBitmap;
		NXBasics::CFont* font;
		NXBasics::CPalette* grayscalePalette;
	};

	static_assert(sizeof(SPreIngameFmvStorage) == (sizeof(void*) == 8 ? 216 : 208));
	static_assert(sizeof(STitleScreenStorage) == (sizeof(void*) == 8 ? 248 : 232));
}

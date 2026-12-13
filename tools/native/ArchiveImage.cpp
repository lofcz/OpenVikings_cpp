#include "ArchiveImage.h"
#include "XBitmap.h"
#include "XFileAccess.h"
#include "XPicture.h"
#include "XSystemManager.h"

#include <string_view>

namespace
{
	struct MountedLibrary
	{
		NXBasics::SArchiveState state{};

		~MountedLibrary()
		{
			NXBasics::CFile::FileSystem_FileLibrary_Remove(&state);
			NXBasics::Archive_Destroy(&state);
		}
	};
}

bool ArchiveImage::Load(const char* archive, const char* entry)
{
	using namespace NXBasics;
	CXBSystemManager system;
	if (std::strlen(archive) >= 260 || !CFile(archive, false).OpenForReading(false, false))
		return false;

	MountedLibrary library;
	Archive_Initialize(&library.state, archive);
	if (CFile::FileSystem_FileLibrary_Add(&library.state) < 0)
		return false;

	if (!entry)
	{
		constexpr std::string_view suffix = "\\pictures\\titlescreen.bmp";
		for (std::uint32_t i = 0; i < library.state.entryCount; ++i)
		{
			const std::string_view name = library.state.entries[i].name;
			if (name.size() >= suffix.size() && Runtime_CompareStringsIgnoreCase(name.data() + name.size() - suffix.size(), suffix.data()) == 0)
			{
				entry = name.data();
				break;
			}
		}
	}
	if (!entry || std::strlen(entry) >= 260 || !Archive_IsFileInLibrary(&library.state, entry))
		return false;

	const char* extension = std::strrchr(entry, '.');
	if (!extension || (Runtime_CompareStringsIgnoreCase(extension, ".bmp") && Runtime_CompareStringsIgnoreCase(extension, ".pcx")))
		return false;

	CPicture picture(entry);
	const auto& bitmap = *picture.GetBitmap();
	width = bitmap.GetRectangle().width;
	height = bitmap.GetRectangle().height;
	pixels.resize(static_cast<std::size_t>(width) * height);
	bitmap.BlitToFrame(pixels.data(), width, height, 0, 0);
	std::printf("Loaded %s (%dx%d) from %s\n", entry, width, height, archive);
	return true;
}

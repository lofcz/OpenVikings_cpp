#include "ArchiveImage.h"
#include "XBitmap.h"
#include "XFileAccess.h"
#include "XPicture.h"
#include "X2DApplication.h"
#include "X2DDisplay.h"
#include "XMKeyManager.h"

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

bool RunArchiveImage(const char* archive, const char* entry, int frameLimit)
{
	using namespace NXBasics;
	NXSys2DApp::SApplicationControl control;
	NXSys2DApp::CApplication app(control);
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
	auto* bitmap = picture.GetBitmap();
	const auto& bounds = bitmap->GetRectangle();
	if (!NXSys2DApp::CDisplay::IsSupportedMode(bounds.width, bounds.height, 32))
		return false;

	app.screenWidth = bounds.width;
	app.screenHeight = bounds.height;
	if (!app.StartUp())
	{
		std::fprintf(stderr, "SDL startup failed: %s\n", SDL_GetError());
		return false;
	}

	app.BitmapToScreen(bitmap, 0, 0);
	std::printf("Loaded %s (%dx%d) from %s\n", entry, bounds.width, bounds.height, archive);
	while (frameLimit != 0 && app.DoMessages())
	{
		NXSysKeyManager::SKeyMessage message{};
		while (NXSysKeyManager::CKeyManager::sTheObjectPtr->GetKey(message))
			if (message.keyCode == 27)
				return true;
		app.UpdateDisplay();
		if (frameLimit > 0)
			--frameLimit;
		if (SDL_GetWindowFlags(app.GetWindowHandle()) & SDL_WINDOW_MINIMIZED)
			SDL_WaitEventTimeout(nullptr, 100);
	}
	return true;
}

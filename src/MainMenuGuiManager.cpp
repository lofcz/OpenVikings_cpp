#include "NetworkSessionAccess.h"
#include "XPalette.h"
#include "SkirmishMenu.h"
#include "GameSetupSettings.h"
#include <algorithm>
#include "XTextEncoding.h"
#include "C2CallbackManager.h"
#include "C2CleanMapsManager.h"
#include "C2EngineDisplayAccess.h"
#include "C2GameEngineStartup.h"
#include "C2HumanIterator.h"
#include "C2LanguageTools.h"
#include "C2LifetimeGlobals.h"
#include "C2LogicIOAccess.h"
#include "C2LogicLifetimeAccess.h"
#include "C2LogicObjectArrays.h"
#include "C2ObjectLayout.h"
#include "C2RuntimeConstants.h"
#include "C2SavegamesManager.h"
#include "GameMusic.h"

#include "GuiToolsBase.h"
#include "MainMenuGuiManager.h"
#include "MainMenuGuiManager_Access.h"
#include "MasterControlProgram.h"
#include "MasterPropertyManager.h"

#include "OriginalStrings.h"
#include "StringInputHandler.h"
#include "SwitchIdentifiers.h"
#include "X2DApplication.h"
#include "X2DDisplay.h"
#include "XBasicTypes.h"
#include "XBitmap.h"
#include "XCrtFileAccess.h"
#include "XFile.h"
#include "XFileAccess.h"
#include "XFontMetrics.h"
#include "XGuiDesktop.h"
#include "XGuiElementAccess.h"
#include "XIniFileReader.h"
#include "XMemory.h"
#include "XMKeyManager.h"
#include "XMMouseManager.h"
#include "XNumericConstants.h"
#include "XPictureAccess.h"
#include "XStorableIO.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include "platform/Clock.h"

// Original constant: 004f5254; bytes 00 00 40 41 in Game.exe.
static constexpr float cMenuGameSpeed = 12.0f;

namespace
{
	void DestroyMainMenuStorableResource(void* object)
	{
		if (object == nullptr)
		{

			return;
		}

		using TDeletingDestructor = void*(__thiscall*)(void*, unsigned int);

		TDeletingDestructor* methods;
		std::memcpy(&methods, object, sizeof(methods));
		methods[3](object, 1u);
	}
}

namespace NC2MainMenuGuiManager
{
	// Original callback target: 0042c8fd
	bool __cdecl CGuiManager::ls_Logic_CallbackFunction(std::uint32_t /*type*/, std::uintptr_t /*userData*/, std::uintptr_t /*param1*/, std::uintptr_t /*param2*/, std::uintptr_t /*param3*/)
	{

		return true;
	}

	// Original function: FUN_004d2b2d
	CGuiManager::CGuiManager() : textInput([this]
	                                       {
		                                       GuiObjectVars_Construct(this);
		                                       DefaultMessageHandler_Construct(defaultMessageHandlerStorage);

		                                       return NC2InGameGuiBaseTextInputElement::CStringInputHandler();
	                                       }())
	{
		sTheObjectPtr = this;

		std::memset(static_cast<void*>(this), 0, offsetof(CGuiManager, defaultMessageHandlerStorage));
		mStaticVars = { };

		ls_GraphicData_Load();
	}

	// Original function: FUN_004d2ba8
	CGuiManager::~CGuiManager()
	{
		ls_GraphicData_Free();
		sTheObjectPtr = nullptr;

		textInput.Exit();
		DefaultMessageHandler_Destruct(defaultMessageHandlerStorage);
		GuiObjectVars_Destruct(this);
	}

	// Original function: FUN_004d2bf2
	void CGuiManager::System_UpdateGui()
	{
		const auto& guiResources = NC2GuiToolsBase::CGuiBaseDataManager::mStaticVars.resources;
		const auto readWord = [](const void* object, std::size_t offset) -> std::uint32_t
		{
			std::uint32_t value;
			std::memcpy(&value, static_cast<const std::byte*>(object) + offset, sizeof(value));

			return value;
		};

		const auto writeWord = [](void* object, std::size_t offset, std::uint32_t value)
		{
			std::memcpy(static_cast<std::byte*>(object) + offset, &value, sizeof(value));
		};

		const auto readPointer = [](const void* object, std::size_t offset) -> void*
		{
			void* value;
			std::memcpy(&value, static_cast<const std::byte*>(object) + offset, sizeof(value));

			return value;
		};

		// Dispatch registered elements before idle camera updates.
		l_ScreenGuiElement_FrameCall_Do();

		if (readWord(this, offsetof(NC2MainMenuGuiManager::CGuiManager, lastInputActivityTick)) == 0)
			writeWord(this, offsetof(NC2MainMenuGuiManager::CGuiManager, lastInputActivityTick), NRemaster::Platform::Milliseconds());

		const std::uint32_t mouseActivity = readWord(NXSysMouseManager::CMouseManager::sTheObjectPtr, 0x24);
		const std::uint32_t keyboardActivity = readWord(NXSysKeyManager::CKeyManager::sTheObjectPtr, 4);
		const std::uint32_t latestInput = mouseActivity > keyboardActivity ? mouseActivity : keyboardActivity;
		const std::uint32_t previousActivity = readWord(this, offsetof(NC2MainMenuGuiManager::CGuiManager, lastInputActivityTick));

		writeWord(this, offsetof(NC2MainMenuGuiManager::CGuiManager, lastInputActivityTick), previousActivity > latestInput ? previousActivity : latestInput);

		// Preserve the original time-query sequence.
		NRemaster::Platform::Milliseconds();

		if (readWord(this, offsetof(NC2MainMenuGuiManager::CGuiManager, lastFollowTargetUpdateTick)) == 0)
			writeWord(this, offsetof(NC2MainMenuGuiManager::CGuiManager, lastFollowTargetUpdateTick), NRemaster::Platform::Milliseconds());

		const std::uint32_t elapsedSeconds = (NRemaster::Platform::Milliseconds() - readWord(this, offsetof(NC2MainMenuGuiManager::CGuiManager, lastFollowTargetUpdateTick))) / 1000u;
		const std::uint32_t intervalSeconds = readWord(this, offsetof(NC2MainMenuGuiManager::CGuiManager, followTargetUpdateCount)) != 0 ? 30u : 0u;

		if (elapsedSeconds > intervalSeconds)
		{
			writeWord(this, offsetof(NC2MainMenuGuiManager::CGuiManager, lastFollowTargetUpdateTick), NRemaster::Platform::Milliseconds());
			NRemaster::Platform::Milliseconds();

			// Storage covering the original CHumanIterator stack object.
			NC2Logic::CHumanIterator iterator;
			std::int32_t candidates[40];
			std::uint32_t candidateCount = 0;

			std::int32_t humanId = iterator.GetFirstHumanId();

			while (humanId != -1)
			{
				const std::size_t humanOffset = static_cast<std::size_t>(humanId) * NC2Logic::CHumanArray::ElementSize;

				if (readWord(NC2Logic::CHumanArray::mStaticVars, humanOffset + 0xB80u) == 10000u)
				{
					candidates[candidateCount++] = humanId;

					if (candidateCount == 40u)
						break;
				}

				humanId = iterator.GetNextHumanId();
			}

			if (candidateCount != 0)
			{
				const std::int32_t selectedHuman = candidates[NRemaster::Platform::Milliseconds() % candidateCount];

				if (selectedHuman != -1)
					NC2MainMenuGuiWorldElement::WorldDisplayElement_FollowHuman(readPointer(this, offsetof(NC2MainMenuGuiManager::CGuiManager, worldDisplayElement)), selectedHuman);
			}

			writeWord(this, offsetof(NC2MainMenuGuiManager::CGuiManager, followTargetUpdateCount), readWord(this, offsetof(NC2MainMenuGuiManager::CGuiManager, followTargetUpdateCount)) + 1u);
		}

		if constexpr (NNetwork::HasTransport)
			l_Network_UpdateMenu();

		// Complete desktop input, close-list and drawing before network overlays.
		NXBaseGui::CDesktop::sTheObjectPtr->Desktop_DoWork(false, mStaticVars.desktopUpdateFlag != 0);
		mStaticVars.desktopUpdateFlag = 0;

		if constexpr (NNetwork::HasTransport)
			l_Network_Draw();

		const auto* objectBytes = reinterpret_cast<const std::byte*>(this);

		if (currentScreen == 1 && objectBytes[NC2Layout::MainMenuManagerOffset::SuppressPreviewDarkening] == std::byte{ 0 })
		{
			char text[348];

			// Preserve the original localization lookup order.
			const char* suffix = NC2GuiToolsBase::StringTool_GetMainMenuStringPtr(0x1B);
			const char* versionLabel = NC2GuiToolsBase::StringTool_GetMainMenuStringPtr(0x1A);
			const char* title = NC2GuiToolsBase::StringTool_GetMainMenuStringPtr(0x19);

			NXBasics::Runtime_PrintString(text, "%s - %s %d.%2.2d - %s Nov 29 2003 17:37:45", title, versionLabel, 1, 0, suffix);

			auto* bitmap = NXBaseGui::CDesktop::sTheObjectPtr->GetDisplayBitmap();
			auto* font = guiResources.font08;
			const auto* colour = reinterpret_cast<const std::byte*>(guiResources.fontWhitePalette) + NXBasics::PaletteOffset::Colors + 255u * 4u;

			const std::uint32_t textHeight = static_cast<std::uint32_t>(NXBasics::Font_GetPixelHeight(font, text));
			const std::uint32_t y = readWord(bitmap, NXBasics::BitmapOffset::Height) - textHeight - 1u;

			const std::uint32_t textWidth = static_cast<std::uint32_t>(NXBasics::Font_GetPixelWidth(font, text));
			const std::uint32_t x = readWord(bitmap, NXBasics::BitmapOffset::Width) - textWidth - 1u;

			reinterpret_cast<NXBasics::CBitmap*>(bitmap)->Text_Print(font, reinterpret_cast<const NXBasics::SColorRGB*>(colour), NXBasics::Runtime_TimeSigned32(x), NXBasics::Runtime_TimeSigned32(y), text);
		}
	}

	// Original function: FUN_004d2e77
	void CGuiManager::Desktop_Open(std::int32_t width, std::int32_t height, std::uint32_t depth)
	{
		if (mStaticVars.displayInitialized != 0)
		{

			return;
		}

		// Remaster: share the in-game GUI scale while retaining a native background.
		auto* presentation = NXSys2DApp::CApplication::sTheObjectPtr->GetDisplay();
		presentation->ConfigureHud(width, height);
		mStaticVars.displayWidth = width;
		mStaticVars.displayHeight = height;
		mStaticVars.displayDepth = depth;

		const std::int32_t bitmapDepth = NXBasics::ConvertBitsToTDepth(NXBasics::Runtime_TimeSigned32(depth));
		void* desktopAllocation = NXBasics::Runtime_AllocateWithNewHandler(sizeof(NXBaseGui::CDesktop), 1);

		if (desktopAllocation != nullptr)
			new (desktopAllocation) NXBaseGui::CDesktop(width, height, bitmapDepth);

		if (presentation->GetWorldComposition() != nullptr)
			presentation->SetHudBitmap(NXBaseGui::CDesktop::sTheObjectPtr->GetDisplayBitmap());

		NC2GuiToolsBase::CGuiBaseDataManager::DynamicData_Load();

		void* primaryMessageHandler = NXBasics::Runtime_AllocateWithNewHandler(sizeof(NXBaseGui::SBaseElementStorage), 1);

		if (primaryMessageHandler != nullptr)
			primaryMessageHandler = PrimaryMessageHandler_Construct(primaryMessageHandler);

		NXBaseGui::CDesktop::sTheObjectPtr->PrimaryMessageHandler_Set(static_cast<NXBaseGui::CBaseElement*>(primaryMessageHandler));

		void* mousePointer = NXBasics::Runtime_AllocateWithNewHandler(NC2Layout::ObjectSize::GuiManagerMousePointer, 1);

		if (mousePointer != nullptr)
			mousePointer = MousePointer_Construct(mousePointer);

		NXBaseGui::CDesktop::sTheObjectPtr->SetMousePointerStorage(mousePointer);

		NC2Logic::CCallbackManager::sTheObjectPtr->RegisterCallback(1u, &CGuiManager::ls_Logic_CallbackFunction, 0u, 10);

		NC2E2::Inform_DesktopXTructed(width, height, depth);

		void* worldElement = NXBasics::Runtime_AllocateWithNewHandler(sizeof(NC2MainMenuGuiWorldElement::SMenuWorldElementStorage), 1);

		if (worldElement != nullptr)
		{
			NXBasics::SRectangle rectangle(0, 0, width, height);
			worldElement = NC2MainMenuGuiWorldElement::WorldDisplayElement_Construct(worldElement, &rectangle, true);
		}

		// Original member offset: +0x04.
		std::memcpy(&worldDisplayElement, &worldElement, sizeof(worldElement));

		NXBaseGui::CDesktop::sTheObjectPtr->Element_Add(static_cast<NXBaseGui::CBaseElement*>(worldElement), true);

		mStaticVars.displayInitialized = 1;
		mStaticVars.desktopUpdateFlag = 1;

		if (NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_DoesExists("multiplayer_auto_host"))
		{
			Screen_ChangeTo(19, false);
			NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_Remove("multiplayer_auto_host");
		}
		else if (NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_DoesExists("multiplayer_auto_join"))
		{
			Screen_ChangeTo(20, false);
			NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_Remove("multiplayer_auto_join");
		}
		else
		{
			Screen_ChangeTo(1, false);
		}
	}

	// Original function: FUN_004d2fdc
	void CGuiManager::Desktop_Close()
	{
		if (mStaticVars.displayInitialized == 0)
		{

			return;
		}

		l_ScreenGuiElement_RemoveAll();

		auto* desktop = NXBaseGui::CDesktop::sTheObjectPtr;

		if (desktop != nullptr)
		{
			desktop->~CDesktop();
			NXBasics::Runtime_Free(desktop);
		}

		// Clear only the original desktop-related instance range.
		std::memset(reinterpret_cast<std::byte*>(this) + offsetof(CGuiManager, worldDisplayElement), 0, offsetof(CGuiManager, lastInputActivityTick) - offsetof(CGuiManager, worldDisplayElement));

		NC2E2::Inform_DesktopXTructed(0, 0, 0);

		NC2Logic::CCallbackManager::sTheObjectPtr->UnRegisterCallback(1u, &CGuiManager::ls_Logic_CallbackFunction, 0u);

		NXSys2DApp::CApplication::sTheObjectPtr->GetDisplay()->DisableHud();
		mStaticVars.displayInitialized = 0;
	}

	// Original function: FUN_004d303c
	void CGuiManager::ls_GraphicData_Load()
	{
		void* allocation = NXBasics::Runtime_AllocateWithNewHandler(sizeof(NC2GuiToolsBase::CGuiBaseStringsManager), 1);

		if (allocation != nullptr)
			new (allocation) NC2GuiToolsBase::CGuiBaseStringsManager();

		allocation = NXBasics::Runtime_AllocateWithNewHandler(sizeof(NC2GuiToolsBase::CGuiBaseDataManager), 1);

		if (allocation != nullptr)
			new (allocation) NC2GuiToolsBase::CGuiBaseDataManager();

		auto& resources = mStaticVars.resources;
		char fileName[260];

		NC2Logic::LanguageTool_GetFilename("data\\gui\\lang\\%s\\bobs\\LS_menu_logos.bmd", fileName, false);
		resources.menuLogos = reinterpret_cast<NXBasics::CBobManager*>(NXBasics::XB_Storable_LoadObject(fileName));

		NC2Logic::LanguageTool_GetFilename("data\\gui\\lang\\%s\\bobs\\LS_menu_logos_s.bmd", fileName, false);
		resources.smallMenuLogos = reinterpret_cast<NXBasics::CBobManager*>(NXBasics::XB_Storable_LoadObject(fileName));

		resources.funaticsPalette = NXBasics::XB_PictureTool_LoadPaletteOutOfPicture("data\\engine2d\\bin\\palettes\\gui\\menu_funatics.pcx");
		resources.campaignMapPalette = NXBasics::XB_PictureTool_LoadPaletteOutOfPicture("data\\gui\\palettes\\campaignmap.pcx");
		resources.campaignButtonsPalette = NXBasics::XB_PictureTool_LoadPaletteOutOfPicture("data\\gui\\palettes\\campaignbuttons.pcx");
	}

	// Original function: FUN_004d30e5
	void CGuiManager::ls_GraphicData_Free()
	{
		auto& resources = mStaticVars.resources;

		DestroyMainMenuStorableResource(resources.campaignButtonsPalette);
		DestroyMainMenuStorableResource(resources.campaignMapPalette);
		DestroyMainMenuStorableResource(resources.funaticsPalette);
		DestroyMainMenuStorableResource(resources.menuLogos);
		DestroyMainMenuStorableResource(resources.smallMenuLogos);

		resources = { };

		auto* guiResourceManager = NC2GuiToolsBase::CGuiBaseDataManager::sTheObjectPtr;

		if (guiResourceManager != nullptr)
		{
			guiResourceManager->~CGuiBaseDataManager();
			NXBasics::Runtime_Free(guiResourceManager);
		}

		auto* textResourceManager = NC2GuiToolsBase::CGuiBaseStringsManager::sTheObjectPtr;

		if (textResourceManager != nullptr)
		{
			textResourceManager->~CGuiBaseStringsManager();
			NXBasics::Runtime_Free(textResourceManager);
		}
	}

	// Original function: FUN_004d31bc
	bool CGuiManager::StringInput_HandleKeys(std::uint32_t key, std::uint32_t character)
	{
		if (textInput.mEditing == 0)
			return false;

		if (textInput.WorkOnKey(key, character) != 3)
			return true;

		if constexpr (NNetwork::HasTransport)
			l_Network_CommitInput();

		return true;
	}

	// Original function: FUN_004d3308
	void CGuiManager::Debug_ErrorString_Add(const char* text)
	{
		if constexpr (NNetwork::HasTransport)
			NNetwork::Network_LogMenuError(text);

		if (errorCount != 0)
		{
			const std::uint32_t movedCount = errorCount == 10u ? 9u : errorCount;

			std::memmove(errorTexts[1], errorTexts[0], movedCount * 202u);
		}

		NXBasics::Text_Copy(errorTexts[0], 0xC9, text);
		errorTexts[0][0xC8] = '\0';

		if (errorCount != 10u)
			++errorCount;
	}

	// Original function: FUN_004d33c6
	void CGuiManager::Screen_ChangeTo(std::int32_t screen, bool shutDownNetwork)
	{
		if (screen == currentScreen)
		{

			return;
		}

		l_ScreenData_Exit(shutDownNetwork);
		l_ScreenData_Init(screen);

		// Rebuild elements for the newly initialized screen.
		Screen_UpdateGui();
	}

	// Original function: FUN_004d33ef
	void CGuiManager::l_ScreenData_Exit(bool shutDownNetwork)
	{
		NC2Logic::GameTime_SetSpeed(0.0f);

		if constexpr (NNetwork::HasTransport)
			l_Network_ExitScreen(shutDownNetwork);

		currentScreen = 0;
	}

	// Original function: FUN_004d34d2
	void CGuiManager::l_ScreenData_Init(std::int32_t screen)
	{
		if (currentScreen != 0)
			return;

		currentScreen = screen;

		if (screen == SwitchIds::MainMenuScreen::Skirmish)
		{
			textInput.Exit();
			NRemaster::GameSetup::Skirmish::Init(*this);
		}
		else if constexpr (NNetwork::HasTransport)
		{
			l_Network_EnterScreen(screen);
		}

		NC2Logic::GameTime_SetSpeed(cMenuGameSpeed);
	}

	// Original function: FUN_004d6b4a
	bool CGuiManager::Screen_IsMultiPlayerScreen() const
	{

		return currentScreen >= 9 && currentScreen <= 20;
	}

}

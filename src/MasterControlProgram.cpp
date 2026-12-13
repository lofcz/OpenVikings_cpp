#include "RemasterAILog.h"
#include "ApplicationGlobals.h"
#include "C2EngineLifetimeAccess.h"
#include "C2LanguageTools.h"
#include "C2LogicLifetimeAccess.h"
#include "GameMusic.h"
#include "DSManager.h"
#include "GameProfile.h"
#include "MasterControlProgram.h"
#include "MasterPropertyManager.h"
#include "NetworkSessionAccess.h"
#include "GameMedia.h"
#include "RemasterHumanSprites.h"
#include "X2DApplication.h"
#include "XBasicTypes.h"
#include "XBitmap.h"
#include "XCrtFileAccess.h"
#include "XFile.h"
#include "XPicture.h"
#include "XSystemManager.h"

#include <cstddef>
#include <algorithm>
#include <cstdint>
#include <new>
#include <thread>
#include <chrono>

namespace NC2LogicExternals
{
	// Original function: FUN_00401c12
	void __stdcall External_Misc_ProgressBar_Update()
	{
		NMasterControlProgram::CMasterControlProgram::sTheObjectPtr->ProgressBar_Update();
	}
}

namespace NMasterControlProgram
{
	// Original function: FUN_0040272b; trivial progress-bar color cleanup callback.
	// The hosted onexit callback result is ignored; native code contains only RET.
	static int __cdecl ProgressBarBackgroundColor_Destruct()
	{

		return 0;
	}

	namespace
	{
		void ApplyDisplayProperties(NXSys2DApp::SApplicationControl& control, NMasterPropertyManager::CPropertyManager& properties)
		{
			control.fullscreen = properties.Property_GetIntegerValue("gfx_fullscreen", control.fullscreen) != 0;
			control.screenWidth = properties.Property_GetIntegerValue("gfx_screen_width", 800);
			control.screenHeight = properties.Property_GetIntegerValue("gfx_screen_height", 600);
			control.minimumScreenWidth = 800;
			control.minimumScreenHeight = 600;
			control.maximumScreenWidth = 10000;
			control.maximumScreenHeight = 10000;
			control.minimumScreenDepth = control.maximumScreenDepth = control.screenDepth = 32;
		}

		void StartSoundEffects(const NXSys2DApp::CApplication& application, NMasterPropertyManager::CPropertyManager& properties)
		{
			if (properties.Property_DoesExists("fx_off"))
				return;

			auto* storage = NXBasics::Runtime_AllocateWithNewHandler(sizeof(NDSManager::CManager), 1);
			if (!storage)
				return;

			auto* sound = ::new (storage) NDSManager::CManager(application.GetWindowHandle(), true);
			sound->Quality_Set(properties.Property_GetIntegerValue("fx_quality", 1));
			if (properties.Property_DoesExists("fx_volume"))
				sound->MainVolume_Set(properties.Property_GetIntegerValue("fx_volume"));
		}
	}

	// Original function: FUN_00401000
	CMasterControlProgram::CMasterControlProgram(NXSys2DApp::SApplicationControl control)
	{
		static_assert(offsetof(CMasterControlProgram, mMainMenuIntroActive) == (sizeof(void*) == 8 ? 376 : 360));
		sTheObjectPtr = this;
		if (!new (std::nothrow) NXBasics::CXBSystemManager())
			return;

		auto* properties = new (std::nothrow) NMasterPropertyManager::CPropertyManager();
		if (!properties)
			return;

		properties->Options_Load();
		properties->Property_WorkOnIniFile("game.ini");
		properties->Property_WorkOnCommandLine(control.commandLine);
		properties->System_AddDefaultProperties();
		NC2Logic::RemasterAILog::Initialize();

		NRemaster::GameMedia::MountArchives(*properties);
		const auto spriteMode = properties->Property_GetIntegerValue("remaster_sprites", 1);
		NRemaster::HumanSprites::Initialize(spriteMode != 0, spriteMode > 1);

		ApplyDisplayProperties(control, *properties);
		auto* application = new (std::nothrow) NXSys2DApp::CApplication(control);
		if (!application)
			return;

		NXBasics::CFile::FileSystem_SystemPathName_Set("$gameroot$", ".");
		if (properties->Property_DoesExists("set_language"))
			NC2Logic::LanguageTool_SetCurrentLanguage(properties->Property_GetIntegerValue("set_language"));

		NNetwork::Network_InitializeCallsign();
		if (!application->StartUp())
			return;

		mDisplayWidth = application->GetDisplayWidth();
		mDisplayHeight = application->GetDisplayHeight();
		mDisplayDepth = application->GetDisplayDepth();
		ConfigureGameWindow(*application);
		HardwareMouseCursor_Enable();
		HardwareMouseCursor_SetMode(TMouseCursorModes::Normal);

		StartSoundEffects(*application, *properties);
		NGameMusic::StartUp();
		mProgramState = static_cast<std::int32_t>(TProgramState::None);
	}

	// Original function: FUN_004015fb
	CMasterControlProgram::~CMasterControlProgram()
	{
		NC2Logic::RemasterAILog::Shutdown();
		// Cancel pending transitions so suspended menu resources are also retired.
		mWantedProgramState = 0;
		System_ProgramState_EndCurrent();
		NGameMusic::StopWorker();

		NNetwork::Network_ShutDown();
		GameEngine_ShutDownEngine();
		NRemaster::HumanSprites::Shutdown();
		ProgressBar_Exit();

		mProgramState = static_cast<std::int32_t>(TProgramState::Inactive);
		auto* application = NXSys2DApp::CApplication::sTheObjectPtr;
		if (application)
			application->ShutDown();

		NGameMusic::ShutDown();
		if (auto* sound = NDSManager::CManager::sTheObjectPtr)
		{
			sound->~CManager();
			NXBasics::Runtime_Free(sound);
		}

		delete application;
		delete NMasterPropertyManager::CPropertyManager::sTheObjectPtr;
		NRemaster::GameMedia::UnmountArchives();
		delete NXBasics::CXBSystemManager::sTheObjectPtr;

		mProgramState = 0;
		sTheObjectPtr = nullptr;
	}

	// Original function: FUN_00401b85
	void CMasterControlProgram::GameEngine_ShutDownEngine()
	{
		if (!mEngineInitialized)
			return;

		GameEngine_ShutDownGame();
		auto* engineManager = NC2E2::gE2Manager;

		if (engineManager != nullptr)
		{
			NC2E2::E2Manager_Destruct(engineManager);
			NXBasics::Runtime_Free(engineManager);
		}

		auto* game = NC2Logic::gGame;

		if (game != nullptr)
		{
			NC2Logic::Game_Destruct(game);
			NXBasics::Runtime_Free(game);
		}

		mEngineInitialized = 0;
	}

	// Original function: FUN_00401bd5.
	void CMasterControlProgram::GameEngine_ShutDownGame()
	{
		if (mGameInitialized != 0)
		{
			NC2Logic::Game_ShutDown();
			mGameInitialized = 0;
		}
	}

	// Original function: FUN_00402530
	void CMasterControlProgram::ProgressBar_Init(bool useTitleScreen)
	{
		ProgressBar_Exit();

		const char* fileNamePattern = useTitleScreen ? "data\\gui\\lang\\%s\\pictures\\titlescreen.bmp" : "data\\gui\\lang\\%s\\pictures\\loadscreen.bmp";

		char fileName[260];
		NC2Logic::LanguageTool_GetFilename(fileNamePattern, fileName, false);

		// Explicit lifetimes preserve destruction before ProgressBar_PrintToScreen().
		alignas(NXBasics::CPicture) std::byte pictureStorage[sizeof(NXBasics::CPicture)];
		alignas(NXBasics::CBitmap) std::byte bitmapStorage[sizeof(NXBasics::CBitmap)];

		auto* picture = ::new (static_cast<void*>(pictureStorage)) NXBasics::CPicture(fileName);
		NXBasics::CBitmap* sourceBitmap = picture->GetBitmap();

		const auto sourceDisplayDepth = NXSys2DApp::CApplication::sTheObjectPtr->GetDisplayDepth();
		const auto sourceBitmapFormat = NXBasics::ConvertBitsToTDepth(sourceDisplayDepth);

		const std::int32_t sourceHeight = sourceBitmap->GetRectangle().height;
		const std::int32_t sourceWidth = sourceBitmap->GetRectangle().width;

		auto* temporaryBitmap = ::new (static_cast<void*>(bitmapStorage)) NXBasics::CBitmap(sourceWidth, sourceHeight, sourceBitmapFormat);

		// Reload the picture's bitmap pointer at the original call site.
		sourceBitmap = picture->GetBitmap();
		sourceBitmap->CopyIntoBitmap(temporaryBitmap, 0, 0);

		void* progressBarMemory = NXBasics::Runtime_AllocateWithNewHandler(sizeof(NXBasics::CBitmap), 1);
		NXBasics::CBitmap* progressBar = nullptr;

		if (progressBarMemory != nullptr)
		{
			auto* application = NXSys2DApp::CApplication::sTheObjectPtr;

			const auto displayDepth = application->GetDisplayDepth();
			const auto bitmapFormat = NXBasics::ConvertBitsToTDepth(displayDepth);
			const auto displayHeight = application->GetDisplayHeight();
			const auto displayWidth = application->GetDisplayWidth();

			progressBar = ::new (progressBarMemory) NXBasics::CBitmap(displayWidth, displayHeight, bitmapFormat);
		}

		mProgressBar = progressBar;

		temporaryBitmap->CopyIntoBitmap_FitIn(static_cast<NXBasics::CBitmap*>(progressBar));
		temporaryBitmap->~CBitmap();
		picture->~CPicture();

		ProgressBar_PrintToScreen();

		mProgressBarValue = 0;
	}

	// Original function: FUN_00402620
	void CMasterControlProgram::ProgressBar_Exit()
	{
		void* progressBar = mProgressBar;

		if (progressBar == nullptr)
		{

			return;
		}

		delete static_cast<NXBasics::CBitmap*>(progressBar);
		mProgressBar = nullptr;
	}

	// Original function: FUN_0040263d
	void CMasterControlProgram::ProgressBar_Update()
	{
		void* progressBar = mProgressBar;

		if (progressBar == nullptr)
		{

			return;
		}

		++mProgressBarValue;

		const auto& area = static_cast<NXBasics::CBitmap*>(progressBar)->GetRectangle();
		// C2 004025EC: 90 x 8, centered, with twelve rows below the bar at 600p.
		// Remaster scales each game's indicator against its reference height.
		const bool cultures2 = NRemaster::gGameVariant == NRemaster::EGameVariant::Cultures2;
		const std::int32_t sourceWidth = cultures2 ? 90 : 84;
		const std::int32_t referenceHeight = cultures2 ? 600 : 768;
#ifndef _WIN32
		const auto MulDiv = [](int length, int scale, int divisor) {
			return static_cast<int>((static_cast<std::int64_t>(length) * scale + divisor / 2) / divisor);
		};
#endif
		const std::int32_t barWidth = (std::min)(area.width, (std::max)(1, MulDiv(sourceWidth, area.height, referenceHeight)));
		const std::int32_t barHeight = (std::max)(1, MulDiv(cultures2 ? 8 : 4, area.height, referenceHeight));
		const std::int32_t bottomSpacing = MulDiv(cultures2 ? 12 : 2, area.height, referenceHeight);
		NXBasics::SRectangle rectangle((area.width - barWidth) / 2, area.height - bottomSpacing - barHeight, barWidth, barHeight);

		// Preserve the original explicit destruction point.
		alignas(NXBasics::CBitmap) std::byte bitmapStorage[sizeof(NXBasics::CBitmap)];
		auto* temporaryBitmap = ::new (static_cast<void*>(bitmapStorage)) NXBasics::CBitmap(static_cast<NXBasics::CBitmap*>(mProgressBar), rectangle);

		// Original static storage: DAT_0050f628 and DAT_0050f62c.
		static std::uint8_t backgroundInitializationFlags = 0;
		static NXBasics::SColorRGB backgroundColor(0, 0, 0);

		if ((backgroundInitializationFlags & 1u) == 0)
		{
			backgroundInitializationFlags |= 1u;

			backgroundColor = NXBasics::SColorRGB(108, 100, 83);

			NXBasics::Runtime_AtExit(ProgressBarBackgroundColor_Destruct);
		}

		temporaryBitmap->Fill(cultures2 ? NXBasics::SColorRGB(40, 40, 40) : backgroundColor);

		const std::uint32_t doubledValue = mProgressBarValue << 1;
		const std::int32_t position = static_cast<std::int32_t>(doubledValue % static_cast<std::uint32_t>(sourceWidth));

		for (std::int32_t column = 0; column < barWidth; ++column)
		{
			const std::int32_t offset = column * sourceWidth / barWidth - position;
			const std::int32_t distance = offset < 0 ? -offset : offset;

			if (distance > (cultures2 ? 15 : 7))
				continue;

			const std::uint8_t intensity = static_cast<std::uint8_t>(255 - distance * 14);

			NXBasics::SColorRGB lineColor(intensity, intensity, intensity);
			temporaryBitmap->Draw_VerticalLine(column, 0, barHeight, lineColor);
		}

		if (cultures2)
		{
			const std::int32_t border = (std::min)((std::min)(barWidth, barHeight) / 2, (std::max)(1, MulDiv(1, area.height, 600)));

			for (std::int32_t inset = 0; inset < border; ++inset)
			{
				temporaryBitmap->Draw_Rectangle(NXBasics::SRectangle(inset, inset, barWidth - inset * 2, barHeight - inset * 2), NXBasics::SColorRGB(20, 20, 20));
			}
		}

		temporaryBitmap->~CBitmap();
		ProgressBar_PrintToScreen();
	}

	// Original function: FUN_0040272c
	void CMasterControlProgram::ProgressBar_PrintToScreen()
	{
		for (int iteration = 0; iteration < 4; ++iteration)
		{
			NXSys2DApp::CApplication::sTheObjectPtr->BitmapToScreen(static_cast<NXBasics::CBitmap*>(mProgressBar), 0, 0);
			NXSys2DApp::CApplication::sTheObjectPtr->UpdateDisplay();
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
	}
}

namespace NC2LogicExternals
{
	// Original function: FUN_00401bfa.
	void External_Misc_PropertyString_AddString(const char* name, const char* value)
	{
		NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_Add(name, false, 0, value);
	}
}

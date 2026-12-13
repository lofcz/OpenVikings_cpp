#include "platform/Clock.h"
#include "C2LanguageTools.h"
#include "C2LifetimeAccess.h"
#include "C2ObjectLayout.h"
#include "C2RuntimeConstants.h"
#include "GameProfile.h"
#include "MasterControlProgram.h"
#include "MasterPropertyManager.h"
#include "RemasterLog.h"
#include "SwitchIdentifiers.h"
#include "VideoPlayer.h"
#include "X2DApplication.h"
#include "X2DWindow.h"
#include "XBitmap.h"
#include "XCrtFileAccess.h"
#include "XFile.h"
#include "XFont.h"
#include "XMKeyManager.h"
#include "XMMouseManager.h"
#include "XNumericConstants.h"
#include "XPalette.h"
#include "XPicture.h"
#include "XStorableIO.h"

#include <cstring>
#include <new>
#include <utility>

namespace
{
	using NMasterControlProgram::STitleScreenStorage;

	// Complete 0050F630..0050F637 region: unclassified cleared byte, padding, manager pointer.
	// Windows has no read xref for the cleared byte; its legacy field name is retained.
	struct STitleScreenStaticVars
	{
		std::uint8_t state;
		std::byte padding[3];
		STitleScreenStorage* manager;
	};

	static STitleScreenStaticVars gTitleScreen{ };
	// Remaster-only input latch; not part of the original static region or saved data.
	static bool gTitleScreenMouseButtonDown = false;

	static NXBasics::CBitmap* LoadDisplayPicture(const char* fileName)
	{
		NXBasics::CPicture picture(fileName);
		auto* source = picture.GetBitmap();
		if (!source)
			return nullptr;

		const auto& bounds = source->GetRectangle();
		const auto depth = NXBasics::ConvertBitsToTDepth(NXSys2DApp::CApplication::sTheObjectPtr->GetDisplayDepth());
		auto* copy = new (std::nothrow) NXBasics::CBitmap(bounds.width, bounds.height, depth);
		if (copy)
			source->CopyIntoBitmap(copy, 0, 0);
		return copy;
	}

	// Original function: FUN_00402e88.
	static bool TitleScreen_GfxData_Load(STitleScreenStorage* manager)
	{
		char fileName[260];
		if (!NC2Logic::LanguageTool_GetFilename("data\\gui\\lang\\%s\\pictures\\titlescreen.bmp", fileName, false))
			return false;

		manager->pictureBitmap = LoadDisplayPicture(fileName);
		if (!manager->pictureBitmap)
			return false;

		const auto* app = NXSys2DApp::CApplication::sTheObjectPtr;
		const auto depth = NXBasics::ConvertBitsToTDepth(app->GetDisplayDepth());
		manager->screenBitmap = new (std::nothrow) NXBasics::CBitmap(app->GetDisplayWidth(), app->GetDisplayHeight(), depth);
		if (!manager->screenBitmap)
			return false;
		manager->screenBitmap->Fill(NXBasics::SColorRGB(0, 0, 0));

		manager->font = static_cast<NXBasics::CFont*>(NXBasics::XB_Storable_LoadObject("data\\gui\\fonts\\font10.fnt"));
		if (!manager->font)
			return false;
		NC2Lifetime::Write<std::int32_t>(manager->font, NC2Layout::FontOffset::CharacterSpacing, -1);

		manager->grayscalePalette = new (std::nothrow) NXBasics::CPalette();
		if (!manager->grayscalePalette)
			return false;
		auto* colors = reinterpret_cast<NXBasics::SColorRGB*>(manager->grayscalePalette->GetColorData());
		for (std::uint32_t index = 0; index < NC2Runtime::TitleScreenLimits::PaletteColors; ++index)
		{
			const auto level = static_cast<std::uint8_t>(index);
			colors[index].SetColors(level, level, level);
		}
		return true;
	}

	// Original function: FUN_00402fcb.
	static void TitleScreen_GfxData_Free(STitleScreenStorage* manager)
	{
		delete std::exchange(manager->grayscalePalette, nullptr);
		delete std::exchange(manager->font, nullptr);
		delete std::exchange(manager->screenBitmap, nullptr);
		delete std::exchange(manager->pictureBitmap, nullptr);
	}

	// Original function: FUN_00402af2.
	static bool TitleScreen_FMV_Start(STitleScreenStorage* manager)
	{
		if (manager->fmvMode == 0)
			return false;

		char pattern[260], fileName[260];
		NXBasics::Runtime_PrintString(pattern, "datax\\FMV\\%%s\\%s.%s", manager->fmvStem, NRemaster::GetFmvFileExtension());

		if (!NC2Logic::LanguageTool_GetFilename(pattern, fileName, false))
		{
			NRemaster::Logging::Event(NRemaster::Logging::ECategory::Renderer, "title_fmv_missing", "pattern=%s", pattern);
			return false;
		}

		manager->screenBitmap->Fill(NXBasics::SColorRGB(0, 0, 0));

		if (NVideo::CVideoPlayer::sTheObjectPtr == nullptr)
		{
			if (auto* memory = NXBasics::Runtime_AllocateWithNewHandler(sizeof(NVideo::CVideoPlayer), 1))
				new (memory) NVideo::CVideoPlayer();
		}

		auto* video = NVideo::CVideoPlayer::sTheObjectPtr;
		const bool enableAudio = !NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_DoesExists("fx_off");

		if (video != nullptr && video->Open(fileName, enableAudio))
		{
			video->Start();
			manager->fmvActive = video->IsPlaying() ? 1 : 0;
		}

		NRemaster::Logging::Event(NRemaster::Logging::ECategory::Renderer, "title_fmv_start", "file=%s playing=%u", fileName, static_cast<unsigned>(manager->fmvActive));

		if (manager->fmvActive == 0)
			return false;

		NXSysMouseManager::CMouseManager::sTheObjectPtr->SetHideSystemMouseCursorWhenFullscreenState(true);
		manager->cursorHideRequested = 1;

		return true;
	}

	// Original function: FUN_00402c08.
	static void TitleScreen_UpdateDisplay(STitleScreenStorage* manager)
	{
		if (manager->fmvActive != 0)
		{
			auto* video = NVideo::CVideoPlayer::sTheObjectPtr;

			if (video != nullptr && video->IsPlaying())
			{
				video->Update(NXSys2DApp::CApplication::sTheObjectPtr->GetDisplay());

				return;
			}
		}
		else
		{
			manager->pictureBitmap->CopyIntoBitmap_FitIn(manager->screenBitmap);
		}

		NXSys2DApp::CApplication::sTheObjectPtr->BitmapToScreen(manager->screenBitmap, 0, 0);
	}

	// Original function: FUN_00402c90.
	static void TitleScreen_ToNextMode(STitleScreenStorage* manager)
	{
		if (manager->fmvActive != 0)
		{
			NVideo::CVideoPlayer::sTheObjectPtr->Stop();
			manager->fmvActive = 0;
		}

		if (manager->nextIntroPending != 0)
		{
			manager->nextIntroPending = 0;
			std::strcpy(manager->fmvStem, "intro");

			if (TitleScreen_FMV_Start(manager))
				return;
		}

		auto* master = NMasterControlProgram::CMasterControlProgram::sTheObjectPtr;

		if (master->Remaster_IsMainMenuIntroActive())
		{
			// Remaster: do not flash the title image or reload the menu's map.
			master->DisplayResolution_ResetToUserResolution();
			master->System_ProgramState_ChangeNextTimePossible(NMasterControlProgram::TProgramState::MainMenu, false);

			return;
		}

		if (manager->fmvMode != 0)
		{
			NMasterControlProgram::CMasterControlProgram::sTheObjectPtr->DisplayResolution_ResetToUserResolution();
			TitleScreen_GfxData_Free(manager);
			if (!TitleScreen_GfxData_Load(manager))
			{
				master->RequestExit();
				return;
			}
		}

		if (manager->prePictureSequence != 0 || manager->postPictureSequence != 0)
		{
			const auto index = manager->pictureIndex + 1u;
			manager->pictureIndex = index;
			const char* prefix = manager->prePictureSequence != 0 ? "pre" : "post";
			char fileName[200];
			NXBasics::Runtime_PrintString(fileName, "datax\\pictures\\%s%2.2d.bmp", prefix, NXBasics::Runtime_TimeSigned32(index));

			if (NXBasics::CFile::FileSystem_Tool_FileExists(fileName, true))
			{
				auto* picture = LoadDisplayPicture(fileName);
				if (!picture)
				{
					master->RequestExit();
					return;
				}
				delete std::exchange(manager->pictureBitmap, picture);
				manager->pictureStartedAtMilliseconds = NRemaster::Platform::Milliseconds();
				return;
			}

			if (NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_DoesExists("game_start_pre_intro"))
			{
				NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_Remove("game_start_pre_intro");
				NMasterControlProgram::CMasterControlProgram::sTheObjectPtr->System_ProgramState_ChangeNextTimePossible(NMasterControlProgram::TProgramState::TitleScreen, true);
				return;
			}

			if (manager->postPictureSequence != 0)
			{
				master->RequestExit();

				return;
			}
		}

		for (std::uint32_t frame = 0; frame < NC2Runtime::TitleScreenLimits::TransitionDisplayUpdates; ++frame)
		{
			TitleScreen_UpdateDisplay(manager);
			NXSys2DApp::CApplication::sTheObjectPtr->UpdateDisplay();
		}

		const bool startGame = NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_DoesExists("start_map") || NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_DoesExists("skip_main_menu");
		NMasterControlProgram::CMasterControlProgram::sTheObjectPtr->System_ProgramState_ChangeNextTimePossible(startGame ? NMasterControlProgram::TProgramState::Game : NMasterControlProgram::TProgramState::MainMenu, false);
	}

	// Original function: FUN_004027d2.
	static bool TitleScreen_Construct(STitleScreenStorage* manager)
	{
		gTitleScreen.manager = manager;
		gTitleScreen.state = 0;
		gTitleScreenMouseButtonDown = NXSysMouseManager::CMouseManager::sTheObjectPtr->IsAnyButtonDown();
		manager->fmvMode = 0;

		if (NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_DoesExists("game_start_pre_picture_sequence"))
		{
			NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_Remove("game_start_pre_picture_sequence");

			if (NXBasics::CFile::FileSystem_Tool_FileExists("datax\\pictures\\pre00.bmp", true))
			{
				manager->pictureIndex = NXBasics::IntegerRange::UInt32Maximum;
				manager->prePictureSequence = 1;
				NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_Add("game_start_pre_intro", false, 0, nullptr);
			}
		}

		if (manager->prePictureSequence == 0)
		{
			if (!NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_DoesExists("intro_skip"))
			{
				manager->fmvMode = 1;
				std::strcpy(manager->fmvStem, "intro_00");
				manager->nextIntroPending = 1;
			}

			NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_Add("intro_skip", false, 0, nullptr);

			if (NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_DoesExists("start_fmv"))
			{
				const char* caption = NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_GetStringValuePtr("start_fmv");
				manager->fmvMode = 1;
				std::strcpy(manager->fmvStem, caption);
				NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_Remove("start_fmv");
			}
		}

		if (manager->fmvMode == 0 && NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_DoesExists("game_start_post_picture_sequence"))
		{
			NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_Remove("game_start_post_picture_sequence");
			// Requested missing-asset fallback: the native sequence end already
			// requests program exit when the next post picture does not exist.
			manager->pictureIndex = NXBasics::IntegerRange::UInt32Maximum;
			manager->postPictureSequence = 1;
		}

		if (manager->fmvMode != 0)
		{
			NMasterControlProgram::CMasterControlProgram::sTheObjectPtr->DisplayResolution_SetDirectly(NC2Runtime::TitleScreenGeometry::IntroWidth, NC2Runtime::TitleScreenGeometry::IntroHeight, NC2Runtime::DisplayDepthBits::TrueColor, false, false, true);
		}

		if (!TitleScreen_GfxData_Load(manager))
			return false;

		if (manager->fmvMode != 0)
		{
			TitleScreen_FMV_Start(manager);
		}
		else if (manager->prePictureSequence != 0 || manager->postPictureSequence != 0 || NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_DoesExists("tincat") || NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_DoesExists("game_pre_stuff_skip"))
		{
			TitleScreen_ToNextMode(manager);
		}

		return true;
	}

	// Original function: FUN_00402a15.
	static void TitleScreen_Destruct(STitleScreenStorage* manager)
	{
		if (manager->cursorHideRequested != 0)
			NXSysMouseManager::CMouseManager::sTheObjectPtr->SetHideSystemMouseCursorWhenFullscreenState(false);

		if (auto* video = NVideo::CVideoPlayer::sTheObjectPtr)
		{
			video->~CVideoPlayer();
			NXBasics::Runtime_Free(video);
		}

		TitleScreen_GfxData_Free(manager);
		gTitleScreen.manager = nullptr;
	}

	// Original function: FUN_00402a58.
	static void TitleScreen_System_Update(STitleScreenStorage* manager)
	{
		const bool mouseButtonDown = NXSysMouseManager::CMouseManager::sTheObjectPtr->IsAnyButtonDown();
		const bool mousePressed = mouseButtonDown && !gTitleScreenMouseButtonDown;
		gTitleScreenMouseButtonDown = mouseButtonDown;

		bool advance = manager->fmvMode != 0 && (manager->fmvActive == 0 || !NVideo::CVideoPlayer::sTheObjectPtr->IsPlaying());

		if (!advance && (manager->postPictureSequence != 0 || manager->prePictureSequence != 0))
			advance = NRemaster::Platform::Milliseconds() - manager->pictureStartedAtMilliseconds > NC2Runtime::TitleScreenTiming::PictureDurationMillisecondsUnsigned;

		if (advance)
		{
			TitleScreen_ToNextMode(manager);

			return;
		}

		NXSysKeyManager::SKeyMessage message;

		if ((NXSysKeyManager::CKeyManager::sTheObjectPtr->GetKey(message) && message.state != 0 && (message.TextCharacter() == SwitchIds::TitleScreenSkipKey::Space || message.keyCode == SwitchIds::TitleScreenSkipKey::Escape)) || mousePressed)
		{
			NXSysKeyManager::CKeyManager::sTheObjectPtr->Init();
			NRemaster::Logging::Event(NRemaster::Logging::ECategory::Renderer, "title_input_skip", "mouse_press=%u fmv=%u next_intro=%u", static_cast<unsigned>(mousePressed), static_cast<unsigned>(manager->fmvMode), static_cast<unsigned>(manager->nextIntroPending));
			TitleScreen_ToNextMode(manager);
		}
		else
		{
			TitleScreen_UpdateDisplay(manager);
		}
	}
}

namespace NMasterControlProgram
{
	void CMasterControlProgram::Remaster_PlayMainMenuIntro()
	{
		if (!Remaster_IsMainMenuActive() || mWantedProgramState != 0)
		{

			return;
		}

		mMainMenuIntroActive = true;
		NMasterPropertyManager::CPropertyManager::sTheObjectPtr->Property_Remove("intro_skip");
		System_ProgramState_ChangeNextTimePossible(TProgramState::TitleScreen, false);
	}

	// Original function: FUN_00402773.
	bool CMasterControlProgram::System_ProgramState_TitleScreen_StartUp()
	{
		mProgramState = SwitchIds::ProgramState::TitleScreenStartUp;

		auto* memory = NXBasics::Runtime_AllocateWithNewHandler(sizeof(STitleScreenStorage));
		if (!memory || !TitleScreen_Construct(::new (memory) STitleScreenStorage{}))
		{
			System_ProgramState_TitleScreen_ShutDown();
			RequestExit();
			return false;
		}

		mProgramState = static_cast<std::int32_t>(TProgramState::TitleScreen);

		return true;
	}

	// Original function: FUN_0040279c.
	void CMasterControlProgram::System_ProgramState_TitleScreen_ShutDown()
	{
		mProgramState = SwitchIds::ProgramState::TitleScreenShutDown;

		if (auto* manager = gTitleScreen.manager)
		{
			TitleScreen_Destruct(manager);
			NXBasics::Runtime_Free(manager);
		}

		if (mMainMenuIntroActive && mWantedProgramState != static_cast<std::int32_t>(TProgramState::MainMenu))
		{
			// A window close or another transition still owns full menu cleanup.
			mMainMenuIntroActive = false;
			System_ProgramState_MainMenu_ShutDown();
		}

		mProgramState = static_cast<std::int32_t>(TProgramState::None);
	}

	// Original function: FUN_004027c7.
	void CMasterControlProgram::System_ProgramState_TitleScreen_Update()
	{
		TitleScreen_System_Update(gTitleScreen.manager);
	}
}

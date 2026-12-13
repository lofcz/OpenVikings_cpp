#include "GameApplication.h"
#include "MasterControlProgram.h"
#include "MasterPropertyManager.h"
#include "X2DApplication.h"
#include "X2DDisplay.h"
#include "XBitmap.h"

#include <SDL3/SDL.h>
#include <pango/pangocairo.h>
#include <string>

static int TestNativeMenu(int argc, char** argv)
{
	if (argc != 2)
		return 1;
	NRemaster::InitializeGame(NRemaster::EGameVariant::Cultures2);

	std::string options = "intro_skip game_pre_stuff_skip set_language:";
	options += argv[1];
	NXSys2DApp::SApplicationControl control;
	control.commandLine = options.data();
	NMasterControlProgram::CMasterControlProgram game(control);
	if (!game.IsReady() || !game.System_ProgramState_StartUpSystem())
		return 2;

	auto* app = NXSys2DApp::CApplication::sTheObjectPtr;
	if (std::string(SDL_GetWindowTitle(app->GetWindowHandle())) != "OpenVikings - Cultures 2")
		return 5;
	int menuFrames = 0;
	while (menuFrames < 3)
	{
		if (!app->DoMessages() || game.System_Update())
			return 3;
		if (game.Remaster_IsMainMenuActive())
			++menuFrames;
	}

	auto* properties = NMasterPropertyManager::CPropertyManager::sTheObjectPtr;
	const auto resizeMenu = [&](int width, int height, bool softwareCursor)
	{
		properties->Property_Add("gui_mouse_software", true, softwareCursor, nullptr);
		game.DisplayResolution_SetDirectly(width, height, 16, false, false, false);
		return app->DoMessages() && !game.System_Update() && game.Remaster_IsMainMenuActive() &&
		       app->GetDisplayWidth() == width && app->GetDisplayHeight() == height && app->GetDisplayDepth() == 32;
	};
	if (!resizeMenu(1024, 768, true) || !resizeMenu(800, 600, false))
		return 6;

	// Exercise the real map, GUI callbacks, and composited output without
	// depending on which randomized map the main menu picked.
	bool varied = false;
	{
		NXBasics::CBitmap frame(app->GetDisplayWidth(), app->GetDisplayHeight(), 2);
		app->GetDisplay()->CopyCompositedFrame(&frame);
		const auto first = frame.Draw_GetPixel_Long(0, 0);
		for (int y = 0; y < app->GetDisplayHeight() && !varied; y += 16)
			for (int x = 0; x < app->GetDisplayWidth(); x += 16)
				if (frame.Draw_GetPixel_Long(x, y) != first)
					varied = true;
	}
	game.System_ProgramState_EndCurrent();
	return varied ? 0 : 4;
}

int main(int argc, char** argv)
{
	const int result = TestNativeMenu(argc, argv);
	// Release the test thread's font map after the game and its GUI are gone.
	pango_cairo_font_map_set_default(nullptr);
	return result;
}

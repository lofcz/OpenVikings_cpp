#include "GameApplication.h"
#include "MasterControlProgram.h"
#include "X2DApplication.h"
#include "X2DDisplay.h"
#include "XBitmap.h"

#include <SDL3/SDL.h>
#include <string>

int main(int argc, char** argv)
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

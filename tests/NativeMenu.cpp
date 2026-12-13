#include "ApplicationStartup.h"
#include "GameProfile.h"
#include "MasterControlProgram.h"
#include "X2DApplication.h"
#include "X2DDisplay.h"
#include "XBitmap.h"

#include <string>

int main(int argc, char** argv)
{
	if (argc != 2)
		return 1;
	NRemaster::gGameVariant = NRemaster::EGameVariant::Cultures2;
	for (const auto initialize : NApplicationStartup::gApplicationInitializers)
		if (initialize)
			initialize();

	std::string options = "intro_skip game_pre_stuff_skip set_language:";
	options += argv[1];
	NMasterControlProgram::CMasterControlProgram game(options.data());
	if (!game.IsReady() || !game.System_ProgramState_StartUpSystem())
		return 2;

	auto* app = NXSys2DApp::CApplication::sTheObjectPtr;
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

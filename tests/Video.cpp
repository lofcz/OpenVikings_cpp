#include "WindowsVideoPlayer.h"
#include "X2DApplication.h"
#include "X2DDisplay.h"

int main(int argc, char** argv)
{
	NXSys2DApp::SApplicationControl control;
	NXSys2DApp::CApplication app(control);
	if (argc != 2 || !app.StartUp())
		return 1;

	NWindowsVideo::CVideoPlayer player;
	for (bool audio : { false, true })
	{
		if (!player.Open(argv[1], audio))
			return 2;
		for (int attempt = 0; attempt < 2; ++attempt)
		{
			player.Start();
			if (!player.IsPlaying())
				return 3;
			for (int frame = 0; frame < 5; ++frame)
			{
				if (!player.Update(app.GetDisplay()))
					return 4;
				app.UpdateDisplay();
				SDL_Delay(32);
			}
			player.Stop();
			if (player.IsPlaying())
				return 5;
		}
		player.Close();
	}
}

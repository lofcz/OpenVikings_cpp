#include "XBitmap.h"
#include "XPalette.h"
#include "X2DApplication.h"
#include "X2DDisplay.h"

int main()
{
	using NXBasics::CBitmap;
	using namespace NXSys2DApp;

	if (!SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE))
		return 6;
	SApplicationControl control;
	CApplication app(control);
	if (!app.StartUp())
		return 7;
	auto* display = app.GetDisplay();

	CBitmap world(8, 6, 2);
	CBitmap hud(8, 6, 2);
	CBitmap scratch(4, 4, 2);
	CBitmap view(&hud, 2, 1, 4, 4);
	display->SetHudBitmap(&hud);
	display->SetHudScratchBitmap(&scratch);
	// A second display cannot clear the active application's borrowed HUD roots.
	{
		CDisplay other(false);
		other.SetHudBitmap(&world);
	}
	if (!IsRemasterHudBitmap(&view) || !IsRemasterHudBitmap(&scratch) || IsRemasterHudBitmap(&world))
		return 1;

	hud.Fill(0xff000000u);
	view.Fill(0x00010203u);
	view.Draw_SetPixel(1, 2, 0x00402010u);
	if (hud.Draw_GetPixel_Long(3, 3) != 0x00402010u || hud.Draw_GetPixel_Long(1, 1) != 0xff000000u)
		return 2;

	world.Fill(0u);
	view.CopyIntoBitmap(&world, -1, 0);
	if (world.Draw_GetPixel_Long(0, 2) != 0x00402010u || world.Draw_GetPixel_Long(3, 2) != 0u)
		return 3;

	std::uint32_t pixel = 0xff808080u;
	CompositeHudPixel(pixel, 0x80402010u);
	if (pixel != 0x80806050u)
		return 4;

	display->DisableHud();

	// The palette lookup ignores alpha and leaves pixels outside the virtual view intact.
	NXBasics::CPalette palette;
	for (unsigned i = 0; i < 256; ++i)
		palette.GetColorData()[4 * i] = static_cast<std::uint8_t>(i);
	view.Draw_SetPixel(0, 0, 0xff012310u);
	view.RemapBrightness(&palette);
	if (hud.Draw_GetPixel_Long(2, 1) != 0x23u || hud.Draw_GetPixel_Long(3, 3) != 0x40u ||
		hud.Draw_GetPixel_Long(5, 4) != 3u || hud.Draw_GetPixel_Long(6, 4) != 0xff000000u)
		return 8;
	return IsRemasterHudBitmap(&view) ? 5 : 0;
}

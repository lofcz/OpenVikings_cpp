#include "XBitmap.h"
#include "render/Hud.h"

int main()
{
	using NXBasics::CBitmap;
	using namespace NXSys2DApp;

	CBitmap world(8, 6, 2);
	CBitmap hud(8, 6, 2);
	CBitmap scratch(4, 4, 2);
	CBitmap view(&hud, 2, 1, 4, 4);
	SetSoftwareHudBitmaps(&hud, &scratch);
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

	SetSoftwareHudBitmaps(nullptr, nullptr);
	return IsRemasterHudBitmap(&view) ? 5 : 0;
}

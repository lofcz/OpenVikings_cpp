#include "X2DDisplay.h"
#include "XBitmap.h"
#include "XSystemManager.h"
#include <cstdio>

int main()
{
	NXBasics::CXBSystemManager system;
	auto* window = CreateWindowExW(0, L"STATIC", L"OpenVikings display test", WS_POPUP | WS_VISIBLE,
		0, 0, 640, 480, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	if (!window)
		return 1;
	{
		NXSys2DApp::CDisplay display(false);
		if (!display.StartUp(window, 320, 200, 32))
			return 2;
		NXBasics::CBitmap source(320, 200, 2), capture(320, 200, 2);
		source.Fill(0x00123456u);
		display.BitmapToScreen(&source, 0, 0);
		display.Update();
		display.CopyCompositedFrame(&capture);
		if (capture.Draw_GetPixel_Long(319, 199) != 0x00123456u)
			return 3;
		const RECT area = display.GetPresentationRectangle();
		const auto w = area.right - area.left, h = area.bottom - area.top;
		if (w <= 0 || h <= 0 || w * 200 != h * 320)
			return 4;
		int width = display.GetWidth(), height = display.GetHeight();
		if (!display.ConfigureHud(width, height))
			return 5;
		NXBasics::CBitmap hud(width, height, 2);
		hud.Fill(0x00654321u);
		display.SetHudBitmap(&hud);
		display.GetWorldComposition()->Fill(0u);
		display.BitmapToScreen(display.GetWorldComposition(), 0, 0);
		display.Update();
		display.CopyCompositedFrame(&capture);
		if (capture.Draw_GetPixel_Long(0, 0) != 0x00654321u)
			return 6;

		// During loading, a full-screen bitmap replaces the world and its HUD.
		display.BitmapToScreen(&source, 0, 0);
		display.Update();
		display.CopyCompositedFrame(&capture);
		if (capture.Draw_GetPixel_Long(0, 0) != 0x00123456u)
			return 7;
		display.DisableHud();
		std::printf("D3D11 viewport %ld x %ld, bitmap and HUD capture OK\n", w, h);
	}
	DestroyWindow(window);
}

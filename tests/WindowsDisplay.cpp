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
		std::printf("D3D11 viewport %ld x %ld, bitmap round trip OK\n", w, h);
	}
	DestroyWindow(window);
}

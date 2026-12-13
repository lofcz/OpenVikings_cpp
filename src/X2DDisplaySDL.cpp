#include "X2DDisplay.h"
#include "X2DApplication.h"
#include "XBitmap.h"
#include "XCrtFileAccess.h"
#include "XMMouseManager.h"
#include "XPixelFormatConverter.h"
#include "render/SDLFrameRenderer.h"

namespace NXSys2DApp
{
	struct CDisplay::SGraphics
	{
		std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer;
		NRemaster::Rendering::CSDLFrameRenderer frames;

		explicit SGraphics(SDL_Renderer* device) : renderer(device, SDL_DestroyRenderer), frames(*device) {}
	};

	bool CDisplay::StartUp(SDL_Window* window, int width, int height, int depth)
	{
		if (!window || mGraphics || !IsSupportedMode(width, height, depth))
			return false;

		mWindowHandle = window;
		NXBasics::g16BitPixelConverter->SetColorMasks(0xf800, 0x07e0, 0x001f);
		NXBasics::g32BitPixelConverter->SetColorMasks(0x00ff0000, 0x0000ff00, 0x000000ff);
		if (!SetDisplayMode(width, height, depth) || (mFullscreen && !SDL_SetWindowFullscreen(window, true)))
		{
			ShutDown();
			return false;
		}

		auto* device = SDL_CreateRenderer(window, nullptr);
		if (!device)
		{
			ShutDown();
			return false;
		}
		mGraphics = new SGraphics(device);
		SDL_SetRenderVSync(device, 1);
		return true;
	}

	void CDisplay::ShutDown()
	{
		delete mGraphics;
		mGraphics = nullptr;
		mWindowHandle = nullptr;
		delete mVideoFrame;
		mVideoFrame = nullptr;
		mVideoActive = mPresentHud = false;
		NXBasics::Runtime_Free(mPixels);
		mPixels = nullptr;
	}

	bool CDisplay::SetDisplayMode(int width, int height, int depth)
	{
		if (!IsSupportedMode(width, height, depth))
			return false;

		if (!mPixels || mWidth != width || mHeight != height)
		{
			const auto bytes = static_cast<std::size_t>(width) * height * sizeof(*mPixels);
			auto* buffer = static_cast<std::uint32_t*>(NXBasics::Runtime_Allocate(bytes));
			if (!buffer)
				return false;

			std::memset(buffer, 0, bytes);
			NXBasics::Runtime_Free(mPixels);
			mPixels = buffer;
			mWidth = width;
			mHeight = height;
			mDepth = depth;
		}
		mVideoActive = false;
		return true;
	}

	void CDisplay::Update()
	{
		if (!mGraphics || (SDL_GetWindowFlags(mWindowHandle) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN)))
			return;
		if (!mGraphics->frames.Present(CurrentFrame()))
			SDL_LogError(SDL_LOG_CATEGORY_RENDER, "OpenVikings presentation failed: %s", SDL_GetError());
	}

	bool CDisplay::ToggleFullscreen()
	{
		if (!mWindowHandle || !SDL_SetWindowFullscreen(mWindowHandle, !mFullscreen))
			return false;

		mFullscreen = !mFullscreen;
		auto* application = CApplication::sTheObjectPtr;
		if (application && application->fullscreenToggledCallback)
			application->fullscreenToggledCallback();
		if (auto* mouse = NXSysMouseManager::CMouseManager::sTheObjectPtr)
			mouse->Callback_FullscreenToggled(mFullscreen);
		return true;
	}

	void CDisplay::UpdateWindowPlacement()
	{
		if (mWindowHandle && !mFullscreen)
			SDL_SetWindowSize(mWindowHandle, mWidth, mHeight);
	}

	SDL_Rect CDisplay::GetPresentationRectangle() const
	{
		int width, height;
		if (!mWindowHandle || !SDL_GetWindowSize(mWindowHandle, &width, &height))
			return {};
		const auto area = NRemaster::Rendering::FitFrame(mWidth, mHeight, width, height, mVideoActive);
		return { area.x, area.y, area.width, area.height };
	}

	SDL_Point CDisplay::ScreenToGame(SDL_Point point) const
	{
		const auto area = GetPresentationRectangle();
		if (area.w <= 0 || area.h <= 0)
			return {};

		const int w = mHudWidth ? mHudWidth : mWidth;
		const int h = mHudHeight ? mHudHeight : mHeight;
		return { static_cast<int>(std::clamp(SDL_lround((double(point.x) - area.x) * w / area.w), 0L, long(w - 1))),
			static_cast<int>(std::clamp(SDL_lround((double(point.y) - area.y) * h / area.h), 0L, long(h - 1))) };
	}

	SDL_Point CDisplay::GameToScreen(SDL_Point point) const
	{
		const auto area = GetPresentationRectangle();
		if (area.w <= 0 || area.h <= 0)
			return {};
		return { area.x + static_cast<int>(SDL_lround(double(point.x) * area.w / (mHudWidth ? mHudWidth : mWidth))),
			area.y + static_cast<int>(SDL_lround(double(point.y) * area.h / (mHudHeight ? mHudHeight : mHeight))) };
	}

	int CDisplay::GetWindowOffsetX() const
	{
		int x = 0;
		SDL_GetWindowPosition(mWindowHandle, &x, nullptr);
		return x;
	}

	int CDisplay::GetWindowOffsetY() const
	{
		int y = 0;
		SDL_GetWindowPosition(mWindowHandle, nullptr, &y);
		return y;
	}
}

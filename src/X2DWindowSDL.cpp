#include "X2DApplication.h"
#include "X2DDisplay.h"
#include "XMMouseManager.h"

#include <new>

namespace NXSys2DApp
{
	CWindow::CWindow(std::int32_t width, std::int32_t height, std::int32_t depth, bool fullscreen)
		: mWindowHandle(SDL_CreateWindow("OpenVikings", width, height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY)),
		  mApplicationActive(false), mWindowActive(false), mInitialized(false), mMouseCaptureSuspended(false), mDisplay(nullptr)
	{
		if (!mWindowHandle || !SDL_StartTextInput(mWindowHandle))
			return;

		mDisplay = new (std::nothrow) CDisplay(fullscreen);
		if (!mDisplay || !mDisplay->StartUp(mWindowHandle, width, height, depth))
			return;

		const auto flags = SDL_GetWindowFlags(mWindowHandle);
		mApplicationActive = (flags & SDL_WINDOW_INPUT_FOCUS) != 0;
		mWindowActive = mApplicationActive && !(flags & SDL_WINDOW_MINIMIZED);
		mInitialized = true;
	}

	CWindow::~CWindow()
	{
		delete mDisplay;
		if (mWindowHandle)
			SDL_DestroyWindow(mWindowHandle);
	}

	void CWindow::Update()
	{
		if (mInitialized && !(SDL_GetWindowFlags(mWindowHandle) & SDL_WINDOW_MINIMIZED))
			mDisplay->Update();
	}

	void CWindow::ToggleFullscreen()
	{
		if (mInitialized)
			mDisplay->ToggleFullscreen();
	}

	void CWindow::FlipToGDISurface()
	{
		// Release cursor constraints before displaying a modal dialog.
		SDL_SetWindowMouseRect(mWindowHandle, nullptr);
		SDL_SetWindowRelativeMouseMode(mWindowHandle, false);
	}

	void CWindow::HandleWindowEvent(const SDL_Event& event)
	{
		auto* mouse = NXSysMouseManager::CMouseManager::sTheObjectPtr;
		switch (event.type)
		{
			case SDL_EVENT_WINDOW_FOCUS_GAINED:
			case SDL_EVENT_WINDOW_FOCUS_LOST:
				mApplicationActive = event.type == SDL_EVENT_WINDOW_FOCUS_GAINED;
				mWindowActive = mApplicationActive && !(SDL_GetWindowFlags(mWindowHandle) & SDL_WINDOW_MINIMIZED);
				if (mouse)
					mouse->Callback_WindowActivationChanged(mWindowActive);
				if (auto* app = CApplication::sTheObjectPtr; app && app->applicationActivationCallback)
					app->applicationActivationCallback();
				break;
			case SDL_EVENT_WINDOW_MINIMIZED:
			case SDL_EVENT_WINDOW_RESTORED:
				mWindowActive = mApplicationActive && event.type == SDL_EVENT_WINDOW_RESTORED;
				if (mouse)
					mouse->Callback_WindowActivationChanged(mWindowActive);
				break;
			case SDL_EVENT_WINDOW_RESIZED:
			case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
			case SDL_EVENT_WINDOW_MOVED:
				if (mouse)
					mouse->ResetWindowsMouseState();
				break;
			case SDL_EVENT_WINDOW_EXPOSED:
				Update();
				break;
		}
	}

	bool CApplication::DoMessages()
	{
		if (!mWindow)
			return false;

		auto* mouse = NXSysMouseManager::CMouseManager::sTheObjectPtr;
		auto* keys = NXSysKeyManager::CKeyManager::sTheObjectPtr;
		SDL_Event event;
		for (unsigned count = 0; count < 1024 && SDL_PollEvent(&event); ++count)
		{
			if (event.type == SDL_EVENT_QUIT)
				return false;
			if (auto* target = SDL_GetWindowFromEvent(&event); target && target != GetWindowHandle())
				continue;
			if (windowMessageCallback && windowMessageCallback(GetWindowHandle(), event) == 0)
				continue;
			if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
				return false;

			if (fullscreenToggle && (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) &&
				(event.key.key == SDLK_F11 || (event.key.key == SDLK_RETURN && (event.key.mod & SDL_KMOD_ALT))))
			{
				if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
					ToggleFullscreen();
				continue;
			}

			if (keys)
				mKeyboard.HandleEvent(event, *keys);
			mWindow->HandleWindowEvent(event);
			const bool button = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP;
			if (mouse && (button || event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_WHEEL))
				mouse->HandleMouseEvent(event);

			// Preserve one button transition per game update, matching the Win32 pump.
			if (button)
				break;
		}

		if (mouse)
			mouse->UpdateMouseState();
		return true;
	}
}

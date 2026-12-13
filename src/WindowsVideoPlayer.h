#pragma once
#ifdef _WIN32
#include <amstream.h>
#include <cstddef>
#include <cstdint>
#include <ddraw.h>
#include <ddstream.h>
#include <Windows.h>
#else
#include "BinkVideoDecoder.h"
#endif

namespace NXSys2DApp
{
	class CDisplay;
}

namespace NWindowsVideo
{
	// The original class name is unresolved; fields follow verified COM identities.
	class CVideoPlayer
	{
	  public:
		CVideoPlayer();
		~CVideoPlayer();
		CVideoPlayer(const CVideoPlayer&) = delete;
		CVideoPlayer& operator=(const CVideoPlayer&) = delete;
		bool Open(const char* fileName, bool enableAudio);
		void Close();
		void Start();
		void Stop();
		bool Update(NXSys2DApp::CDisplay* display);

		bool IsPlaying() const
		{

			return mPlaying != 0;
		}

		inline static CVideoPlayer* sTheObjectPtr = nullptr;

	  private:
#ifdef _WIN32
		bool l_CheckAvailability();
		IDirectDraw* mDirectDraw;
		IAMMultiMediaStream* mMultiMediaStream;
		IMediaStream* mMediaStream;
		IDirectDrawMediaStream* mDrawMediaStream;
		IDirectDrawSurface* mSurface;
		IDirectDrawStreamSample* mSample;
		RECT mSourceRectangle;
		std::uint8_t mAvailable;
		std::uint8_t mPlaying;
		std::byte mPadding[2];
#else
		std::unique_ptr<CBinkVideoDecoder> mDecoder;
		bool mPlaying = false;
#endif
	};

#ifdef _WIN32
	// All members are native COM pointers or fixed-width scalar/RECT fields.
	static_assert(sizeof(CVideoPlayer) == (sizeof(void*) == 8 ? 72 : 44));
#endif
}
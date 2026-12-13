#include "WindowsVideoPlayer.h"
#include "XFile.h"
#include <cstring>

namespace NWindowsVideo
{
	CVideoPlayer::CVideoPlayer()
	{
		sTheObjectPtr = this;
	}

	CVideoPlayer::~CVideoPlayer()
	{
		Close();
		if (sTheObjectPtr == this)
			sTheObjectPtr = nullptr;
	}

	bool CVideoPlayer::Open(const char* fileName, bool enableAudio)
	{
		Close();
		char path[260];
		if (!fileName || std::strlen(fileName) >= sizeof(path) || !NXBasics::CFile::FileSystem_Tool_GetRealFilename(fileName, path))
			return false;
		auto decoder = std::make_unique<CBinkVideoDecoder>();
		if (!decoder->Open(path, enableAudio))
			return false;
		mDecoder = std::move(decoder);
		return true;
	}

	void CVideoPlayer::Close()
	{
		Stop();
		mDecoder.reset();
	}

	void CVideoPlayer::Start()
	{
		mPlaying = mDecoder && mDecoder->Start();
	}

	void CVideoPlayer::Stop()
	{
		if (mDecoder)
			mDecoder->Stop();
		mPlaying = false;
	}

	bool CVideoPlayer::Update(NXSys2DApp::CDisplay* display)
	{
		if (!mPlaying || !display)
			return false;
		const bool ok = mDecoder->Update(display);
		mPlaying = mDecoder->IsPlaying();
		return ok;
	}
}

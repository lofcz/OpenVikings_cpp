#include "GameMusic.h"
#include "GameProfile.h"
#include "MasterPropertyManager.h"
#include "XCrtFileAccess.h"

#if defined(_WIN32) || defined(OV_ENABLE_DMUSIC)
#include "DMManager.h"
#endif
#ifdef _WIN32
#include "CDAudioManager.h"
#include "GameMedia.h"
#endif

#include <algorithm>
#include <filesystem>
#include <new>
#include <string>
#include <system_error>

namespace NGameMusic
{
	namespace
	{
		// Master control owns startup and shutdown. The game and UI borrow playback interfaces.
		struct IScoreBackend : IScore
		{
			virtual void Update() = 0;
			virtual void Stop() = 0;
			virtual void StopWorker() = 0;
			virtual void ShutDown() = 0;
		};

		struct IDiscBackend : ICompactDisc
		{
			virtual void Update() = 0;
			virtual void StopIfPlaying() = 0;
			virtual void ShutDown() = 0;
		};

		IScoreBackend* score = nullptr;
		IDiscBackend* disc = nullptr;

#if defined(_WIN32) || defined(OV_ENABLE_DMUSIC)
		class CScore final : public IScoreBackend
		{
		  public:
			void Update() override
			{
				NDMManager::Update(gDirectMusicManager);
			}

			void Stop() override
			{
				NDMManager::ProcessEvent(gDirectMusicManager, 0, 0, 1);
			}

			void StopWorker() override
			{
				NDMManager::Exit(gDirectMusicManager);
			}

			void ShutDown() override
			{
				auto* manager = gDirectMusicManager;
				NDMManager::Destruct(manager);
				NXBasics::Runtime_Free(manager);
			}

			void Play(std::int32_t event, std::uint32_t variant) override
			{
				NDMManager::ProcessEvent(gDirectMusicManager, event, variant, 2);
			}

			bool PendingOrPlaying() const override
			{
				return NDMManager::HasPendingOrActiveEvent(gDirectMusicManager);
			}

			int Volume() const override
			{
				return NDMManager::MainVolume_Get(gDirectMusicManager);
			}

			void SetVolume(int percent) override
			{
				NDMManager::MainVolume_Set(gDirectMusicManager, percent);
			}
		};

		void StartScore(NMasterPropertyManager::CPropertyManager& properties)
		{
			if (properties.Property_DoesExists("dm_off"))
				return;

			std::string directory;
			try
			{
				directory = std::filesystem::absolute(NRemaster::GetRelativeMusicDirectory()).make_preferred().string();
			}
			catch (const std::system_error&)
			{
				return;
			}

			auto* memory = NXBasics::Runtime_AllocateWithNewHandler(NDMManager::ManagerSize, 1);
			if (!memory)
				return;

			NDMManager::Construct(memory);
			static CScore backend;
			if (!NDMManager::Init(gDirectMusicManager, 0, directory.c_str()))
			{
				backend.ShutDown();
				return;
			}

			score = &backend;
			if (properties.Property_DoesExists("dm_volume"))
				score->SetVolume(properties.Property_GetIntegerValue("dm_volume"));
		}
#endif

#ifdef _WIN32
		using CdManager = NCDAudioManager::CCDAudioManager;

		class CCompactDisc final : public IDiscBackend
		{
		  public:
			void Update() override
			{
				CdManager::sTheObjectPtr->CheckLoopTrack();
			}

			void StopIfPlaying() override
			{
				if (CdManager::sTheObjectPtr->IsStillPlaying())
					Stop();
			}

			void ShutDown() override
			{
				auto* cd = CdManager::sTheObjectPtr;
				cd->~CdManager();
				NXBasics::Runtime_Free(cd);
			}

			std::uint32_t ReadTrackCount() override
			{
				const char drive = NRemaster::GameMedia::FindCDDrive();
				auto* cd = CdManager::sTheObjectPtr;
				return drive && cd->Init(drive) ? cd->NumberOfTracks() : 0;
			}

			std::uint32_t CurrentTrack() override
			{
				return CdManager::sTheObjectPtr->GetCurrentTrack();
			}

			void Start(std::uint32_t track) override
			{
				CdManager::sTheObjectPtr->StartTrack(track);
			}

			void Stop() override
			{
				CdManager::sTheObjectPtr->StopTrack();
			}

			int Volume() override
			{
				return CdManager::sTheObjectPtr->GetVolume() * 100u / UINT16_MAX;
			}

			void SetVolume(int percent) override
			{
				CdManager::sTheObjectPtr->SetVolume((std::clamp)(percent, 0, 100) * UINT16_MAX / 100);
			}
		};
#endif
	}

	IScore* Score()
	{
		return score;
	}

	ICompactDisc* Disc()
	{
		return disc;
	}

	Mode SelectedMode()
	{
		auto& properties = *NMasterPropertyManager::CPropertyManager::sTheObjectPtr;
		const auto mode = static_cast<Mode>(properties.Property_GetIntegerValue("music_mode"));
		if ((mode == Mode::Score && Score()) || (mode == Mode::Disc && Disc()))
			return mode;
		return Mode::Off;
	}

	void StartUp()
	{
		auto& properties = *NMasterPropertyManager::CPropertyManager::sTheObjectPtr;
#if defined(_WIN32) || defined(OV_ENABLE_DMUSIC)
		if (!score)
			StartScore(properties);
#endif
#ifdef _WIN32
		if (!Disc() && !properties.Property_DoesExists("cda_off"))
		{
			if (auto* memory = NXBasics::Runtime_AllocateWithNewHandler(sizeof(CdManager), 1))
			{
				auto* cd = ::new (memory) CdManager;
				cd->Init(NRemaster::GameMedia::FindCDDrive());
				static CCompactDisc backend;
				disc = &backend;
			}
		}
#endif
		if (SelectedMode() == Mode::Off)
			properties.Property_Add("music_mode", true, static_cast<int>(Mode::Off), nullptr);
	}

	void Update()
	{
		if (score)
			score->Update();
		if (disc)
			disc->Update();
	}

	void StopWorker()
	{
		if (score)
			score->StopWorker();
	}

	void ShutDown()
	{
		if (disc)
			disc->ShutDown();
		if (score)
			score->ShutDown();
		disc = nullptr;
		score = nullptr;
	}

	void StopScore()
	{
		if (score)
			score->Stop();
	}

	void StartCdTrack(std::uint32_t track)
	{
		if (disc)
			disc->Start(track);
	}

	void StopCdIfPlaying()
	{
		if (disc)
			disc->StopIfPlaying();
	}
}

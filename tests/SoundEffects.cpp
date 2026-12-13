#include "DSManager.h"
#include "GameProfile.h"
#include "GameMusic.h"
#include "MasterPropertyManager.h"
#include "XFileAccess.h"

#include <SDL3/SDL.h>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace
{
	struct Levels
	{
		std::atomic<bool> left{false}, right{false};
	};

	void SDLCALL ObserveMix(void* data, const SDL_AudioSpec* spec, float* buffer, int bytes)
	{
		auto& levels = *static_cast<Levels*>(data);
		if (spec->channels != 2)
			return;
		for (int i = 0; i + 1 < bytes / static_cast<int>(sizeof(float)); i += 2)
		{
			if (std::abs(buffer[i]) > 0.01f)
				levels.left = true;
			if (std::abs(buffer[i + 1]) > 0.01f)
				levels.right = true;
		}
	}

	bool CheckPan(const char* wave)
	{
		using namespace NDSManager;
		Levels levels;
		SDL_AudioDeviceID device{};
		if (SoundDevice_Initialize(&device, nullptr, 2, 2, 44100, 16) < 0)
			return false;
		SPreloadWave sample{};
		const bool playing = SDL_SetAudioPostmixCallback(device, ObserveMix, &levels) &&
			ls_WaveFile_Load(&device, wave, &sample.sound, &sample.waveData) &&
			Sound_SetVolumeAndPan(sample.sound, 0, -10000) == 0 && Sound_Play(sample.sound, 0, 1) == 0;
		const auto deadline = SDL_GetTicks() + 1000;
		while (playing && !levels.left && SDL_GetTicks() < deadline)
			SDL_Delay(5);
		sample.FreeData();
		SoundDevice_Destroy(&device);
		return playing && levels.left && !levels.right;
	}

	int Exercise(const char* wave)
	{
		if (!CheckPan(wave))
			return 13;
		NDSManager::CManager manager(nullptr, false);
		if (!manager.Quality_Set(2))
			return 1;

		std::uint32_t id, duplicate;
		if (!manager.PreloadWave_Load(wave, &id) || !manager.PreloadWave_Load(wave, &duplicate) || id != duplicate)
			return 2;
		if (!manager.PreloadWave_Play(id, 100, 2, 0, false, 0) || manager.PreloadWave_Play(id, 100, 1, 64, false, 0))
			return 3;
		manager.MainVolume_Set(65);
		SDL_Delay(80);
		if (!manager.PreloadWave_IsRunning(id) || !manager.PreloadWave_ChangeVolume(id, 0, true, 10))
			return 4;
		SDL_Delay(30);
		manager.System_Update();
		if (manager.PreloadWave_IsRunning(id) || !manager.Quality_Set(1) ||
			!manager.PreloadWave_Play(id, 100, 1, 128, false, 0))
			return 5;

		if (!manager.FireAndForget_LoadAndPlay(wave, 100, 99, 1, false, false, 0))
			return 6;
		const auto deadline = SDL_GetTicks() + 3000;
		while (manager.PreloadWave_IsRunning(id) || manager.FireAndForget_IsRunning(99))
		{
			if (SDL_GetTicks() >= deadline)
				return 7;
			SDL_Delay(5);
			manager.System_Update();
		}
		if (!manager.PreloadWave_Play(id, 100, 2, 64, false, 0) || !manager.PreloadWave_Unload(id))
			return 8;

		for (unsigned i = 0; i < 41; ++i)
			if (!manager.FireAndForget_LoadAndPlay(wave, 50, i, 2, false, false, 0))
				return 9;
		if (manager.FireAndForget_IsRunning(0) || !manager.FireAndForget_IsRunning(1) ||
			!manager.FireAndForget_IsRunning(40) || !manager.FireAndForget_StopAll())
			return 10;
		return 0;
	}

	int Run(int argc, char** argv)
	{
		using namespace NXBasics;
		// Disabling music must leave the effects mixer usable.
		NMasterPropertyManager::CPropertyManager properties;
		properties.Property_Add("music_mode", true, 2, nullptr);
		properties.Property_Add("dm_off", true, 1, nullptr);
		NGameMusic::StartUp();
		const bool disabled = !NGameMusic::Score() && !NGameMusic::Disc() &&
			NGameMusic::SelectedMode() == NGameMusic::Mode::Off && properties.Property_GetIntegerValue("music_mode") == 1;
		NGameMusic::ShutDown();
		if (!disabled)
			return 14;
		if (argc > 1)
		{
			NRemaster::gGameVariant = NRemaster::EGameVariant::Cultures2;
			SArchiveState archive{};
			Archive_Initialize(&archive, argv[1]);
			if (CFile::FileSystem_FileLibrary_Add(&archive) < 0)
				return 11;
			const int result = Exercise("data\\engine2d\\bin\\sounds\\gui\\click_confirm.wav");
			CFile::FileSystem_FileLibrary_Remove(&archive);
			Archive_Destroy(&archive);
			return result;
		}

		// 512 frames of mono unsigned PCM at 22050 Hz.
		const unsigned char header[] = {
			'R','I','F','F',36,2,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,
			1,0,1,0,34,86,0,0,34,86,0,0,1,0,8,0,'d','a','t','a',0,2,0,0
		};
		const auto root = std::filesystem::temp_directory_path() / ("ov-sound-" + std::to_string(getpid()));
		if (!std::filesystem::create_directory(root))
			return 12;
		const auto path = root / "sound.wav";
		std::ofstream out(path, std::ios::binary);
		out.write(reinterpret_cast<const char*>(header), sizeof(header));
		for (int i = 0; i < 512; ++i)
			out.put(i & 32 ? 192 : 64);
		out.close();
		const int result = Exercise(path.c_str());
		std::filesystem::remove_all(root);
		return result;
	}
}

int main(int argc, char** argv)
{
	SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
	const int result = Run(argc, argv);
	if (result)
		std::fprintf(stderr, "Sound test failed at %d (%s)\n", result, SDL_GetError());
	SDL_Quit();
	return result;
}

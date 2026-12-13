#include "GameMusic.h"
#include "GameProfile.h"
#include "MasterPropertyManager.h"
#include <filesystem>
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <fstream>

int main(int argc, char** argv)
{
	if (argc != 2)
		return 1;
	char output[] = "/tmp/openvikings-score-XXXXXX";
	const int file = mkstemp(output);
	if (file < 0)
		return 1;
	close(file);
	SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "disk", SDL_HINT_OVERRIDE);
	SDL_SetHintWithPriority(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, output, SDL_HINT_OVERRIDE);
	// Exercise the real startup path against a private game root.
	namespace fs = std::filesystem;
	const auto workingDirectory = fs::current_path();
	const auto root = fs::path(std::string(output) + ".game");
	fs::create_directories(root / "DataX");
	fs::create_directory_symlink(fs::absolute(argv[1]), root / "DataX" / "DM");
	fs::current_path(root);
	NRemaster::gGameVariant = NRemaster::EGameVariant::Cultures2;
	NMasterPropertyManager::CPropertyManager properties;
	properties.Property_Add("music_mode", true, 2, nullptr);
	properties.Property_Add("dm_volume", true, 80, nullptr);
	NGameMusic::StartUp();
	auto* score = NGameMusic::Score();
	if (!score || NGameMusic::SelectedMode() != NGameMusic::Mode::Score || score->Volume() != 80)
		return 2;
	score->Play(2, 1);
	const bool accepted = score->PendingOrPlaying();
	if (accepted)
		SDL_Delay(2500);
	score->SetVolume(0);
	const bool muted = accepted && !score->PendingOrPlaying() && score->Volume() == 0;
	if (muted)
		SDL_Delay(750); // Drain samples already queued on the audio thread.
	NGameMusic::StopWorker();
	const bool retained = NGameMusic::Score() == score;
	NGameMusic::ShutDown();
	fs::current_path(workingDirectory);
	fs::remove_all(root);

	// Inspect actual device output after shutdown, not the queued request.
	std::ifstream audio(output, std::ios::binary);
	std::remove(output);
	if (!muted || !retained || NGameMusic::Score())
		return 2;
	int nonzero = 0;
	int silentTail = 0;
	float sample;
	while (audio.read(reinterpret_cast<char*>(&sample), sizeof(sample)))
	{
		if (!std::isfinite(sample))
			return 3;
		if (std::abs(sample) > 0.0001f)
		{
			++nonzero;
			silentTail = 0;
		}
		else
			++silentTail;
	}
	if (nonzero <= 512)
		return 4;
	// At least 100 ms of silence at 44.1 kHz stereo after muting.
	return silentTail >= 8820 ? 0 : 5;
}

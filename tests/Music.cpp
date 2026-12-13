#include "DMManager.h"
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
	alignas(NDMManager::SManagerStorage) std::byte bytes[NDMManager::ManagerSize];
	auto* manager = NDMManager::Construct(bytes);
	const bool accepted = NDMManager::Init(manager, 0, argv[1])
		&& NDMManager::MainVolume_Set(manager, 80)
		&& NDMManager::ProcessEvent(manager, 2, 1, 2)
		&& NDMManager::HasPendingOrActiveEvent(manager);
	if (accepted)
		SDL_Delay(2500);
	NDMManager::Destruct(manager);

	// Inspect actual device output after shutdown, not the queued request.
	std::ifstream audio(output, std::ios::binary);
	std::remove(output);
	if (!accepted || gDirectMusicManager)
		return 2;
	int nonzero = 0;
	float sample;
	while (audio.read(reinterpret_cast<char*>(&sample), sizeof(sample)))
	{
		if (!std::isfinite(sample))
			return 3;
		if (std::abs(sample) > 0.0001f)
			++nonzero;
	}
	return nonzero > 512 ? 0 : 4;
}

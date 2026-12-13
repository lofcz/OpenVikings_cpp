#include "DSManager.h"
#include "XCrtFileAccess.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <memory>
#include <new>

namespace NDSManager
{
	namespace
	{
		// The manager owns the decoded wave and wrapper. Only playing voices bind
		// a stream to the shared device, so idle preloads cost no mixer time.
		struct Voice
		{
			SDL_AudioDeviceID device;
			const float* samples;
			int frames;
			int frequency;
			SDL_AudioStream* stream = nullptr;
			int position = 0;
			float left = 1, right = 1;
			bool loop = false;
		};

		SDL_AudioDeviceID DeviceId(const void* storage)
		{
			SDL_AudioDeviceID id{ };
			std::memcpy(&id, storage, sizeof(id));

			return id;
		}

		// SDL holds the stream lock here. Feed stereo in small blocks so changes
		// to pan and fades apply on the next device request, including in loops.
		void SDLCALL Feed(void* userdata, SDL_AudioStream* stream, int additional, int)
		{
			auto& voice = *static_cast<Voice*>(userdata);
			float output[512 * 2];
			constexpr int frameBytes = 2 * sizeof(float);

			while (additional > 0 && voice.position < voice.frames)
			{
				const int count = std::min(512, 1 + (additional - 1) / frameBytes);
				int produced = 0;

				while (produced < count && voice.position < voice.frames)
				{
					output[produced * 2] = voice.samples[voice.position * 2] * voice.left;
					output[produced * 2 + 1] = voice.samples[voice.position * 2 + 1] * voice.right;
					++produced;

					if (++voice.position == voice.frames && voice.loop)
						voice.position = 0;
				}

				if (!SDL_PutAudioStreamData(stream, output, produced * frameBytes))
					voice.position = voice.frames;

				if (voice.position == voice.frames)
					SDL_FlushAudioStream(stream);

				additional -= produced * frameBytes;
			}
		}

		// DirectSound specifies attenuation in hundredths of a decibel.
		float Gain(std::int32_t attenuation)
		{

			return attenuation <= -10000 ? 0.0f : std::pow(10.0f, attenuation / 2000.0f);
		}
	}

	std::int32_t SoundDevice_Initialize(void* storage, void*, std::uint32_t, std::uint32_t channels, std::uint32_t rate, std::uint32_t bits)
	{
		if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
			return -1;

		const SDL_AudioSpec format{ bits == 8 ? SDL_AUDIO_U8 : SDL_AUDIO_S16, static_cast<int>(channels), static_cast<int>(rate) };
		const auto id = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &format);

		if (!id)
		{
			SDL_QuitSubSystem(SDL_INIT_AUDIO);
			return -1;
		}

		std::memcpy(storage, &id, sizeof(id));

		return 0;
	}

	void SoundDevice_Destroy(void* storage)
	{
		if (const auto id = DeviceId(storage))
		{
			SDL_CloseAudioDevice(id);
			std::memset(storage, 0, sizeof(id));
			SDL_QuitSubSystem(SDL_INIT_AUDIO);
		}
	}

	bool DecodeWaveSDL(void* device, void** sound, std::uint8_t** waveData, std::uint32_t fileSize)
	{
		SDL_AudioSpec format{ };
		Uint8* decoded = nullptr;
		Uint32 length = 0;
		auto* input = SDL_IOFromConstMem(*waveData, fileSize);

		if (!input || !SDL_LoadWAV_IO(input, true, &format, &decoded, &length))
			return false;

		std::unique_ptr<Uint8, decltype(&SDL_free)> decodedOwner(decoded, SDL_free);

		if (length == 0 || length > INT_MAX || format.freq <= 0)
			return false;

		const SDL_AudioSpec stereo{ SDL_AUDIO_F32, 2, format.freq };
		Uint8* converted = nullptr;
		int bytes = 0;

		if (!SDL_ConvertAudioSamples(&format, decoded, static_cast<int>(length), &stereo, &converted, &bytes))
			return false;

		std::unique_ptr<Uint8, decltype(&SDL_free)> convertedOwner(converted, SDL_free);
		const int frames = bytes / static_cast<int>(2 * sizeof(float));

		if (frames <= 0)
			return false;

		auto* storage = NXBasics::Runtime_AllocateWithNewHandler(sizeof(Voice));

		if (!storage)
			return false;

		auto* samples = static_cast<float*>(NXBasics::Runtime_AllocateWithNewHandler(bytes));

		if (!samples)
		{
			NXBasics::Runtime_Free(storage);
			return false;
		}

		std::memcpy(samples, converted, bytes);
		NXBasics::Runtime_Free(*waveData);
		*waveData = reinterpret_cast<std::uint8_t*>(samples);
		*sound = new (storage) Voice{ DeviceId(device), samples, frames, format.freq };

		return true;
	}

	std::int32_t Sound_Stop(void* sound)
	{
		auto& voice = *static_cast<Voice*>(sound);

		if (voice.stream)
		{
			SDL_DestroyAudioStream(voice.stream);
			voice.stream = nullptr;
		}

		return 0;
	}

	void Sound_Destroy(void* sound)
	{
		Sound_Stop(sound);
		static_cast<Voice*>(sound)->~Voice();
	}

	std::int32_t Sound_ResetPosition(void* sound)
	{
		auto& voice = *static_cast<Voice*>(sound);

		if (voice.stream)
			SDL_LockAudioStream(voice.stream);

		voice.position = 0;

		if (voice.stream)
		{
			SDL_ClearAudioStream(voice.stream);
			SDL_UnlockAudioStream(voice.stream);
		}

		return 0;
	}

	std::int32_t Sound_SetFrequency(void* sound, std::uint32_t frequency)
	{
		auto& voice = *static_cast<Voice*>(sound);

		if (frequency == 0 || frequency > INT_MAX)
			return -1;

		const SDL_AudioSpec spec{ SDL_AUDIO_F32, 2, static_cast<int>(frequency) };

		if (voice.stream && !SDL_SetAudioStreamFormat(voice.stream, &spec, nullptr))
			return -1;

		voice.frequency = spec.freq;

		return 0;
	}

	std::int32_t Sound_SetVolumeAndPan(void* sound, std::int32_t volume, std::int32_t pan)
	{
		auto& voice = *static_cast<Voice*>(sound);
		const float gain = Gain(volume);

		if (voice.stream)
			SDL_LockAudioStream(voice.stream);

		voice.left = gain * (pan > 0 ? Gain(-pan) : 1);
		voice.right = gain * (pan < 0 ? Gain(pan) : 1);

		if (voice.stream)
			SDL_UnlockAudioStream(voice.stream);

		return 0;
	}

	std::uint32_t Sound_IsPlaying(void* sound)
	{
		auto& voice = *static_cast<Voice*>(sound);

		if (!voice.stream)
			return 0;

		SDL_LockAudioStream(voice.stream);
		const bool playing = voice.position < voice.frames || SDL_GetAudioStreamAvailable(voice.stream) > 0;
		SDL_UnlockAudioStream(voice.stream);

		if (!playing)
			Sound_Stop(sound);

		return playing;
	}

	std::int32_t Sound_Play(void* sound, std::uint32_t, std::uint32_t flags)
	{
		auto& voice = *static_cast<Voice*>(sound);

		if (Sound_IsPlaying(sound))
			return 0;

		if (voice.position == voice.frames)
			voice.position = 0;

		voice.loop = (flags & 1u) != 0;
		const SDL_AudioSpec source{ SDL_AUDIO_F32, 2, voice.frequency };
		voice.stream = SDL_CreateAudioStream(&source, &source);

		if (!voice.stream || !SDL_SetAudioStreamGetCallback(voice.stream, Feed, &voice) ||
		    !SDL_BindAudioStream(voice.device, voice.stream))
		{
			Sound_Stop(sound);
			return -1;
		}

		return 0;
	}
}
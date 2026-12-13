#include "platform/SDLDesktop.h"
#include <SDL3/SDL_main.h>
#ifdef OV_ENGINE_ASSETS
#include "ArchiveImage.h"
#endif

#include <charconv>
#include <cstdio>
#include <memory>
#include <string_view>

namespace
{
	class BitmapViewer final : public NRemaster::Platform::ISDLApplication
	{
	  public:
		BitmapViewer(const SDL_Surface& bitmap, int limit)
			: mBitmap(bitmap), mRemaining(limit) {}

		bool OnEvent(const SDL_Event& event) override
		{
			return event.type != SDL_EVENT_KEY_DOWN || event.key.key != SDLK_ESCAPE;
		}

		bool NextFrame(bool, NRemaster::Rendering::SFrame& frame) override
		{
			if (mRemaining == 0)
				return false;
			if (mRemaining > 0)
				--mRemaining;

			frame.world = { static_cast<const std::uint32_t*>(mBitmap.pixels), mBitmap.w, mBitmap.h,
				static_cast<std::size_t>(mBitmap.pitch) / sizeof(std::uint32_t) };
			return true;
		}

	  private:
		const SDL_Surface& mBitmap;
		int mRemaining;
	};

	int Usage(const char* executable)
	{
		std::fprintf(stderr, "Usage: %s <image.bmp> [--frames N]\n", executable);
#ifdef OV_ENGINE_ASSETS
		std::fprintf(stderr, "       %s --archive <dataNNNN.lib> [entry.bmp|entry.pcx] [--frames N]\n", executable);
#endif
		return 2;
	}
}

int main(int argc, char** argv)
{
	const char* path = nullptr;
	const char* archive = nullptr;
	int limit = -1;
	for (int i = 1; i < argc; ++i)
	{
		const std::string_view arg(argv[i]);
		if (arg == "--frames")
		{
			if (++i == argc || limit != -1)
				return Usage(argv[0]);
			const std::string_view value(argv[i]);
			const auto end = value.data() + value.size();
			const auto result = std::from_chars(value.data(), end, limit);
			if (result.ec != std::errc{} || result.ptr != end || limit <= 0)
				return Usage(argv[0]);
		}
#ifdef OV_ENGINE_ASSETS
		else if (arg == "--archive" && !archive && i + 1 < argc)
			archive = argv[++i];
#endif
		else if (!path && arg.substr(0, 2) != "--")
			path = argv[i];
		else
			return Usage(argv[0]);
	}
	if (!path && !archive)
		return Usage(argv[0]);

	using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
	Surface source(nullptr, SDL_DestroySurface);
#ifdef OV_ENGINE_ASSETS
	ArchiveImage image;
	if (archive)
	{
		if (!image.Load(archive, path))
		{
			std::fprintf(stderr, "Cannot load game image from %s\n", archive);
			return 1;
		}
		source.reset(SDL_CreateSurfaceFrom(image.width, image.height, SDL_PIXELFORMAT_XRGB8888, image.pixels.data(), image.width * 4));
	}
	else
#endif
		source.reset(SDL_LoadBMP(path));
	Surface bitmap(source ? SDL_ConvertSurface(source.get(), SDL_PIXELFORMAT_XRGB8888) : nullptr, SDL_DestroySurface);
	if (!bitmap)
	{
		std::fprintf(stderr, "%s: %s\n", path ? path : archive, SDL_GetError());
		return 1;
	}
	source.reset();

	BitmapViewer viewer(*bitmap, limit);
	if (!NRemaster::Platform::RunDesktop("OpenVikings", bitmap->w, bitmap->h, viewer))
	{
		std::fprintf(stderr, "SDL desktop failed: %s\n", SDL_GetError());
		return 1;
	}
	return 0;
}

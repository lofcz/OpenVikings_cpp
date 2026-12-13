#pragma once

#include <cstdint>
#include <vector>

struct ArchiveImage
{
	std::vector<std::uint32_t> pixels;
	int width = 0, height = 0;
	bool Load(const char* archive, const char* entry);
};

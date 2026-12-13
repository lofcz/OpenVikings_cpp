#include "GameMedia.h"
#include "MasterPropertyManager.h"
#include "XFile.h"
#include "XSystemManager.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

namespace
{
	namespace fs = std::filesystem;
	using namespace NRemaster::GameMedia;

	// Each library supplies the same file, with one byte identifying its source.
	void WriteLibrary(const fs::path& path, char id)
	{
		std::ofstream out(path, std::ios::binary);
		const std::uint32_t header[] = { 0, 0, 1, 5 };
		const std::uint32_t entry[] = { sizeof(header) + 5 + 2 * sizeof(std::uint32_t), 1 };
		out.write(reinterpret_cast<const char*>(header), sizeof(header));
		out.write("a.txt", 5);
		out.write(reinterpret_cast<const char*>(entry), sizeof(entry));
		out.put(id);
	}

	char ReadSource()
	{
		NXBasics::CFile file("a.txt", false);
		char id = 0;
		if (file.OpenForReading(false, true))
			file.Read(&id, 1);
		return id;
	}

	int Check()
	{
		NXBasics::CXBSystemManager system;
		NMasterPropertyManager::CPropertyManager properties;
		fs::create_directories("DataX/Libs");
		WriteLibrary("DataX/Libs/data0001.lib", 'A');
		WriteLibrary("DataX/Libs/data0002.lib", 'B');

		properties.Property_Add("use_data_file_1", false, 0, "missing.lib");
		MountArchives(properties);
		const bool defaultOrder = IsPresent() && ReadSource() == 'B';
		UnmountArchives();
		if (!defaultOrder || IsPresent() || ReadSource())
			return 1;

		// More configured libraries than slots must still honor patch priority.
		for (int index = 0; index < 10; ++index)
		{
			const auto name = "custom" + std::to_string(index) + ".lib";
			WriteLibrary(name, static_cast<char>('0' + index));
			const auto key = "use_data_file_" + std::to_string(index);
			properties.Property_Add(key.c_str(), false, 0, name.c_str());
		}
		MountArchives(properties);
		const bool customOrder = IsPresent() && ReadSource() == '9';
		UnmountArchives();
		return customOrder && !IsPresent() && !ReadSource() ? 0 : 2;
	}
}

int main()
{
	const auto previous = fs::current_path();
	const auto root = fs::temp_directory_path() / ("ov-media-test-" + std::to_string(getpid()));
	if (!fs::create_directory(root))
		return 3;
	fs::current_path(root);
	const int result = Check();
	fs::current_path(previous);
	fs::remove_all(root);
	return result;
}

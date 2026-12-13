#include "XDirectoryScanner.h"

#include <cstdlib>
#include <filesystem>
#include <string>

namespace
{
	void Check(bool condition)
	{
		if (!condition)
			std::abort();
	}
}

int main()
{
	using namespace NXBasics;
	char root[] = "/tmp/openvikings-runtime-XXXXXX";
	Check(::mkdtemp(root) != nullptr);
	const auto folder = std::string(root) + "\\Assets";
	const auto lookup = std::string(root) + "\\ASSETS";
	const auto file = folder + "\\Level.DAT";
	const auto alias = lookup + "\\level.dat";
	Check(Runtime_CreateDirectory(folder.c_str()) == 0);

	const auto fd = Runtime_Open(file.c_str(), 0x8301, 0x180);
	Check(fd >= 0);
	Check(Runtime_Write(fd, "abc", 3) == 3);
	Check(Runtime_GetFileSize(fd) == 3);
	Check(Runtime_Close(fd) == 0);

	auto* stream = Runtime_OpenStream(alias.c_str(), "rb");
	Check(stream && Runtime_ReadStreamCharacter(stream) == 'a');
	Check(Runtime_SeekStream(stream, 0, SEEK_END) == 0);
	Check(Runtime_ReadStreamCharacter(stream) == EOF && (stream->flags & 0x10));
	Check(Runtime_CloseStream(stream) == 0);

	Check(DirectoryScanner_GetNumberOfMatchingFiles(root, nullptr, true) == 1);
	SDirectoryScannerState scanner;
	DirectoryScanner_Initialize(&scanner);
	Check(DirectoryScanner_GetFirstMatchingFile(&scanner, lookup.c_str(), "dat", false));
	Check(DirectoryScanner_GetCurrentNamePtr(&scanner) == lookup + "\\Level.DAT");
	Check(!DirectoryScanner_GetNextMatchingFile(&scanner));
	Check(scanner.searchHandle == -1);
	DirectoryScanner_Destroy(&scanner);

	const auto renamed = lookup + "\\save.tmp";
	Check(Runtime_RenameFile(alias.c_str(), renamed.c_str()) == 0);
	Check(Runtime_RemoveFile(renamed.c_str()) == 0);
	Check(std::filesystem::remove_all(root) == 2);

	char text[5] = "----";
	Check(Runtime_PrintStringN(text, 3, "%s", "abcd") == -1);
	Check(std::strcmp(text, "abc-") == 0);
	return 0;
}

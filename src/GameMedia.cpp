#include "GameMedia.h"
#include "MasterPropertyManager.h"
#include "XFileAccess.h"

namespace NRemaster::GameMedia
{
	namespace
	{
		void DestroyArchive(void* archive)
		{
			NXBasics::Archive_Destroy(archive);
			NXBasics::Runtime_Free(archive);
		}

		bool Mount(const char* path)
		{
			if (!path || !*path || !NXBasics::CFile::FileSystem_Tool_FileExists(path, false))
				return false;

			auto* storage = NXBasics::Runtime_AllocateWithNewHandler(sizeof(NXBasics::SArchiveState));

			if (!storage)
				return false;

			auto* archive = static_cast<NXBasics::SArchiveState*>(NXBasics::Archive_Initialize(storage, path));

			if (!archive->archiveFile || NXBasics::CFile::FileSystem_FileLibrary_Add(archive) < 0)
			{
				DestroyArchive(archive);
				return false;
			}

			return true;
		}
	}

	void MountArchives(NMasterPropertyManager::CPropertyManager& properties)
	{
		// Lookup uses registration order. Higher numbered patches take precedence.
		char name[32];
		bool configured = false;

		for (int index = 9; index >= 0; --index)
		{
			NXBasics::Runtime_PrintString(name, "use_data_file_%d", index);

			if (Mount(properties.Property_GetStringValuePtr(name)))
				configured = true;
		}

		if (configured)
		{

			return;
		}

		for (int index = 10; index >= 1; --index)
		{
			NXBasics::Runtime_PrintString(name, "datax\\libs\\data%04d.lib", index);
			Mount(name);
		}
	}

	void UnmountArchives()
	{
		// Temporary map libraries have already been removed by the game state.

		for (auto* archive : NXBasics::CFile::mStaticVars.fileLibraries)
		{
			if (archive && NXBasics::CFile::FileSystem_FileLibrary_Remove(archive) >= 0)
				DestroyArchive(archive);
		}
	}

#ifndef _WIN32
	bool IsPresent()
	{
		for (auto* archive : NXBasics::CFile::mStaticVars.fileLibraries)
		{
			if (archive)
				return true;
		}

		return false;
	}
#endif
}
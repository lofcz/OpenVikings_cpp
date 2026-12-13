#pragma once

namespace NMasterPropertyManager
{
	class CPropertyManager;
}

namespace NRemaster::GameMedia
{
	void MountArchives(NMasterPropertyManager::CPropertyManager& properties);
	void UnmountArchives();
	bool IsPresent();
#ifdef _WIN32
	char FindCDDrive();
#endif
}

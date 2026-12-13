#include "ApplicationStartup.h"
#include "GameProfile.h"
#include "MasterControlProgram.h"
#include "RemasterLog.h"
#include "X2DApplication.h"
#include "XFile.h"

#include <cstdio>
#include <string>

int main(int argc, char** argv)
{
	std::string commandLine;
	for (int i = 1; i < argc; ++i)
	{
		if (i > 1)
			commandLine += ' ';
		commandLine += argv[i];
	}

	NRemaster::gGameVariant = NRemaster::EGameVariant::Cultures2;
	for (const auto initialize : NApplicationStartup::gApplicationInitializers)
		if (initialize)
			initialize();

	NRemaster::Logging::Initialize(commandLine.data());
	int result = 0;
	{
		NMasterControlProgram::CMasterControlProgram game(commandLine.data());
		if (game.IsReady() && NXBasics::CFile::mStaticVars.fileLibraries[0] && game.System_ProgramState_StartUpSystem())
		{
			while (NXSys2DApp::CApplication::sTheObjectPtr->DoMessages() && !game.System_Update())
			{
			}
			game.System_ProgramState_EndCurrent();
		}
		else
		{
			std::fprintf(stderr, "OpenVikings startup failed. Run from the Cultures 2 directory containing DataX.\n");
			result = 1;
		}
	}
	NRemaster::Logging::Shutdown();
	return result;
}

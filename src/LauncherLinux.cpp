#include "GameApplication.h"
#include "X2DApplication.h"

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

	NRemaster::InitializeGame(NRemaster::EGameVariant::Cultures2);
	NXSys2DApp::SApplicationControl control;
	control.commandLine = commandLine.data();
	if (NRemaster::RunGame(control))
		return 0;

	std::fprintf(stderr, "OpenVikings startup failed. Check the DataX directory and selected language.\n");
	return 1;
}

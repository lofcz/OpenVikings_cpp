#include "XCrtFileAccess.h"
#include "XDiagnostics.h"
#include "XSystemManager.h"

#include <cstdarg>
#include <cstring>
#ifdef _WIN32
#include "RemasterCrashDumps.h"
#include <Windows.h>
#endif

namespace NXBasics
{
	// Original function: FUN_00406935
	void __cdecl ReportFatalError(const char* format, ...)
	{
		char buffer[500];

		va_list arguments;
		va_start(arguments, format);

		Runtime_FormatString(buffer, 499, format, arguments);

		va_end(arguments);

		using FatalErrorCallback = void(__cdecl*)(const char*);

		FatalErrorCallback callback;
		std::memcpy(&callback, &CXBSystemManager::sFatalErrorFunctionPtr, sizeof(callback));

		buffer[499] = '\0';
#ifdef _WIN32
		NRemaster::CrashDumps::WriteFatalError(buffer);
#endif

		if (callback != nullptr)
		{
			callback(buffer);

			return;
		}

#ifdef _WIN32
		OutputDebugStringA("\n\nNXBasics: FATAL ERROR:\n\n");
		OutputDebugStringA(buffer);
		OutputDebugStringA("\n\n\n");
#else
		std::fprintf(stderr, "NXBasics: FATAL ERROR: %s\n", buffer);
#endif

		Runtime_Abort();
	}

	// Original function: FUN_00406995
	void __cdecl ReportWarning(const char* format, ...)
	{
		char buffer[500];

		va_list arguments;
		va_start(arguments, format);

		Runtime_FormatString(buffer, 499, format, arguments);

		va_end(arguments);

		using WarningCallback = void(__cdecl*)(const char*);

		WarningCallback callback;
		std::memcpy(&callback, &NXBasics::CXBSystemManager::sWarningErrorFunctionPtr, sizeof(callback));

		buffer[499] = '\0';

		if (callback != nullptr)
		{
			callback(buffer);

			return;
		}

#ifdef _WIN32
		OutputDebugStringA("\n\nNXBasics: WARNING:\n\n");
		OutputDebugStringA(buffer);
		OutputDebugStringA("\n\n\n");
#else
		std::fprintf(stderr, "NXBasics: WARNING: %s\n", buffer);
#endif
	}
}

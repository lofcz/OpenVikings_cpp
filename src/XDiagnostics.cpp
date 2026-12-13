#include "RemasterLog.h"
#include "XCrtFileAccess.h"
#include "XDiagnostics.h"
#include "XSystemManager.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#ifdef _WIN32
#include "RemasterCrashDumps.h"
#endif

namespace NXBasics
{
	namespace
	{
		using DiagnosticCallback = void(__cdecl*)(const char*);

		void ReportFallback(const char* label, const char* message)
		{
			char line[544]{};
			std::snprintf(line, sizeof(line), "NXBasics: %s: %s\n", label, message);
			NRemaster::Logging::ReportError(line);
		}
	}

	// Original function: FUN_00406935
	void __cdecl ReportFatalError(const char* format, ...)
	{
		char buffer[500]{};

		va_list arguments;
		va_start(arguments, format);
		Runtime_FormatString(buffer, 499, format, arguments);
		va_end(arguments);

		DiagnosticCallback callback;
		std::memcpy(&callback, &CXBSystemManager::sFatalErrorFunctionPtr, sizeof(callback));

#ifdef _WIN32
		NRemaster::CrashDumps::WriteFatalError(buffer);
#endif

		if (callback != nullptr)
		{
			callback(buffer);

			return;
		}

		ReportFallback("FATAL ERROR", buffer);

		Runtime_Abort();
	}

	// Original function: FUN_00406995
	void __cdecl ReportWarning(const char* format, ...)
	{
		char buffer[500]{};

		va_list arguments;
		va_start(arguments, format);
		Runtime_FormatString(buffer, 499, format, arguments);
		va_end(arguments);

		DiagnosticCallback callback;
		std::memcpy(&callback, &CXBSystemManager::sWarningErrorFunctionPtr, sizeof(callback));

		if (callback != nullptr)
		{
			callback(buffer);

			return;
		}

		ReportFallback("WARNING", buffer);
	}
}

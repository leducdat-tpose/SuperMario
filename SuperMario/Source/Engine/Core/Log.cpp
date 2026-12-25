#include "Log.h"

#include <windows.h>
#include <cstdarg>
#include <cstdio>

static FLog::FSink GSink = nullptr;
static ELogVerbosity GMaxVerbosity = ELogVerbosity::Display;

static const char* VerbosityName(ELogVerbosity Verbosity)
{
	switch (Verbosity)
	{
	case ELogVerbosity::Error: return "Error";
	case ELogVerbosity::Warning: return "Warning";
	case ELogVerbosity::Display: return "Display";
	default: return "Verbose";
	}
}

void FLog::Write(const char* Category, ELogVerbosity Verbosity, const char* Format, ...)
{
	if ((int)Verbosity > (int)GMaxVerbosity) return;

	char Message[1024];
	va_list Args;
	va_start(Args, Format);
	vsnprintf(Message, sizeof(Message), Format, Args);
	va_end(Args);

	char Line[1200];
	snprintf(Line, sizeof(Line), "[%s] %s: %s", Category, VerbosityName(Verbosity), Message);

	OutputDebugStringA(Line);
	OutputDebugStringA("\n");
	if (GSink != nullptr) GSink(Line);
}

void FLog::SetSink(FSink Sink) { GSink = Sink; }
void FLog::SetMaxVerbosity(ELogVerbosity Verbosity) { GMaxVerbosity = Verbosity; }

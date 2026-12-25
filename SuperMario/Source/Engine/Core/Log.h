#pragma once

/*
	Logging (Unreal style):  LOG(LogWorld, Warning, "Spawned %s at %.1f,%.1f", Name, X, Y);

	Categories are plain identifiers, verbosities are Error, Warning, Display, Verbose.
	Output goes to the debugger (OutputDebugString) and, in scripted runs, to the automation log
	through the sink set with FLog::SetSink.
*/

enum class ELogVerbosity
{
	Error,
	Warning,
	Display,
	Verbose
};

class FLog
{
public:
	using FSink = void (*)(const char* Line);

	static void Write(const char* Category, ELogVerbosity Verbosity, const char* Format, ...);
	static void SetSink(FSink Sink);
	// Messages above this verbosity are dropped (default: Display).
	static void SetMaxVerbosity(ELogVerbosity Verbosity);
};

#define LOG(Category, Verbosity, Format, ...) \
	FLog::Write(#Category, ELogVerbosity::Verbosity, Format, ##__VA_ARGS__)

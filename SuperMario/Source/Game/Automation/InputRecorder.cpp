#include "InputRecorder.h"
#include "InputKeys.h"

#include <fstream>
#include <sstream>

static const char* ReplayHeader = "# SuperMario input replay v1";

FInputRecorder* FInputRecorder::Get()
{
	static FInputRecorder Instance;
	return &Instance;
}

bool FInputRecorder::Open(const std::wstring& Path)
{
	Close();
	if (_wfopen_s(&File, Path.c_str(), L"w") != 0)
	{
		File = nullptr;
		return false;
	}
	fprintf(File, "%s: <frame> <dt> D:<down keys> E:<+key/-key events> [A:<actions>]\n", ReplayHeader);
	Frame = 0;
	return true;
}

void FInputRecorder::Close()
{
	if (File != nullptr)
	{
		fclose(File);
		File = nullptr;
	}
}

void FInputRecorder::BeginFrame(DWORD Dt)
{
	if (File == nullptr) return;
	Frame++;
	FrameDt = Dt;
	DownKeys.clear();
	Events.clear();
	Actions.clear();
	bNoInput = false;
}

void FInputRecorder::AddAction(const std::string& Name, const std::vector<std::string>& Args)
{
	if (File == nullptr) return;
	if (!Actions.empty()) Actions += ";";
	Actions += Name;
	for (const std::string& Arg : Args) Actions += "|" + Arg;
}

void FInputRecorder::SetKeyStates(const BYTE* States)
{
	if (File == nullptr) return;
	DownKeys.clear();
	for (int Key = 0; Key < FInputKeys::Count; Key++)
	{
		if (States[Key] & 0x80) DownKeys.push_back(Key);
	}
}

void FInputRecorder::AddEvent(int KeyCode, bool bDown)
{
	if (File == nullptr) return;
	Events.push_back({ KeyCode, bDown });
}

void FInputRecorder::EndFrame()
{
	if (File == nullptr) return;
	fprintf(File, "%d %lu D:", Frame, (unsigned long)FrameDt);
	if (bNoInput) fprintf(File, "!");
	else for (size_t i = 0; i < DownKeys.size(); i++) fprintf(File, i == 0 ? "%d" : ",%d", DownKeys[i]);
	fprintf(File, " E:");
	for (size_t i = 0; i < Events.size(); i++)
		fprintf(File, i == 0 ? "%c%d" : ",%c%d", Events[i].second ? '+' : '-', Events[i].first);
	if (!Actions.empty()) fprintf(File, " A:%s", Actions.c_str());
	fprintf(File, "\n");
}

// Splits "1,2,3" (after the "X:" prefix) into tokens.
static std::vector<std::string> SplitList(const std::string& Field)
{
	std::vector<std::string> Result;
	size_t Colon = Field.find(':');
	std::string Body = Colon == std::string::npos ? std::string() : Field.substr(Colon + 1);
	std::stringstream Stream(Body);
	std::string Item;
	while (std::getline(Stream, Item, ','))
	{
		if (!Item.empty()) Result.push_back(Item);
	}
	return Result;
}

bool LoadReplayFile(const std::wstring& Path, std::vector<FReplayFrame>& OutFrames, std::string& OutError)
{
	std::ifstream In(Path);
	if (!In.is_open())
	{
		OutError = "cannot open the file";
		return false;
	}

	OutFrames.clear();
	std::string Line;
	if (!std::getline(In, Line) || Line.rfind(ReplayHeader, 0) != 0)
	{
		OutError = "missing or unknown header (expected v1)";
		return false;
	}
	int LineNumber = 1;
	while (std::getline(In, Line))
	{
		LineNumber++;
		if (Line.empty() || Line[0] == '#') continue;
		std::istringstream Stream(Line);
		int FrameNumber = 0;
		FReplayFrame Frame;
		std::string Down, Events, Actions;
		Stream >> FrameNumber >> Frame.Dt >> Down >> Events >> Actions;
		// A missing or repeated line would silently shift every later frame, so be strict.
		if (FrameNumber != (int)OutFrames.size() + 1 || Frame.Dt == 0 || Frame.Dt > 32
			|| Down.rfind("D:", 0) != 0 || Events.rfind("E:", 0) != 0)
		{
			OutError = "invalid line " + std::to_string(LineNumber) + ": " + Line;
			return false;
		}
		Frame.bNoInput = (Down == "D:!");
		if (Frame.bNoInput && Events != "E:")
		{
			OutError = "line " + std::to_string(LineNumber) + " has events on a frame without input";
			return false;
		}
		if (Frame.bNoInput) Down = "D:";
		if (Actions.rfind("A:", 0) == 0)
		{
			std::stringstream ActionStream(Actions.substr(2));
			std::string Action;
			while (std::getline(ActionStream, Action, ';'))
			{
				std::vector<std::string> Parts;
				std::stringstream PartStream(Action);
				std::string Part;
				while (std::getline(PartStream, Part, '|')) Parts.push_back(Part);
				if (!Parts.empty()) Frame.Actions.push_back(Parts);
			}
		}
		for (const std::string& Key : SplitList(Down)) Frame.DownKeys.push_back(atoi(Key.c_str()));
		for (const std::string& Event : SplitList(Events))
		{
			int Key = Event.size() >= 2 ? atoi(Event.c_str() + 1) : -1;
			if ((Event[0] != '+' && Event[0] != '-') || Key <= 0 || Key >= FInputKeys::Count)
			{
				OutError = "invalid event '" + Event + "' on line " + std::to_string(LineNumber);
				return false;
			}
			Frame.Events.push_back({ Key, Event[0] == '+' });
		}
		OutFrames.push_back(Frame);
	}
	return true;
}

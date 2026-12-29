#include "AudioSystem.h"

#include <windows.h>
#include <xaudio2.h>
#include <cstdio>
#include <cstring>

#include "Log.h"

#pragma comment(lib, "xaudio2.lib")


namespace
{
	const int VoicesPerSound = 2;

	// The format and sample data of a PCM WAV file; false if it is not one.
	bool ReadWav(const std::wstring& Path, WAVEFORMATEX& OutFormat, std::vector<BYTE>& OutData)
	{
		FILE* File = nullptr;
		if (_wfopen_s(&File, Path.c_str(), L"rb") != 0 || File == nullptr) return false;
		std::vector<BYTE> Bytes;
		BYTE Buffer[4096];
		size_t Read;
		while ((Read = fread(Buffer, 1, sizeof(Buffer), File)) > 0) Bytes.insert(Bytes.end(), Buffer, Buffer + Read);
		fclose(File);
		if (Bytes.size() < 12 || memcmp(&Bytes[0], "RIFF", 4) != 0 || memcmp(&Bytes[8], "WAVE", 4) != 0) return false;
		bool bHasFormat = false, bHasData = false;
		size_t Pos = 12;
		while (Pos + 8 <= Bytes.size())
		{
			DWORD Size;
			memcpy(&Size, &Bytes[Pos + 4], 4);
			size_t Body = Pos + 8;
			if (Body + Size > Bytes.size()) return false;
			if (memcmp(&Bytes[Pos], "fmt ", 4) == 0 && Size >= 16)
			{
				OutFormat = {};
				memcpy(&OutFormat, &Bytes[Body], 16);	// the PCMWAVEFORMAT part
				bHasFormat = OutFormat.wFormatTag == WAVE_FORMAT_PCM;
			}
			else if (memcmp(&Bytes[Pos], "data", 4) == 0)
			{
				OutData.assign(Bytes.begin() + Body, Bytes.begin() + Body + Size);
				bHasData = true;
			}
			Pos = Body + Size + (Size & 1);	// chunks are word aligned
		}
		return bHasFormat && bHasData && !OutData.empty();
	}
}

struct FAudioSystem::FSound
{
	WAVEFORMATEX Format = {};
	std::vector<BYTE> Data;
	std::vector<IXAudio2SourceVoice*> Voices;
	size_t NextVoice = 0;
};

FAudioSystem& FAudioSystem::Get()
{
	static FAudioSystem Instance;
	return Instance;
}

FAudioSystem::~FAudioSystem() { Shutdown(); }

bool FAudioSystem::Init(const std::wstring& InSoundFolder)
{
	if (Engine != nullptr) return true;
	SoundFolder = InSoundFolder;
	HRESULT Hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	bComInitialized = SUCCEEDED(Hr);
	if (FAILED(XAudio2Create(&Engine, 0, XAUDIO2_DEFAULT_PROCESSOR)))
	{
		Engine = nullptr;
		LOG(LogAudio, Warning, "XAudio2 could not start: no sound");
		return false;
	}
	if (FAILED(Engine->CreateMasteringVoice(&MasterVoice)))
	{
		Engine->Release();
		Engine = nullptr;
		LOG(LogAudio, Warning, "no audio device: no sound");
		return false;
	}
	LOG(LogAudio, Display, "XAudio2 started");
	// Every sound now, so the first jump or coin does not read a file during the game step.
	WIN32_FIND_DATAW Found;
	HANDLE Search = FindFirstFileW((SoundFolder + L"/*.wav").c_str(), &Found);
	if (Search != INVALID_HANDLE_VALUE)
	{
		do
		{
			std::wstring File = Found.cFileName;
			std::string Name;	// ASCII names, without ".wav"
			for (size_t i = 0; i + 4 < File.size(); i++) Name += (char)File[i];
			FindOrLoad(Name);
		} while (FindNextFileW(Search, &Found));
		FindClose(Search);
	}
	return true;
}

void FAudioSystem::Shutdown()
{
	for (auto& Entry : Sounds)
	{
		if (!Entry.second) continue;
		for (IXAudio2SourceVoice* Voice : Entry.second->Voices) Voice->DestroyVoice();
	}
	Sounds.clear();
	if (MasterVoice != nullptr) { MasterVoice->DestroyVoice(); MasterVoice = nullptr; }
	if (Engine != nullptr) { Engine->Release(); Engine = nullptr; }
	if (bComInitialized) { CoUninitialize(); bComInitialized = false; }
}

FAudioSystem::FSound* FAudioSystem::FindOrLoad(const std::string& Name)
{
	auto Found = Sounds.find(Name);
	if (Found != Sounds.end()) return Found->second.get();
	std::unique_ptr<FSound> Sound = std::make_unique<FSound>();
	std::wstring Path = SoundFolder + L"/" + std::wstring(Name.begin(), Name.end()) + L".wav";
	if (!ReadWav(Path, Sound->Format, Sound->Data))
	{
		LOG(LogAudio, Warning, "sound %s: %ls is missing or not a PCM WAV file", Name.c_str(), Path.c_str());
		Sound.reset();
	}
	else
	{
		for (int i = 0; i < VoicesPerSound; i++)
		{
			IXAudio2SourceVoice* Voice = nullptr;
			if (SUCCEEDED(Engine->CreateSourceVoice(&Voice, &Sound->Format))) Sound->Voices.push_back(Voice);
		}
		if (Sound->Voices.empty()) Sound.reset();
		else LOG(LogAudio, Display, "sound %s: %u Hz, %u channel(s), %u bytes", Name.c_str(), (unsigned)Sound->Format.nSamplesPerSec, (unsigned)Sound->Format.nChannels, (unsigned)Sound->Data.size());
	}
	FSound* Result = Sound.get();
	Sounds[Name] = std::move(Sound);	// also a failure, so it is reported once
	return Result;
}

void FAudioSystem::Play(const std::string& Name)
{
	if (Engine == nullptr) return;
	FSound* Sound = FindOrLoad(Name);
	if (Sound == nullptr) return;
	// A free voice, else the next one in turn (restarted).
	IXAudio2SourceVoice* Voice = nullptr;
	for (IXAudio2SourceVoice* Candidate : Sound->Voices)
	{
		XAUDIO2_VOICE_STATE State;
		Candidate->GetState(&State, XAUDIO2_VOICE_NOSAMPLESPLAYED);
		if (State.BuffersQueued == 0) { Voice = Candidate; break; }
	}
	if (Voice == nullptr)
	{
		Voice = Sound->Voices[Sound->NextVoice];
		Sound->NextVoice = (Sound->NextVoice + 1) % Sound->Voices.size();
		Voice->Stop();
		Voice->FlushSourceBuffers();
	}
	XAUDIO2_BUFFER Buffer = {};
	Buffer.AudioBytes = (UINT32)Sound->Data.size();
	Buffer.pAudioData = Sound->Data.data();
	Buffer.Flags = XAUDIO2_END_OF_STREAM;
	if (SUCCEEDED(Voice->SubmitSourceBuffer(&Buffer))) Voice->Start();
}

void FAudioSystem::SetVolume(float Volume)
{
	if (MasterVoice != nullptr) MasterVoice->SetVolume(Volume < 0 ? 0 : (Volume > 1 ? 1 : Volume));
}

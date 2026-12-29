#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

struct IXAudio2;
struct IXAudio2MasteringVoice;
struct IXAudio2SourceVoice;

/*
	FAudioSystem - sound effects through XAudio2. Sounds are PCM WAV files named by their file
	name, all loaded by Init from the sound folder (Content/Audio; a name not there is tried once
	on first use). Each sound has a few voices,
	so it can overlap itself; when all are busy the oldest restarts.

	Off (every call does nothing) until Init succeeds, and Init is not called for automation runs
	or with --mute: sound never changes the game, and test runs stay silent.
*/
class FAudioSystem
{
public:
	static FAudioSystem& Get();

	// False if XAudio2 cannot start (no audio device): the game runs without sound.
	bool Init(const std::wstring& InSoundFolder);
	void Shutdown();
	bool IsEnabled() const { return Engine != nullptr; }

	void Play(const std::string& Name);
	// 0 (silent) to 1.
	void SetVolume(float Volume);

private:
	FAudioSystem() = default;
	~FAudioSystem();

	struct FSound;
	FSound* FindOrLoad(const std::string& Name);

	IXAudio2* Engine = nullptr;
	IXAudio2MasteringVoice* MasterVoice = nullptr;
	std::wstring SoundFolder;
	std::map<std::string, std::unique_ptr<FSound>> Sounds;	// a null entry: the file could not be loaded
	bool bComInitialized = false;
};

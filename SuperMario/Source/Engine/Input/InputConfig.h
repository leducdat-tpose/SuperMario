#pragma once

#include <string>
#include <vector>

class FInputMap;

/*
	FInputConfig - key bindings read from an ini file (Content/Config/Input.ini), applied over the
	game's default FInputMap:

		[ActionMappings]
		Jump=SPACE, S       ; the keys for Jump become SPACE and S
		Debug.Die=          ; no key for Debug.Die

	An action named in the file loses its default keys; actions not named keep theirs. Comments
	start with ; or #. Unknown keys, unknown actions and other sections are reported and skipped (a
	line whose keys are all unknown changes nothing).
*/
class FInputConfig
{
public:
	static FInputConfig& Get();

	// Reads Path (replacing what was read before); false if the file cannot be opened.
	bool LoadFile(const std::wstring& Path);
	// Same, from text (also for tests). Problems are added to Errors, one per line.
	void LoadText(const std::string& Text);
	void Reset() { Bindings.clear(); Errors.clear(); }

	// The bindings over Map; bindings for actions Map does not have are reported and skipped.
	void ApplyTo(FInputMap& Map, std::vector<std::string>* OutErrors = nullptr) const;

	bool IsEmpty() const { return Bindings.empty(); }
	const std::vector<std::string>& GetErrors() const { return Errors; }

private:
	struct FBinding
	{
		std::string Action;
		std::vector<int> Keys;
	};
	std::vector<FBinding> Bindings;
	std::vector<std::string> Errors;
};

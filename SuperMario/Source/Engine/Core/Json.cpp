#include "Json.h"

#include <cstdlib>
#include <fstream>
#include <sstream>

class FJsonParser
{
public:
	explicit FJsonParser(const std::string& InText) : Text(InText) {}

	bool ParseValue(FJsonValue& Out)
	{
		SkipSpace();
		if (Pos >= Text.size()) return Fail("unexpected end");
		char C = Text[Pos];
		if (C == '{') return ParseObject(Out);
		if (C == '[') return ParseArray(Out);
		if (C == '"') { Out.Type = FJsonValue::EType::String; return ParseString(Out.String); }
		if (Text.compare(Pos, 4, "true") == 0) { Pos += 4; Out.Type = FJsonValue::EType::Bool; Out.bBool = true; return true; }
		if (Text.compare(Pos, 5, "false") == 0) { Pos += 5; Out.Type = FJsonValue::EType::Bool; Out.bBool = false; return true; }
		if (Text.compare(Pos, 4, "null") == 0) { Pos += 4; Out.Type = FJsonValue::EType::Null; return true; }
		if (C == '-' || (C >= '0' && C <= '9'))
		{
			const char* Start = Text.c_str() + Pos;
			char* End = nullptr;
			Out.Number = strtod(Start, &End);
			if (End == Start) return Fail("bad number");
			Pos += End - Start;
			Out.Type = FJsonValue::EType::Number;
			return true;
		}
		return Fail("unexpected character");
	}

	bool AtEnd() { SkipSpace(); return Pos == Text.size(); }
	std::string Error;

private:
	bool Fail(const char* What)
	{
		std::ostringstream S;
		S << What << " at byte " << Pos;
		Error = S.str();
		return false;
	}
	void SkipSpace() { while (Pos < Text.size() && (Text[Pos] == ' ' || Text[Pos] == '\t' || Text[Pos] == '\n' || Text[Pos] == '\r')) Pos++; }

	bool ParseString(std::string& Out)
	{
		Pos++;	// opening quote
		while (Pos < Text.size() && Text[Pos] != '"')
		{
			char C = Text[Pos++];
			if (C == '\\')
			{
				if (Pos >= Text.size()) return Fail("bad escape");
				char E = Text[Pos++];
				switch (E)
				{
				case 'n': Out += '\n'; break;
				case 't': Out += '\t'; break;
				case 'r': Out += '\r'; break;
				case 'b': Out += '\b'; break;
				case 'f': Out += '\f'; break;
				case 'u':
				{
					if (Pos + 4 > Text.size()) return Fail("bad \\u escape");
					unsigned Code = (unsigned)strtoul(Text.substr(Pos, 4).c_str(), nullptr, 16);
					Pos += 4;
					Out += Code < 0x80 ? (char)Code : '?';	// content files are ASCII
					break;
				}
				default: Out += E; break;	// \" \\ \/
				}
			}
			else Out += C;
		}
		if (Pos >= Text.size()) return Fail("unterminated string");
		Pos++;	// closing quote
		return true;
	}

	bool ParseArray(FJsonValue& Out)
	{
		Out.Type = FJsonValue::EType::Array;
		Pos++;
		SkipSpace();
		if (Pos < Text.size() && Text[Pos] == ']') { Pos++; return true; }
		while (true)
		{
			Out.Array.emplace_back();
			if (!ParseValue(Out.Array.back())) return false;
			SkipSpace();
			if (Pos < Text.size() && Text[Pos] == ',') { Pos++; continue; }
			if (Pos < Text.size() && Text[Pos] == ']') { Pos++; return true; }
			return Fail("expected , or ]");
		}
	}

	bool ParseObject(FJsonValue& Out)
	{
		Out.Type = FJsonValue::EType::Object;
		Pos++;
		SkipSpace();
		if (Pos < Text.size() && Text[Pos] == '}') { Pos++; return true; }
		while (true)
		{
			SkipSpace();
			if (Pos >= Text.size() || Text[Pos] != '"') return Fail("expected key");
			std::string Key;
			if (!ParseString(Key)) return false;
			SkipSpace();
			if (Pos >= Text.size() || Text[Pos] != ':') return Fail("expected :");
			Pos++;
			if (!ParseValue(Out.Object[Key])) return false;
			SkipSpace();
			if (Pos < Text.size() && Text[Pos] == ',') { Pos++; continue; }
			if (Pos < Text.size() && Text[Pos] == '}') { Pos++; return true; }
			return Fail("expected , or }");
		}
	}

	const std::string& Text;
	size_t Pos = 0;
};

bool FJsonValue::Parse(const std::string& Text, FJsonValue& Out, std::string& OutError)
{
	Out = FJsonValue();
	FJsonParser Parser(Text);
	if (!Parser.ParseValue(Out) || !Parser.AtEnd())
	{
		OutError = Parser.Error.empty() ? "trailing characters" : Parser.Error;
		return false;
	}
	return true;
}

bool FJsonValue::ParseFile(const std::wstring& Path, FJsonValue& Out, std::string& OutError)
{
	std::ifstream File(Path, std::ios::binary);
	if (!File) { OutError = "cannot open file"; return false; }
	std::stringstream Buffer;
	Buffer << File.rdbuf();
	return Parse(Buffer.str(), Out, OutError);
}

const FJsonValue& FJsonValue::operator[](const std::string& Key) const
{
	static const FJsonValue Null;
	if (Type != EType::Object) return Null;
	auto It = Object.find(Key);
	return It != Object.end() ? It->second : Null;
}

#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

/*
	FJsonValue - a small JSON reader for the content files (flipbooks, sprite sheets). Numbers are
	doubles; objects keep their keys sorted (std::map). Parse returns false with an error message
	(byte offset) on malformed input.
*/
class FJsonValue
{
public:
	enum class EType { Null, Bool, Number, String, Array, Object };

	static bool Parse(const std::string& Text, FJsonValue& Out, std::string& OutError);
	static bool ParseFile(const std::wstring& Path, FJsonValue& Out, std::string& OutError);

	EType GetType() const { return Type; }
	bool IsObject() const { return Type == EType::Object; }
	bool IsArray() const { return Type == EType::Array; }
	double AsNumber(double Default = 0) const { return Type == EType::Number ? Number : Default; }
	int AsInt(int Default = 0) const { return Type == EType::Number ? (int)Number : Default; }
	const std::string& AsString() const { return String; }
	const std::vector<FJsonValue>& AsArray() const { return Array; }
	// The member Key of an object, or a null value.
	const FJsonValue& operator[](const std::string& Key) const;
	bool Has(const std::string& Key) const { return Type == EType::Object && Object.count(Key) != 0; }
	const std::map<std::string, FJsonValue>& AsObject() const { return Object; }

private:
	friend class FJsonParser;
	EType Type = EType::Null;
	bool bBool = false;
	double Number = 0;
	std::string String;
	std::vector<FJsonValue> Array;
	std::map<std::string, FJsonValue> Object;
};

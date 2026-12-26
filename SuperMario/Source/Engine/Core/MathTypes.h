#pragma once

#include <cmath>

/*
	2D math value types (Unreal style: F prefix, value semantics, PascalCase members).
	Coordinates follow the game: x grows to the right, y grows downwards.
*/

struct FVector2D
{
	float X = 0.0f;
	float Y = 0.0f;

	constexpr FVector2D() = default;
	constexpr FVector2D(float InX, float InY) : X(InX), Y(InY) {}

	static constexpr FVector2D Zero() { return FVector2D(0.0f, 0.0f); }

	constexpr FVector2D operator+(const FVector2D& Other) const { return FVector2D(X + Other.X, Y + Other.Y); }
	constexpr FVector2D operator-(const FVector2D& Other) const { return FVector2D(X - Other.X, Y - Other.Y); }
	constexpr FVector2D operator*(float Scale) const { return FVector2D(X * Scale, Y * Scale); }
	FVector2D& operator+=(const FVector2D& Other) { X += Other.X; Y += Other.Y; return *this; }
	FVector2D& operator-=(const FVector2D& Other) { X -= Other.X; Y -= Other.Y; return *this; }
	constexpr bool operator==(const FVector2D& Other) const { return X == Other.X && Y == Other.Y; }
	constexpr bool operator!=(const FVector2D& Other) const { return !(*this == Other); }

	float Size() const { return std::sqrt(X * X + Y * Y); }
	constexpr float SizeSquared() const { return X * X + Y * Y; }
};

/*
	Axis-aligned box. Min is the top-left corner, Max the bottom-right (Max >= Min when valid).
*/
struct FBox2D
{
	FVector2D Min;
	FVector2D Max;

	constexpr FBox2D() = default;
	constexpr FBox2D(const FVector2D& InMin, const FVector2D& InMax) : Min(InMin), Max(InMax) {}

	// Box of the given size centred on Center (the game's objects are positioned by their centre).
	// Max is Min + Size (not Center + Size / 2), the rounding of the legacy GetBoundingBox
	// (l = x - w / 2; r = l + w), so a migrated object's box is bit-identical to its legacy box.
	static constexpr FBox2D FromCenter(const FVector2D& Center, const FVector2D& Size)
	{
		return FBox2D(FVector2D(Center.X - Size.X * 0.5f, Center.Y - Size.Y * 0.5f),
			FVector2D((Center.X - Size.X * 0.5f) + Size.X, (Center.Y - Size.Y * 0.5f) + Size.Y));
	}

	constexpr bool IsValid() const { return Max.X >= Min.X && Max.Y >= Min.Y; }
	constexpr FVector2D GetSize() const { return Max - Min; }
	constexpr FVector2D GetCenter() const { return FVector2D((Min.X + Max.X) * 0.5f, (Min.Y + Max.Y) * 0.5f); }

	// Strict overlap: boxes that only touch along an edge do not intersect.
	constexpr bool Intersects(const FBox2D& Other) const
	{
		return Min.X < Other.Max.X && Max.X > Other.Min.X && Min.Y < Other.Max.Y && Max.Y > Other.Min.Y;
	}

	constexpr bool Contains(const FVector2D& Point) const
	{
		return Point.X >= Min.X && Point.X <= Max.X && Point.Y >= Min.Y && Point.Y <= Max.Y;
	}

	constexpr FBox2D Translated(const FVector2D& Offset) const { return FBox2D(Min + Offset, Max + Offset); }
};

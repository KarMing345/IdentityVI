#include "Online/IVRoomCode.h"

#include "Algo/AnyOf.h"

namespace
{
	const FString NearbyAlphabet(TEXT("0123456789ABCDEFGHJKMNPQRSTVWXYZ"));

	struct FRange
	{
		uint32 Start;
		uint32 Count;
		bool bVpn;
	};
	// 顺序和大小决定了房间号的内容，改了就和旧版本不通
	const FRange Ranges[] = {
		{ 0xC0A80000u, 1u << 16, false },	// 192.168.x.x
		{ 0xAC100000u, 1u << 20, false },	// 172.16-31.x.x
		{ 0x0A000000u, 1u << 24, false },	// 10.x.x.x
		{ 0x1A000000u, 1u << 24, true },	// 26.x.x.x Radmin VPN
		{ 0x19000000u, 1u << 24, true },	// 25.x.x.x Hamachi
		{ 0x64400000u, 1u << 22, true },	// 100.64-127.x.x Tailscale
	};

	constexpr int32 ShortLength = 6;
	constexpr int32 LongLength = 8;
	constexpr uint64 ScrambleFactor = 0x2545F4914F6CDD1Dull;

	/** 奇数在 2^n 下的倒数。 */
	constexpr uint64 Inverse(uint64 Odd)
	{
		uint64 Result = Odd;
		for (int32 Step = 0; Step < 6; ++Step)
		{
			Result *= 2 - Odd * Result;
		}
		return Result;
	}

	/** 打散：相邻的地址看起来完全不同，打错一个字多半会落在无效的号码上。可以还原。 */
	uint64 Scramble(uint64 Value, int32 Bits, bool bUndo)
	{
		const uint64 Mask = (1ull << Bits) - 1;
		const uint64 Multiplier = bUndo ? Inverse(ScrambleFactor) : ScrambleFactor;
		for (int32 Round = 0; Round < 3; ++Round)
		{
			if (bUndo)
			{
				Value ^= Value >> (Bits / 2);
				Value = (Value * Multiplier) & Mask;
			}
			else
			{
				Value = (Value * Multiplier) & Mask;
				Value ^= Value >> (Bits / 2);
			}
		}
		return Value;
	}

	bool Parse(const FString& Address, uint32& Out)
	{
		TArray<FString> Parts;
		Address.ParseIntoArray(Parts, TEXT("."), false);
		if (Parts.Num() != 4)
		{
			return false;
		}
		Out = 0;
		for (const FString& Part : Parts)
		{
			const int32 Number = Part.IsNumeric() ? FCString::Atoi(*Part) : -1;
			if (Number < 0 || Number > 255)
			{
				return false;
			}
			Out = (Out << 8) | static_cast<uint32>(Number);
		}
		return true;
	}
}

namespace IVRoomCode
{
	FString Encode(const FString& Address, int32 Port)
	{
		uint32 Ip = 0;
		const int32 PortIndex = Port - BasePort;
		if (!Parse(Address, Ip) || PortIndex < 0 || PortIndex >= PortCount)
		{
			return FString();
		}
		int32 Length = LongLength;
		uint64 Value = Ip;
		uint32 Before = 0;
		for (const FRange& Range : Ranges)
		{
			if (Ip >= Range.Start && Ip - Range.Start < Range.Count)
			{
				Length = ShortLength;
				Value = Before + (Ip - Range.Start);
				break;
			}
			Before += Range.Count;
		}
		Value = Scramble(Value * PortCount + PortIndex, Length * 5, false);
		FString Code;
		for (int32 Index = 0; Index < Length; ++Index)
		{
			Code.InsertAt(0, NearbyAlphabet[static_cast<int32>(Value & 31)]);
			Value >>= 5;
		}
		return Code;
	}

	FString Decode(const FString& Code)
	{
		uint64 Value = 0;
		int32 Length = 0;
		for (TCHAR Char : Code.ToUpper())
		{
			if (Char == TEXT('-') || FChar::IsWhitespace(Char))
			{
				continue;
			}
			Char = Char == TEXT('O') ? TEXT('0') : Char == TEXT('I') || Char == TEXT('L') ? TEXT('1') : Char;
			int32 Digit = INDEX_NONE;
			if (++Length > LongLength || !NearbyAlphabet.FindChar(Char, Digit))
			{
				return FString();
			}
			Value = (Value << 5) | static_cast<uint64>(Digit);
		}
		if (Length != ShortLength && Length != LongLength)
		{
			return FString();
		}
		Value = Scramble(Value, Length * 5, true);
		const int32 Port = BasePort + static_cast<int32>(Value % PortCount);
		Value /= PortCount;
		uint32 Ip = 0;
		bool bFound = false;
		if (Length == LongLength)
		{
			Ip = static_cast<uint32>(Value);
			bFound = Value <= MAX_uint32;
		}
		else
		{
			for (const FRange& Range : Ranges)
			{
				if (Value < Range.Count)
				{
					Ip = Range.Start + static_cast<uint32>(Value);
					bFound = true;
					break;
				}
				Value -= Range.Count;
			}
		}
		return bFound ? FString::Printf(TEXT("%u.%u.%u.%u:%d"), Ip >> 24, (Ip >> 16) & 255, (Ip >> 8) & 255, Ip & 255, Port) : FString();
	}

	FString Format(const FString& Code)
	{
		if (Code.Len() < ShortLength)
		{
			return Code;
		}
		return Code.Left(Code.Len() / 2) + TEXT("-") + Code.Mid(Code.Len() / 2);
	}

	bool IsVpn(const FString& Address)
	{
		uint32 Ip = 0;
		return Parse(Address, Ip) && Algo::AnyOf(Ranges, [Ip](const FRange& Range) { return Range.bVpn && Ip >= Range.Start && Ip - Range.Start < Range.Count; });
	}
}

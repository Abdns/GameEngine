#ifndef STRINGS_H
#define STRINGS_H

#include "Types.h"

internal bool32 StringsAreEqual(const char *a, const char *b)
{
    while (*a && (*a == *b))
    {
        ++a;
        ++b;
    }
    return *a == *b;
}

internal uint32 AppendString(char *dest, uint32 destSize, uint32 at, const char *src)
{
    while (*src && (at + 1) < destSize)
    {
        dest[at++] = *src++;
    }
    if (at < destSize)
    {
        dest[at] = 0;
    }

    return at;
}

internal char* UInt32ToAscii(uint32 Value, char Buffer[11])
{
    char* At = Buffer + 10;
    *At = '\0';

    do
    {
        --At;
        *At = (char)('0' + Value % 10);
        Value /= 10;
    } while (Value != 0);

    return At;
}

internal uint32 AppendUInt32(char *Dest, uint32 DestSize, uint32 At, uint32 Value)
{
    char Buffer[11];

    return AppendString(Dest, DestSize, At, UInt32ToAscii(Value, Buffer));
}

internal uint32 AppendReal32(char *Dest, uint32 DestSize, uint32 At, real32 Value)
{
    if (Value < 0.0f)
    {
        At = AppendString(Dest, DestSize, At, "-");
        Value = -Value;
    }

    uint32 Hundredths = (uint32)(Value * 100.0f + 0.5f);
    char Fraction[3] = { (char)('0' + (Hundredths / 10) % 10), (char)('0' + Hundredths % 10), 0 };

    At = AppendUInt32(Dest, DestSize, At, Hundredths / 100);
    At = AppendString(Dest, DestSize, At, ".");

    return AppendString(Dest, DestSize, At, Fraction);
}

#endif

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

#endif

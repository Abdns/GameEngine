enum
{
    End = 0,
    Atom = 256,
};

struct token
{
    int32 Kind;
    const char* Text;
    uint32 Length;
    uint32 Offset;
};

struct reader
{
    const char* Data;
    uint32 Size;
    uint32 At;
    uint32 ErrorOffset;
    const char* Error;
};

int32 SaveMaxCoordMm = 1000000000;

internal bool32 IsSpace(char C)
{
    return C == ' ' || C == '\t' || C == '\r' || C == '\n';
}

internal bool32 IsPunctuation(char C)
{
    return C == '{' || C == '}' || C == '(' || C == ')' || C == ',';
}

internal bool32 TokenError(reader* Reader, token Token, const char* Message)
{
    Reader->ErrorOffset = Token.Offset;
    Reader->Error = Message;

    return false;
}

internal bool32 TokenEquals(token Token, const char* Word)
{
    for (uint32 Index = 0; Index < Token.Length; ++Index)
    {
        if (!Word[Index] || Token.Text[Index] != Word[Index])
        {
            return false;
        }
    }

    return Word[Token.Length] == 0;
}

internal token GetToken(reader* Reader)
{
    while (Reader->At < Reader->Size && IsSpace(Reader->Data[Reader->At]))
    {
        ++Reader->At;
    }

    const uint32 StartToken = Reader->At;
    if (StartToken == Reader->Size)
    {
        return token{ End, 0, 0, StartToken };
    }

    const char FirstSimbol = Reader->Data[StartToken];
    ++Reader->At;
    if (IsPunctuation(FirstSimbol))
    {
        return token{ FirstSimbol, Reader->Data + StartToken, 1, StartToken };
    }

    while (Reader->At < Reader->Size && !IsSpace(Reader->Data[Reader->At]) && !IsPunctuation(Reader->Data[Reader->At]))
    {
        ++Reader->At;
    }

    return token{ Atom, Reader->Data + StartToken, Reader->At - StartToken, StartToken };
}

internal bool32 RequireToken(reader* Reader, int32 Kind, const char* Message = 0, const char* Word = 0)
{
    const token Token = GetToken(Reader);
    if (Token.Kind != Kind || (Word && !TokenEquals(Token, Word)))
    {
        return TokenError(Reader, Token, Message);
    }

    return true;
}

internal bool32 ReadCoord(reader* Reader, int32* Out)
{
    token Token = GetToken(Reader);

    if (Token.Kind != Atom)
    {
        return TokenError(Reader, Token, "expected a coordinate");
    }

    bool32 Negative = Token.Text[0] == '-';
    uint32 Index = Negative ? 1 : 0;

    int32 Magnitude = 0;
    for (; Index < Token.Length; ++Index)
    {
        char C = Token.Text[Index];
        if (C < '0' || C > '9')
        {
            return TokenError(Reader, Token, "expected digit");
        }

        const int32 Digit = C - '0';
        if (Magnitude > (SaveMaxCoordMm - Digit) / 10)
        {
            return TokenError(Reader, Token, "coordinate out of range");
        }
        Magnitude = 10 * Magnitude + Digit;
    }
}

internal void ParseEntity()
{

}

internal void Parse(file_data File)
{
    const char* Text = (const char*)File.Data;

    reader Reader = { Text, File.Size, 0, 0, 0 };

    bool32 isEntity = RequireToken(&Reader, Atom, "expected Entity", "Entity");
}

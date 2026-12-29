#include <stdio.h>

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

struct writer
{
    char* Data;
    uint32 Capacity;
    uint32 At;
};

int32 SaveMaxCoordMm = 1000000000;

internal bool32 IsSpace(char C)
{
    return C == ' ' || C == '\t' || C == '\r' || C == '\n';
}

internal bool32 IsPunctuation(char C)
{
    return C == '{' || C == '}' || C == '(' || C == ')' || C == ',' || C == ':';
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

internal bool32 RequireToken(reader* Reader, int32 Kind, char* Message = 0, char* Word = 0)
{
    const token Token = GetToken(Reader);
    if (Token.Kind != Kind || (Word && !TokenEquals(Token, Word)))
    {
        return TokenError(Reader, Token, Message);
    }

    return true;
}

internal bool32 WriteBytes(writer* Writer, char* Text, uint32 Count)
{
    if (Count > Writer->Capacity - Writer->At)
    {
        return false;
    }

    for (uint32 Index = 0; Index < Count; ++Index)
    {
        Writer->Data[Writer->At + Index] = Text[Index];
    }

    Writer->At += Count;

    return true;
}

internal bool32 WriteText(writer* Writer, char* Text)
{
    uint32 Length = 0;
    while (Text[Length] != '\0')
    {
        ++Length;
    }

    return WriteBytes(Writer, Text, Length);
}

internal bool32 ReadPunct(reader* Reader, char Punctual)
{
    return RequireToken(Reader, Punctual, "unexpected punctuation");
}

internal bool32 ReadWord(reader* Reader, char* Text)
{
    return RequireToken(Reader, Atom, "unexpected word", Text);
}

internal bool32 ReadValueInt(reader* Reader, int32* Integer)
{
    token Token = GetToken(Reader);

    if (Token.Kind != Atom || Token.Length == 0)
    {
        return TokenError(Reader, Token, "expected integer");
    }

    bool32 Negative = Token.Text[0] == '-';
    uint32 Index = Negative ? 1 : 0;
    if (Index == Token.Length)
    {
        return TokenError(Reader, Token, "expected digit");
    }

    uint32 Limit = Negative ? 2147483648u : 2147483647u;
    uint32 Number = 0;
    for (; Index < Token.Length; ++Index)
    {
        char C = Token.Text[Index];
        if (C < '0' || C > '9')
        {
            return TokenError(Reader, Token, "expected digit");
        }

        uint32 Digit = (uint32)(C - '0');
        if (Number > (Limit - Digit) / 10)
        {
            return TokenError(Reader, Token, "integer out of range");
        }

        Number = Number * 10 + Digit;
    }

    int64 Signed = Negative ? -(int64)Number : (int64)Number;
    *Integer = (int32)Signed;

    return true;
}

internal bool32 ReadValueReal(reader* Reader, real32* Real)
{
    token Token = GetToken(Reader);
    if (Token.Kind != Atom || Token.Length == 0)
    {
        return TokenError(Reader, Token, "expected decimal number");
    }

    bool32 Negative = Token.Text[0] == '-';
    uint32 Index = Negative ? 1 : 0;
    bool32 HasPoint = false;
    bool32 HasDigit = false;

    const real64 MaxFloat = 3.4028234663852886e38;
    real64 Number = 0.0;
    real64 Place = 0.1;

    for (; Index < Token.Length; ++Index)
    {
        char C = Token.Text[Index];
        if (C == '.' && !HasPoint)
        {
            HasPoint = true;
            continue;
        }

        if (C < '0' || C > '9')
        {
            return TokenError(Reader, Token, "invalid decimal number");
        }

        HasDigit = true;
        int32 Digit = C - '0';
        if (HasPoint)
        {
            Number += Digit * Place;
            Place *= 0.1;
        }
        else
        {
            Number = Number * 10.0 + Digit;
        }

        if (Number > MaxFloat)
        {
            return TokenError(Reader, Token, "float out of range");
        }
    }

    if (!HasDigit)
    {
        return TokenError(Reader, Token, "expected digit");
    }

    *Real = (real32)(Negative ? -Number : Number);

    return true;
}

internal bool32 ReadEntityType(reader* Reader, entity_type* Type)
{
    token Token = GetToken(Reader);
    if (Token.Kind != Atom)
    {
        return TokenError(Reader, Token, "expected entity type");
    }

    for (uint32 Index = 0; Index < ArrayCount(EntityTypeNames); ++Index)
    {
        if (TokenEquals(Token, EntityTypeNames[Index]))
        {
            *Type = (entity_type)Index;
            return true;
        }
    }

    return TokenError(Reader, Token, "unknown entity type");
}

internal bool32 ReadVector3(reader* Reader, Vector3* Vector)
{
    return ReadPunct(Reader, '(') != 0 &&
        ReadValueReal(Reader, &Vector->X) != 0 && ReadPunct(Reader, ',') != 0 &&
        ReadValueReal(Reader, &Vector->Y) != 0 && ReadPunct(Reader, ',') != 0 &&
        ReadValueReal(Reader, &Vector->Z) != 0 &&
        ReadPunct(Reader, ')') != 0;
}

internal bool32 ReadQuaternion(reader* Reader, Quaternion* Quat)
{
    return ReadPunct(Reader, '(') != 0 &&
        ReadValueReal(Reader, &Quat->Elements[0]) != 0 && ReadPunct(Reader, ',') != 0 &&
        ReadValueReal(Reader, &Quat->Elements[1]) != 0 && ReadPunct(Reader, ',') != 0 &&
        ReadValueReal(Reader, &Quat->Elements[2]) != 0 && ReadPunct(Reader, ',') != 0 &&
        ReadValueReal(Reader, &Quat->Elements[3]) != 0 &&
        ReadPunct(Reader, ')') != 0;
}

template <typename asset>
internal bool32 ReadAssetHandle(reader* Reader, asset* Assets, uint32 Count, uint32* Handle)
{
    token Token = GetToken(Reader);
    if (Token.Kind != Atom)
    {
        return TokenError(Reader, Token, "expected asset name");
    }

    char Name[ENGA_MAX_ASSET_NAME];
    if (Token.Length >= ArrayCount(Name))
    {
        return TokenError(Reader, Token, "asset name too long");
    }

    for (uint32 Index = 0; Index < Token.Length; ++Index)
    {
        Name[Index] = Token.Text[Index];
    }
    Name[Token.Length] = 0;

    *Handle = AssetHandleByName(Assets, Count, Name);
    if (*Handle == ASSET_HANDLE_NONE)
    {
        return TokenError(Reader, Token, "unknown asset");
    }

    return true;
}

internal bool32 ReadName(reader* Reader, char* Name, uint32 Size)
{
    token Token = GetToken(Reader);
    if (Token.Kind != Atom)
    {
        return TokenError(Reader, Token, "expected name");
    }

    if (Token.Length >= Size)
    {
        return TokenError(Reader, Token, "name too long");
    }

    for (uint32 Index = 0; Index < Token.Length; ++Index)
    {
        Name[Index] = Token.Text[Index];
    }
    Name[Token.Length] = 0;

    return true;
}

internal bool32 WriteWord(writer* Writer, char* Text)
{
    return (Writer->At == 0 || WriteText(Writer, "\n") != 0) && WriteText(Writer, Text) != 0;
}

internal bool32 WritePunct(writer* Writer, char Punctual)
{
    return WriteBytes(Writer, &Punctual, 1);
}

internal bool32 WriteValueInt(writer* Writer, int32 Integer)
{
    char Text[16];
    snprintf(Text, sizeof(Text), " %d", Integer);

    return WriteText(Writer, Text);
}

internal bool32 WriteVector3(writer* Writer, Vector3 Vector)
{
    char Text[128];
    snprintf(Text, sizeof(Text), " (%f,%f,%f)", Vector.X, Vector.Y, Vector.Z);

    return WriteText(Writer, Text);
}

internal bool32 WriteQuaternion(writer* Writer, Quaternion Quat)
{
    char Text[192];
    snprintf(Text, sizeof(Text), " (%f,%f,%f,%f)", Quat.Elements[0], Quat.Elements[1], Quat.Elements[2], Quat.Elements[3]);

    return WriteText(Writer, Text);
}

internal bool32 WriteEntityType(writer* Writer, entity_type Type)
{
    return WriteText(Writer, " ") != 0 && WriteText(Writer, (char*)EntityTypeNames[Type]) != 0;
}

template <typename asset>
internal bool32 WriteAssetName(writer* Writer, asset* Assets, uint32 Count, uint32 Handle)
{
    return Handle < Count && WriteText(Writer, " ") != 0 && WriteText(Writer, Assets[Handle].Name) != 0;
}

internal bool32 WriteName(writer* Writer, char* Name)
{
    return WriteText(Writer, " ") != 0 && WriteText(Writer, Name) != 0;
}

internal bool32 ParseEntity(file_data File, asset_store* Assets, entity* Entity, uint32* TextureHandle)
{
    reader Reader = { (char*)File.Data, File.Size, 0, 0, 0 };

    int32 Id = 0;
    *Entity = {};
    Entity->Transform = TransformIdentity();

    bool32 Ok = ReadWord(&Reader, "Entity") != 0 &&
        ReadValueInt(&Reader, &Id) != 0 &&
        ReadWord(&Reader, "Position") != 0 && ReadPunct(&Reader, ':') != 0 &&
        ReadVector3(&Reader, &Entity->Transform.Position) != 0 &&
        ReadWord(&Reader, "Rotation") != 0 && ReadPunct(&Reader, ':') != 0 &&
        ReadQuaternion(&Reader, &Entity->Transform.Orientation) != 0 &&
        ReadWord(&Reader, "Scale") != 0 && ReadPunct(&Reader, ':') != 0 &&
        ReadVector3(&Reader, &Entity->Transform.Scale) != 0 &&
        ReadWord(&Reader, "Type") != 0 && ReadPunct(&Reader, ':') != 0 &&
        ReadEntityType(&Reader, &Entity->Type) != 0 &&
        ReadWord(&Reader, "Mesh") != 0 && ReadPunct(&Reader, ':') != 0 &&
        ReadAssetHandle(&Reader, Assets->Meshes, Assets->MeshCount, &Entity->MeshHandle) != 0 &&
        ReadWord(&Reader, "Texture") != 0 && ReadPunct(&Reader, ':') != 0 &&
        ReadAssetHandle(&Reader, Assets->Textures, Assets->TextureCount, TextureHandle) != 0;

    if (Ok)
    {
        Entity->Id = (uint32)Id;
    }

    return Ok;
}

internal bool32 ParsePrefab(file_data File, asset_store* Assets, entity* Entity, uint32* TextureHandle)
{
    reader Reader = { (char*)File.Data, File.Size, 0, 0, 0 };

    *Entity = {};
    Entity->Transform = TransformIdentity();

    return ReadWord(&Reader, "Prefab") != 0 &&
        ReadName(&Reader, Entity->Name, ENTITY_MAX_NAME) != 0 &&
        ReadWord(&Reader, "Type") != 0 && ReadPunct(&Reader, ':') != 0 &&
        ReadEntityType(&Reader, &Entity->Type) != 0 &&
        ReadWord(&Reader, "Mesh") != 0 && ReadPunct(&Reader, ':') != 0 &&
        ReadAssetHandle(&Reader, Assets->Meshes, Assets->MeshCount, &Entity->MeshHandle) != 0 &&
        ReadWord(&Reader, "Texture") != 0 && ReadPunct(&Reader, ':') != 0 &&
        ReadAssetHandle(&Reader, Assets->Textures, Assets->TextureCount, TextureHandle) != 0;
}

internal bool32 WriteEntity(writer* Writer, asset_store* Assets, entity* Entity, uint32 TextureHandle)
{
    return WriteWord(Writer, "Entity") != 0 &&
        WriteValueInt(Writer, (int32)Entity->Id) != 0 &&
        WriteWord(Writer, "Position") != 0 && WritePunct(Writer, ':') != 0 &&
        WriteVector3(Writer, Entity->Transform.Position) != 0 &&
        WriteWord(Writer, "Rotation") != 0 && WritePunct(Writer, ':') != 0 &&
        WriteQuaternion(Writer, Entity->Transform.Orientation) != 0 &&
        WriteWord(Writer, "Scale") != 0 && WritePunct(Writer, ':') != 0 &&
        WriteVector3(Writer, Entity->Transform.Scale) != 0 &&
        WriteWord(Writer, "Type") != 0 && WritePunct(Writer, ':') != 0 &&
        WriteEntityType(Writer, Entity->Type) != 0 &&
        WriteWord(Writer, "Mesh") != 0 && WritePunct(Writer, ':') != 0 &&
        WriteAssetName(Writer, Assets->Meshes, Assets->MeshCount, Entity->MeshHandle) != 0 &&
        WriteWord(Writer, "Texture") != 0 && WritePunct(Writer, ':') != 0 &&
        WriteAssetName(Writer, Assets->Textures, Assets->TextureCount, TextureHandle) != 0;
}

internal bool32 WritePrefab(writer* Writer, asset_store* Assets, entity* Entity, uint32 TextureHandle)
{
    return WriteWord(Writer, "Prefab") != 0 &&
        WriteName(Writer, Entity->Name) != 0 &&
        WriteWord(Writer, "Type") != 0 && WritePunct(Writer, ':') != 0 &&
        WriteEntityType(Writer, Entity->Type) != 0 &&
        WriteWord(Writer, "Mesh") != 0 && WritePunct(Writer, ':') != 0 &&
        WriteAssetName(Writer, Assets->Meshes, Assets->MeshCount, Entity->MeshHandle) != 0 &&
        WriteWord(Writer, "Texture") != 0 && WritePunct(Writer, ':') != 0 &&
        WriteAssetName(Writer, Assets->Textures, Assets->TextureCount, TextureHandle) != 0;
}

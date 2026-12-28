#include "MemoStoreInternal.h"
#include "MemoJson.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"

namespace WorldMemoExchange
{
// The store-only ZIP subset needs no editor or external compression library.
// File names are fixed ASCII names or validated image keys. Reject ZIP64 sizes.
class FBundle
{
    struct FEntry
    {
        FString Name;
        uint32 Offset, Size, Crc;
    };
    TArray<FEntry> Entries;
    TUniquePtr<FArchive> Ar;
    void U16(uint16 V)
    {
        uint8 B[] = { uint8(V), uint8(V >> 8) };
        Ar->Serialize(B, 2);
    }
    void U32(uint32 V) { U16(uint16(V)); U16(uint16(V >> 16)); }
    void Name(const FString& S)
    {
        FTCHARToUTF8 Encoded(*S);
        Ar->Serialize(const_cast<ANSICHAR*>(Encoded.Get()), Encoded.Length());
    }
    void Header(const FEntry& E)
    {
        U16(20); U16(0); U16(0); U16(0); U16(33); // DOS epoch
        U32(E.Crc); U32(E.Size); U32(E.Size);
        U16(uint16(E.Name.Len())); U16(0);
    }
public:
    explicit FBundle(const FString& File) : Ar(IFileManager::Get().CreateFileWriter(*File, FILEWRITE_NoReplaceExisting)) {}
    bool Add(const FString& Dir, const FString& Leaf)
    {
        if (!Ar || Ar->IsError() || Entries.Num() >= 65534) return false;
        TArray<uint8> Bytes;
        if (IFileManager::Get().FileSize(*(Dir / Leaf)) > 256 * 1024 * 1024
            || !FFileHelper::LoadFileToArray(Bytes, *(Dir / Leaf))
            || Ar->Tell() + Bytes.Num() > 0xfe000000LL) return false;
        FEntry E{ Leaf, uint32(Ar->Tell()), uint32(Bytes.Num()), FCrc::MemCrc32(Bytes.GetData(), Bytes.Num()) };
        Entries.Add(E);
        U32(0x04034b50); Header(E); Name(Leaf);
        Ar->Serialize(Bytes.GetData(), Bytes.Num());
        return !Ar->IsError();
    }
    bool Finish()
    {
        if (!Ar || Ar->IsError()) return false;
        const uint32 Offset = uint32(Ar->Tell());
        for (const auto& E : Entries)
        {
            U32(0x02014b50); U16(20); Header(E);
            U16(0); U16(0); U16(0); U32(0); U32(E.Offset); Name(E.Name);
        }
        const uint32 Length = uint32(Ar->Tell()) - Offset;
        U32(0x06054b50); U16(0); U16(0); U16(uint16(Entries.Num())); U16(uint16(Entries.Num()));
        U32(Length); U32(Offset); U16(0);
        return Ar->Close() && !Ar->IsError();
    }
};

static FString Cell(FString S)
{
    const FString Left = S.TrimStart();
    if ((!Left.IsEmpty() && FString(TEXT("=+-@＝＋－＠")).Contains(Left.Left(1)))
        || S.StartsWith(TEXT("\t")) || S.StartsWith(TEXT("\r")) || S.StartsWith(TEXT("\n"))) S = TEXT("'") + S;
    return TEXT("\"") + S.Replace(TEXT("\""),TEXT("\"\"")) + TEXT("\"");
}

static FString Literal(FString S)
{
    S.ReplaceInline(TEXT("\r\n"), TEXT("\n"));
    S.ReplaceInline(TEXT("\r"), TEXT("\n"));
    return TEXT("    ") + S.Replace(TEXT("\n"), TEXT("\n    "));
}

static FString XYZ(const FVector& V)
{
    return FString::Printf(TEXT("%.3f, %.3f, %.3f"), V.X, V.Y, V.Z);
}

static FString Rotation(const FRotator& R)
{
    return FString::Printf(TEXT("%.3f, %.3f, %.3f"), R.Pitch, R.Yaw, R.Roll);
}

static FString Csv(const FWorldMemo& N, const FString& Json)
{
    TArray<FString> Row = { N.Id, N.CreatedUtc, N.UpdatedUtc, N.Project, N.Map, N.Category, N.Status,
        FString::FromInt(N.Severity), N.Assignee, FString::Join(N.Tags, TEXT(" | ")), N.Body, N.Steps,
        N.Target, N.bHasPlayer ? XYZ(N.Player) : FString(), N.bHasCamera ? XYZ(N.Camera) : FString(),
        Rotation(N.CameraRotation), FString::SanitizeFloat(N.Fov), N.bHasHit ? XYZ(N.Hit) : FString(),
        N.Actor, N.Component, N.Asset, FString::Join(N.Images, TEXT(" | ")), N.Build, N.IssueUrl, Json };
    for (auto& V : Row) V = Cell(V);
    return FString::Join(Row, TEXT(",")) + TEXT("\r\n");
}
}

FString FWorldMemoStore::Markdown(const FWorldMemo& N)
{
    using namespace WorldMemoExchange;
    FString Md = TEXT("## WorldMemo · ") + N.Id + TEXT("\n\n");
    Md += Literal(N.Body) + TEXT("\n\n");
    auto Field = [&Md](const FString& Key, const FString& Value)
    {
        if (!Value.IsEmpty()) Md += TEXT("**") + Key + TEXT("**\n\n") + Literal(Value) + TEXT("\n\n");
    };
    Field(TEXT("Target"), N.Target);
    Field(TEXT("Reproduction"), N.Steps);
    Field(TEXT("Triage"), FString::Printf(TEXT("%s / %s / P%d / %s"), *N.Category, *N.Status, N.Severity, *N.Assignee));
    Field(TEXT("Tags"), FString::Join(N.Tags, TEXT(", ")));
    Field(TEXT("Project / map / level"), N.Project + TEXT("\n") + N.Map + TEXT("\n") + N.Level);
    if (N.bHasPlayer) Field(TEXT("Player · cm / pitch yaw roll"), XYZ(N.Player) + TEXT("\n") + Rotation(N.PlayerRotation));
    if (N.bHasCamera) Field(TEXT("Camera · cm / pitch yaw roll / FOV"), XYZ(N.Camera) + TEXT("\n")
        + Rotation(N.CameraRotation) + TEXT(" / ") + FString::SanitizeFloat(N.Fov));
    if (N.bHasHit) Field(TEXT("Hit · cm"), XYZ(N.Hit));
    Field(TEXT("Actor / component / asset"), N.Actor + TEXT("\n") + N.Component + TEXT("\n") + N.Asset);
    Field(TEXT("Engine / project version / build"), N.EngineVersion + TEXT(" / ") + N.ProjectVersion + TEXT(" / ") + N.Build);
    Field(TEXT("Created / updated UTC"), N.CreatedUtc + TEXT(" / ") + N.UpdatedUtc);
    Field(TEXT("Issue"), N.IssueUrl);
    Field(TEXT("Metadata and complete record · JSON"), Encode(N));
    for (const auto& Path : N.Images)
        if (ValidImage(Path)) Md += TEXT("![Capture](") + Path + TEXT(")\n\n");
    return Md;
}

bool FWorldMemoStore::Export(const TArray<FWorldMemo>& Notes, FString& Directory)
{
    using namespace WorldMemoExchange;
    if (!Impl->bReady || Notes.IsEmpty() || Notes.Num() > 10000) return false;
    auto& FS = IFileManager::Get();
    FString Base = Root() / TEXT("exports");
    const FString Id = NewId();
    const FString Stage = Base / (TEXT(".part_") + Id);
    const FString Final = Base / (TEXT("WorldMemo-") + Id);
    if (!FS.MakeDirectory(*(Stage / TEXT("images")), true)) return Impl->Fail(TEXT("directory"));
    FString Json = TEXT("{\"schemaVersion\":1,\"notes\":[");
    FString Md = TEXT("# WorldMemo\n\n");
    FString CsvText = TEXT("id,createdUtc,updatedUtc,project,map,category,status,severity,assignee,tags,body,steps,target,player,camera,rotation,fov,hit,actor,component,asset,images,build,issueUrl,recordJson\r\n");
    TSet<FString> Images;
    for (const auto& Note : Notes)
    {
        FWorldMemo Valid;
        if (!WorldMemoJson::Read(WorldMemoJson::Write(Note), Valid) || !Note.Project.Equals(Impl->Project, ESearchCase::CaseSensitive))
            return Impl->Fail(TEXT("invalid"));
        if (&Note != &Notes[0]) Json.AppendChar(',');
        const FString Encoded = Encode(Note);
        Json += Encoded;
        Md += Markdown(Note);
        CsvText += Csv(Note, Encoded);
        for (const auto& Image : Note.Images) Images.Add(Image);
        if (Json.Len() > 16000000 || Md.Len() + CsvText.Len() > 64000000) return Impl->Fail(TEXT("split"));
    }
    Json += TEXT("]}");
    auto Save = [&Stage](const TCHAR* Name, const FString& Value)
    {
        return FFileHelper::SaveStringToFile(Value, *(Stage / Name), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    };
    if (!Save(TEXT("notes.json"), Json) || !Save(TEXT("notes.md"), Md) || !Save(TEXT("notes.csv"), CsvText))
        return Impl->Fail(TEXT("write"));
    FBundle Zip(Stage / TEXT("WorldMemo.zip"));
    for (const TCHAR* File : {TEXT("notes.json"), TEXT("notes.md"), TEXT("notes.csv")})
        if (!Zip.Add(Stage, File)) return Impl->Fail(TEXT("zip"));
    FString Missing;
    for (const auto& Image : Images)
    {
        const int64 Size = FS.FileSize(*(Root() / Image));
        if (Size <= 0 || Size > 32 * 1024 * 1024) { Missing += Image + TEXT("\n"); continue; }
        if (FS.Copy(*(Stage / Image), *(Root() / Image), false) != COPY_OK || !Zip.Add(Stage, Image))
            return Impl->Fail(TEXT("zip"));
    }
    if (!Missing.IsEmpty() && (!Save(TEXT("missing-images.txt"), Missing) || !Zip.Add(Stage,TEXT("missing-images.txt"))))
        return Impl->Fail(TEXT("write"));
    if (!Zip.Finish() || !FPlatformFileManager::Get().GetPlatformFile().MoveFile(*Final, *Stage))
        return Impl->Fail(TEXT("publish"));
    Directory = Final;
    return true;
}

bool FWorldMemoStore::Import(const FString& File, int32& Added, int32& Duplicates)
{
    Added = Duplicates = 0;
    auto& I = *Impl;
    const int64 Bytes = IFileManager::Get().FileSize(*File);
    if (!I.bReady || Bytes <= 0 || Bytes > 64 * 1024 * 1024 || !File.EndsWith(TEXT(".json")))
        return I.Fail(TEXT("file"));
    FString Json;
    TSharedPtr<FJsonObject> Obj;
    const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
    double Version = 0;
    if (!FFileHelper::LoadFileToString(Json, *File) || !WorldMemoJson::SafeDepth(Json)
        || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Obj) || !Obj
        || !Obj->HasTypedField<EJson::Number>(TEXT("schemaVersion")) || !Obj->TryGetNumberField(TEXT("schemaVersion"), Version)
        || Version != 1 || !Obj->TryGetArrayField(TEXT("notes"), Items) || Items->Num() > 10000)
        return I.Fail(TEXT("schema"));
    TArray<FWorldMemo> Batch;
    for (const auto& V : *Items)
    {
        FWorldMemo N;
        if (!V || V->Type != EJson::Object || !WorldMemoJson::Read(V->AsObject(), N)
            || !N.Project.Equals(I.Project, ESearchCase::CaseSensitive)) return I.Fail(TEXT("record"));
        Batch.Add(MoveTemp(N));
    }
    FScopeLock Guard(&I.Shared.Gate);
    if (!I.Sql(TEXT("BEGIN IMMEDIATE"))) return I.Fail(TEXT("busy"));
    int32 NewCount = 0;
    for (auto& N : Batch)
    {
        FSQLitePreparedStatement Exists(I.DB, TEXT("SELECT 1 FROM notes WHERE id=?"));
        if (!Exists.SetBindingValueByIndex(1, N.Id)) return I.Finish(false);
        const auto Result = Exists.Step();
        if (Result == ESQLitePreparedStatementStepResult::Row) continue;
        if (Result != ESQLitePreparedStatementStepResult::Done || !I.Write(N, true)) return I.Finish(false);
        ++NewCount;
    }
    if (!I.Finish(I.HasRoom(0))) return false;
    Added = NewCount;
    Duplicates = Batch.Num() - NewCount;
    return true;
}

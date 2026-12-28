#include "MemoJson.h"
#include "WorldMemoStore.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace WorldMemoJson
{
bool SafeDepth(const FString& Source)
{
    bool bQuoted = false, bEscape = false;
    int32 Depth = 0;
    for (TCHAR C : Source)
    {
        if (!C) return false;
        if (bEscape) { bEscape = false; continue; }
        if (C == '\\' && bQuoted) { bEscape = true; continue; }
        if (C == '"') bQuoted = !bQuoted;
        if (bQuoted) continue;
        if ((C == '{' || C == '[') && ++Depth > 12) return false;
        if ((C == '}' || C == ']') && --Depth < 0) return false;
    }
    return Depth == 0 && !bQuoted;
}

static TArray<TSharedPtr<FJsonValue>> Triple(double X, double Y, double Z)
{
    return { MakeShared<FJsonValueNumber>(X), MakeShared<FJsonValueNumber>(Y), MakeShared<FJsonValueNumber>(Z) };
}

static TArray<TSharedPtr<FJsonValue>> Strings(const TArray<FString>& Values)
{
    TArray<TSharedPtr<FJsonValue>> A;
    for (const FString& S : Values) A.Add(MakeShared<FJsonValueString>(S));
    return A;
}

TSharedRef<FJsonObject> Write(const FWorldMemo& N)
{
    auto O = MakeShared<FJsonObject>();
    O->SetNumberField(TEXT("schemaVersion"), 1);
    O->SetStringField(TEXT("id"), N.Id);
    O->SetNumberField(TEXT("revision"), N.Revision);
    O->SetStringField(TEXT("createdUtc"), N.CreatedUtc);
    O->SetStringField(TEXT("updatedUtc"), N.UpdatedUtc);
    O->SetStringField(TEXT("project"), N.Project);
    O->SetStringField(TEXT("map"), N.Map);
    O->SetStringField(TEXT("mapName"), N.MapName);
    O->SetStringField(TEXT("level"), N.Level);
    O->SetStringField(TEXT("body"), N.Body);
    O->SetStringField(TEXT("category"), N.Category);
    O->SetStringField(TEXT("status"), N.Status);
    O->SetNumberField(TEXT("severity"), N.Severity);
    O->SetStringField(TEXT("assignee"), N.Assignee);
    O->SetArrayField(TEXT("tags"), Strings(N.Tags));
    O->SetStringField(TEXT("steps"), N.Steps);
    O->SetStringField(TEXT("target"), N.Target);
    O->SetBoolField(TEXT("hasPlayer"), N.bHasPlayer);
    O->SetArrayField(TEXT("player"), Triple(N.Player.X, N.Player.Y, N.Player.Z));
    O->SetArrayField(TEXT("playerRotation"), Triple(N.PlayerRotation.Pitch, N.PlayerRotation.Yaw, N.PlayerRotation.Roll));
    O->SetBoolField(TEXT("hasCamera"), N.bHasCamera);
    O->SetArrayField(TEXT("camera"), Triple(N.Camera.X, N.Camera.Y, N.Camera.Z));
    O->SetArrayField(TEXT("cameraRotation"), Triple(N.CameraRotation.Pitch, N.CameraRotation.Yaw, N.CameraRotation.Roll));
    O->SetNumberField(TEXT("fov"), N.Fov);
    O->SetBoolField(TEXT("hasHit"), N.bHasHit);
    O->SetArrayField(TEXT("hit"), Triple(N.Hit.X, N.Hit.Y, N.Hit.Z));
    O->SetStringField(TEXT("actor"), N.Actor);
    O->SetStringField(TEXT("component"), N.Component);
    O->SetStringField(TEXT("asset"), N.Asset);
    O->SetStringField(TEXT("engineVersion"), N.EngineVersion);
    O->SetStringField(TEXT("projectVersion"), N.ProjectVersion);
    O->SetStringField(TEXT("build"), N.Build);
    O->SetArrayField(TEXT("images"), Strings(N.Images));
    O->SetStringField(TEXT("issueUrl"), N.IssueUrl);
    auto Meta = MakeShared<FJsonObject>();
    for (const auto& Pair : N.Metadata) Meta->SetStringField(Pair.Key, Pair.Value);
    O->SetObjectField(TEXT("metadata"), Meta);
    return O;
}

static bool Clean(const FString& Value, int32 Limit)
{
    return Value.Len() <= Limit && FCString::Strlen(*Value) == Value.Len();
}

bool Read(const TSharedPtr<FJsonObject>& O, FWorldMemo& Out)
{
    if (!O.IsValid()) return false;
    auto Text = [&O](const TCHAR* Key, FString& V, int32 Limit)
    {
        return O->HasTypedField<EJson::String>(Key) && O->TryGetStringField(Key, V) && Clean(V, Limit);
    };
    auto Number = [&O](const TCHAR* Key, double& V, double Low, double High)
    {
        return O->HasTypedField<EJson::Number>(Key) && O->TryGetNumberField(Key, V)
            && FMath::IsFinite(V) && V >= Low && V <= High;
    };
    auto Integer = [&Number](const TCHAR* Key, int32& V, int32 Low, int32 High)
    {
        double D = 0;
        if (!Number(Key, D, Low, High) || int32(D) != D) return false;
        V = int32(D);
        return true;
    };
    auto ReadTriple = [&O](const TCHAR* Key, double& X, double& Y, double& Z, double Bound)
    {
        const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
        if (!O->TryGetArrayField(Key, Items) || Items->Num() != 3) return false;
        double* Values[] = { &X, &Y, &Z };
        for (int I = 0; I < 3; ++I)
        {
            const auto& Item = (*Items)[I];
            if (!Item || Item->Type != EJson::Number || !Item->TryGetNumber(*Values[I])
                || !FMath::IsFinite(*Values[I]) || FMath::Abs(*Values[I]) > Bound) return false;
        }
        return true;
    };
    auto List = [&O](const TCHAR* Key, TArray<FString>& StringsOut, int32 Count)
    {
        const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
        if (!O->TryGetArrayField(Key, A) || A->Num() > Count) return false;
        for (const auto& Item : *A)
        {
            FString S;
            if (!Item || Item->Type != EJson::String || !Item->TryGetString(S) || S.IsEmpty()
                || !Clean(S, 128) || S.Contains(TEXT("\n")) || S.Contains(TEXT("\r")) || StringsOut.Contains(S)) return false;
            StringsOut.Add(MoveTemp(S));
        }
        return true;
    };

    FWorldMemo N;
    int32 Version = 0;
    const TSharedPtr<FJsonObject>* Meta = nullptr;
    if (!(Integer(TEXT("schemaVersion"), Version, 1, 1)
        && Text(TEXT("id"), N.Id, 32)
        && Integer(TEXT("revision"), N.Revision, 0, 2147483646)
        && Text(TEXT("createdUtc"), N.CreatedUtc, 40)
        && Text(TEXT("updatedUtc"), N.UpdatedUtc, 40)
        && Text(TEXT("project"), N.Project, 128)
        && Text(TEXT("map"), N.Map, 1024)
        && Text(TEXT("mapName"), N.MapName, 1024)
        && Text(TEXT("level"), N.Level, 1024)
        && Text(TEXT("body"), N.Body, 16384)
        && Text(TEXT("category"), N.Category, 80)
        && Text(TEXT("status"), N.Status, 64)
        && Integer(TEXT("severity"), N.Severity, 0, 5)
        && Text(TEXT("assignee"), N.Assignee, 128)
        && List(TEXT("tags"), N.Tags, 32)
        && Text(TEXT("steps"), N.Steps, 8192)
        && Text(TEXT("target"), N.Target, 1024)
        && O->TryGetBoolField(TEXT("hasPlayer"), N.bHasPlayer) && O->HasTypedField<EJson::Boolean>(TEXT("hasPlayer"))
        && ReadTriple(TEXT("player"), N.Player.X, N.Player.Y, N.Player.Z, 1.e12)
        && ReadTriple(TEXT("playerRotation"), N.PlayerRotation.Pitch, N.PlayerRotation.Yaw, N.PlayerRotation.Roll, 360000.0)
        && O->TryGetBoolField(TEXT("hasCamera"), N.bHasCamera) && O->HasTypedField<EJson::Boolean>(TEXT("hasCamera"))
        && ReadTriple(TEXT("camera"), N.Camera.X, N.Camera.Y, N.Camera.Z, 1.e12)
        && ReadTriple(TEXT("cameraRotation"), N.CameraRotation.Pitch, N.CameraRotation.Yaw, N.CameraRotation.Roll, 360000.0)
        && Number(TEXT("fov"), N.Fov, 0, 180)
        && O->TryGetBoolField(TEXT("hasHit"), N.bHasHit) && O->HasTypedField<EJson::Boolean>(TEXT("hasHit"))
        && ReadTriple(TEXT("hit"), N.Hit.X, N.Hit.Y, N.Hit.Z, 1.e12)
        && Text(TEXT("actor"), N.Actor, 1024)
        && Text(TEXT("component"), N.Component, 1024)
        && Text(TEXT("asset"), N.Asset, 1024)
        && Text(TEXT("engineVersion"), N.EngineVersion, 1024)
        && Text(TEXT("projectVersion"), N.ProjectVersion, 1024)
        && Text(TEXT("build"), N.Build, 256)
        && List(TEXT("images"), N.Images, 16)
        && Text(TEXT("issueUrl"), N.IssueUrl, 1024)
        && O->TryGetObjectField(TEXT("metadata"), Meta) && (*Meta)->Values.Num() <= 64)) return false;
    FGuid Parsed;
    FDateTime Created, Updated;
    if (N.Id.Len() != 32 || !FGuid::ParseExact(N.Id, EGuidFormats::Digits, Parsed) || !Parsed.IsValid()
        || !Parsed.ToString(EGuidFormats::Digits).ToLower().Equals(N.Id, ESearchCase::CaseSensitive) || N.Project.IsEmpty()
        || N.Body.TrimStartAndEnd().IsEmpty() || !N.CreatedUtc.EndsWith(TEXT("Z")) || !N.UpdatedUtc.EndsWith(TEXT("Z"))
        || !FDateTime::ParseIso8601(*N.CreatedUtc, Created) || !FDateTime::ParseIso8601(*N.UpdatedUtc, Updated)
        || Updated < Created) return false;
    for (const auto& S : N.Images) if (!FWorldMemoStore::ValidImage(S)) return false;
    for (const auto& Pair : (*Meta)->Values)
    {
        FString V;
        if (!Clean(Pair.Key, 128) || Pair.Key.IsEmpty() || !Pair.Value || Pair.Value->Type != EJson::String
            || !Pair.Value->TryGetString(V) || !Clean(V, 2048)) return false;
        N.Metadata.Add(Pair.Key, MoveTemp(V));
    }
    Out = MoveTemp(N);
    return true;
}
}

FString FWorldMemoStore::Encode(const FWorldMemo& Note)
{
    FString Out;
    auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
    if (!FJsonSerializer::Serialize(WorldMemoJson::Write(Note), Writer)) return {};
    return Out;
}

bool FWorldMemoStore::Decode(const FString& Json, FWorldMemo& Note)
{
    TSharedPtr<FJsonObject> Obj;
    return Json.Len() <= 524288 && WorldMemoJson::SafeDepth(Json)
        && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Obj)
        && WorldMemoJson::Read(Obj, Note);
}

bool FWorldMemoStore::ValidImage(const FString& Relative)
{
    FGuid Id;
    return Relative.Len() == 43 && Relative.StartsWith(TEXT("images/"), ESearchCase::CaseSensitive)
        && (Relative.EndsWith(TEXT(".png"), ESearchCase::CaseSensitive) || Relative.EndsWith(TEXT(".jpg"), ESearchCase::CaseSensitive))
        && FGuid::ParseExact(Relative.Mid(7, 32), EGuidFormats::Digits, Id) && Id.IsValid()
        && Relative.Mid(7, 32).Equals(Id.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive);
}

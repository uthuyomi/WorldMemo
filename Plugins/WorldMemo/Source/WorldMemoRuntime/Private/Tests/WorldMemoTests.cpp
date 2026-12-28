#if WITH_DEV_AUTOMATION_TESTS
#include "WorldMemoStore.h"
#include "WorldMemoSubsystem.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/Class.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldMemoStorageTest, "WorldMemo.Storage.RoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWorldMemoStorageTest::RunTest(const FString&)
{
    const FString Base = FPaths::ProjectSavedDir() / TEXT("Automation/WorldMemo") / FWorldMemoStore::NewId();
    FWorldMemo N;
    N.Body = TEXT("   日本語 継続\nCheck the \",\" seam  ");
    N.Map = TEXT("/Game/Maps/Harbour");
    N.Tags = {TEXT("環境"), TEXT("qa")};
    N.bHasPlayer = true;
    N.Player = FVector(1234567800.125, -11223344.33, 74.5);
    N.Metadata.Add(TEXT("phase"), TEXT("sunset"));
    N.Severity = 3;
    FString Exported;
    {
        FWorldMemoStore D;
        if (!TestTrue(TEXT("Open isolated database"),D.Open(Base,TEXT("Unit")))) return false;
        if (!TestTrue(TEXT("Insert without screenshot"),D.Put(N))) { AddError(D.Error()); return false; }
        TestEqual(TEXT("Revision"), N.Revision, 1);
        FWorldMemo Bad = N;
        Bad.Images = { TEXT("images/../../secrets.txt") };
        TestFalse(TEXT("Reject path traversal"),D.Put(Bad));
        Bad = N;
        Bad.Project = TEXT("Other");
        TestFalse(TEXT("Reject cross-project edit"),D.Put(Bad));
        auto Old = N;
        N.Body += TEXT(" 🧭");
        TestTrue(TEXT("Edit"), D.Put(N));
        TestFalse(TEXT("Reject stale edit"), D.Put(Old));
        TestTrue(TEXT("Undo change"), D.Undo(N));
        TestTrue(TEXT("Get current revision"), D.Find(N.Id,N));
        TestEqual(TEXT("Undo preserves content"), N.Body, Old.Body);
        TestTrue(TEXT("Coordinates keep precision"), N.Player.Equals(Old.Player,.001));
        FWorldMemoQuery Q;
        Q.Text = TEXT("日本語"); Q.Tag = TEXT("QA"); Q.Order = EWorldMemoOrder::Distance;
        Q.Map = N.Map; Q.Status = N.Status; Q.Category = N.Category;
        TArray<FWorldMemo> Out;
        int32 Total = 0;
        TestTrue(TEXT("Search"),D.Query(Q,Out,Total));
        TestEqual(TEXT("One match"),Total,1);
        Q.Text = TEXT("%' OR 1=1 --");
        TestTrue(TEXT("Literal search"),D.Query(Q,Out,Total));
        TestEqual(TEXT("No wildcard or SQL expansion"),Total,0);
        TestTrue(TEXT("Trash"), D.Trash(N));
        FWorldMemo Restored;
        TestFalse(TEXT("Exclude trash"),D.Find(N.Id,Restored));
        TestTrue(TEXT("Restore"),D.Trash(N,true));
        FString Backup;
        TestTrue(TEXT("Snapshot and integrity"),D.Backup(Backup));
        TestTrue(TEXT("Export"),D.Export({N},Exported));
        TestTrue(TEXT("ZIP exists"),IFileManager::Get().FileSize(*(Exported / TEXT("WorldMemo.zip")))>0);
        TestFalse(TEXT("Version gate"), FWorldMemoStore::Decode(
            FWorldMemoStore::Encode(N).Replace(TEXT("\"schemaVersion\":1"),TEXT("\"schemaVersion\":3")),Restored));
        TestFalse(TEXT("Deep nesting"), FWorldMemoStore::Decode(FString::ChrN(40,'[')+FString::ChrN(40,']'),Restored));
    }
    {
        FWorldMemoStore Wrong;
        TestFalse(TEXT("Wrong project refused"),Wrong.Open(Base,TEXT("Different")));
        FWorldMemo Attempt;
        Attempt.Body = TEXT("No write");
        TestFalse(TEXT("Failed open cannot write"), Wrong.Put(Attempt));
        FWorldMemoStore Again;
        FWorldMemo Read;
        TestTrue(TEXT("Reopen"), Again.Open(Base,TEXT("Unit")) && Again.Find(N.Id,Read));
        TestEqual(TEXT("Text intact"),Read.Body,N.Body);
        FWorldMemoStore Imported;
        int32 Added = 0, Duplicates = 0;
        const FString File = Exported / TEXT("notes.json");
        TestTrue(TEXT("Import into clean database"),Imported.Open(Base/TEXT("Copy"),TEXT("Unit")) && Imported.Import(File,Added,Duplicates));
        TestEqual(TEXT("Inserted once"),Added,1);
        TestTrue(TEXT("Reimport"), Imported.Import(File,Added,Duplicates));
        TestEqual(TEXT("Skip duplicates"), Duplicates,1);
        TestEqual(TEXT("No overwrite"), Added,0);
        FString Invalid = Base / TEXT("invalid.json");
        FFileHelper::SaveStringToFile(TEXT("{\"schemaVersion\":1,\"notes\":[{\"id\":\"bad\"}]}"),*Invalid);
        TestFalse(TEXT("Reject malformed"), Imported.Import(Invalid,Added,Duplicates));
        TestTrue(TEXT("Intact after failure"),Imported.Find(N.Id,Read));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldMemoApiTest, "WorldMemo.API.BlueprintSurface",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWorldMemoApiTest::RunTest(const FString&)
{
    for (const TCHAR* Name : {TEXT("Snapshot"), TEXT("SaveMemo"), TEXT("OpenQuickMemo"), TEXT("OpenNotebook"),
        TEXT("ReadMemo"), TEXT("DeleteMemo"), TEXT("SearchMemos"), TEXT("ImportMemos"), TEXT("ExportMemos"),
        TEXT("SetMarkersVisible"), TEXT("NavigateToMemo"), TEXT("Revisit")})
    {
        const UFunction* Function = UWorldMemoSubsystem::StaticClass()->FindFunctionByName(Name);
        TestTrue(Name, Function && Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
    }
    return true;
}
#endif

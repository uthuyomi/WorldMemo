#if WITH_DEV_AUTOMATION_TESTS
#include "WorldMemoStore.h"
#include "SQLiteDatabase.h"
#include "Async/Async.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "WorldMemoSubsystem.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/Class.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldMemoOverlappingStores, "WorldMemo.Storage.OverlappingStores",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWorldMemoOverlappingStores::RunTest(const FString&)
{
    const FString Root = FPaths::ProjectSavedDir() / TEXT("Automation/WorldMemo") / FWorldMemoStore::NewId();
    FWorldMemoStore View;
    if (!TestTrue(TEXT("Open view"), View.Open(Root,TEXT("Same")))) return false;
    FWorldMemo Existing;
    Existing.Body = TEXT("Existing");
    if (!View.Put(Existing)) return false;

    auto Writer = [Root, Existing]()
    {
        FWorldMemoStore Other;
        if (!Other.Open(FPaths::ConvertRelativePathToFull(Root), TEXT("Same"))) return false;
        for (int32 N=0; N<8; ++N)
        {
            FWorldMemo Row;
            Row.Body = TEXT("Inserted on worker");
            if (!Other.Put(Row)) return false;
        }
        FWorldMemo Changed = Existing;
        Changed.Body = TEXT("Revised once");
        return Other.Put(Changed);
    };
    auto First = Async(EAsyncExecution::Thread, Writer);
    auto Second = Async(EAsyncExecution::Thread, Writer);
    const bool A = First.Get(), B = Second.Get();
    TestTrue(TEXT("Single winning revision"), A != B);
    FWorldMemoQuery Query;
    TArray<FWorldMemo> Page;
    int32 Total = 0;
    TestTrue(TEXT("Query overlapping stores"), View.Query(Query, Page, Total));
    TestEqual(TEXT("Two independent writers"), Total, 17);
    TestTrue(TEXT("Read by alias"), View.Find(Existing.Id,Existing));
    TestEqual(TEXT("One edit committed"), Existing.Revision, 2);
    FWorldMemoStore Wrong;
    TestFalse(TEXT("Case-sensitive project identity"), Wrong.Open(Root,TEXT("same")));
    TestTrue(TEXT("Trash once"), View.Trash(Existing));
    TestFalse(TEXT("No stale deletion"), View.Trash(Existing));
    TestTrue(TEXT("Restore"), View.Trash(Existing,true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldMemoMediaTest, "WorldMemo.Storage.MediaAndRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWorldMemoMediaTest::RunTest(const FString&)
{
    const FString Root = FPaths::ProjectSavedDir() / TEXT("Automation/WorldMemo") / FWorldMemoStore::NewId();
    const FString Leaf = TEXT("images/") + FWorldMemoStore::NewId() + TEXT(".png");
    const FString Second = TEXT("images/") + FWorldMemoStore::NewId() + TEXT(".png");
    const FString Journal = Root / TEXT("worldmemo.sqlite-journal");
    FWorldMemo Note;
    Note.Body = TEXT("Review light seam");
    Note.Map = TEXT("/Game/Maps/Court");
    Note.Status = TEXT("Resolved");
    {
        FWorldMemoStore Store;
        if (!TestTrue(TEXT("Open"),Store.Open(Root,TEXT("Media"),8))) return false;
        FColor Colour(37,142,191,255);
        TArray64<uint8> Pixel;
        if (!FImageUtils::CompressImage(Pixel,TEXT("png"),FImageView(&Colour,1,1))) return false;
        TArray64<uint8> TooLarge = Pixel;
        TooLarge.AddZeroed(8*1024*1024);
        TestFalse(TEXT("Reject attachment over quota"), Store.PutWithImage(Note,Leaf,TooLarge));
        TestEqual(TEXT("No revision change"), Note.Revision, 0);
        TestFalse(TEXT("Oversized capture not published"), IFileManager::Get().FileExists(*(Root/Leaf)));
        TestTrue(TEXT("Text fallback"),Store.Put(Note));
        const FWorldMemo Stale = Note;
        TestTrue(TEXT("Attach photo"),Store.PutWithImage(Note,Leaf,Pixel));
        TestEqual(TEXT("One photo"),Note.Images.Num(),1);
        TestTrue(TEXT("Photo exists"), IFileManager::Get().FileSize(*(Root/Leaf))==Pixel.Num());
        FWorldMemo Older=Stale;
        TestFalse(TEXT("Stale edit discarded"), Store.PutWithImage(Older,Second,Pixel));
        TestFalse(TEXT("No stale orphan"), IFileManager::Get().FileExists(*(Root/Second)));
        TestFalse(TEXT("Image is immutable"), Store.SaveImage(Leaf,Pixel));
        TArray<FString> Maps;
        TestTrue(TEXT("Map selection"),Store.ListMaps(Maps) && Maps.Num()==1 && Maps[0]==Note.Map);
        FWorldMemoQuery Q;
        Q.bHideResolved=true;
        TArray<FWorldMemo> Page;
        int32 Total=-1;
        TestTrue(TEXT("Resolved marker filter"),Store.Query(Q,Page,Total) && !Total && Page.IsEmpty());
        FString Exported;
        TestTrue(TEXT("Export photo"),Store.Export({Note},Exported));
        TestTrue(TEXT("Relative export"),IFileManager::Get().FileSize(*(Exported/Leaf))==Pixel.Num());
    }
    // An orphan journal is evidence. Do not let a new connection alter it.
    TArray<uint8> Marker;
    Marker.Init(123,1024);
    if (!FFileHelper::SaveArrayToFile(Marker,*Journal)) return false;
    FWorldMemoStore Rejected;
    TestFalse(TEXT("Refuse unresolved journal"),Rejected.Open(Root,TEXT("Media")));
    TestEqual(TEXT("Explicit recovery instruction"), Rejected.Error(), FString(TEXT("recovery-required")));
    TestFalse(TEXT("No writes after rejection"),Rejected.Put(Note));
    TArray<uint8> Saved;
    TestTrue(TEXT("Preserve journal"),FFileHelper::LoadFileToArray(Saved,*Journal) && Marker==Saved);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldMemoMarkerTest, "WorldMemo.Storage.MarkerMigration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWorldMemoMarkerTest::RunTest(const FString&)
{
    const FString Folder = FPaths::ProjectSavedDir() / TEXT("Automation/WorldMemo") / FWorldMemoStore::NewId();
    const FString DbPath = Folder / TEXT("worldmemo.sqlite");
    const FString Map = TEXT("/Game/Scenes/Walk");
    const FVector Eye(1234567890.,-123456789.,450.);
    FWorldMemo Far, Near, Remote;
    Far.Map = Map;
    Far.Body = TEXT("Close target, distant observer");
    Far.bHasPlayer = Far.bHasHit = true;
    Far.Player = Eye + FVector(100000.,0,0);
    Far.Hit = Eye + FVector(3.,4.,0.);
    Near = Far;
    Near.Body = TEXT("Distant target, close observer");
    Near.Player = Eye;
    Near.Hit = Eye + FVector(90.,90.,0.);
    Remote = Far;
    Remote.Body = TEXT("Remote camera without hit");
    Remote.bHasHit = false;
    Remote.bHasCamera = true;
    Remote.Metadata.Add(TEXT("worldmemo.previewOf"),FWorldMemoStore::NewId());
    Remote.Camera = Eye+FVector(20.,0,0);
    {
        FWorldMemoStore D;
        if (!TestTrue(TEXT("Initial database"),D.Open(Folder,TEXT("Pins"))
            && D.Put(Far) && D.Put(Near) && D.Put(Remote))) return false;
        FWorldMemo NoLocation;
        NoLocation.Map=Map;
        NoLocation.Body=TEXT("No position");
        if (!D.Put(NoLocation)) return false;
    }
    // Reproduce the original on-disk version on this isolated fixture.
    {
        FSQLiteDatabase D;
        if (!TestTrue(TEXT("Prepare v1"),D.Open(*DbPath) && D.Execute(TEXT("DROP TABLE marker_points"))
            && D.SetUserVersion(1) && D.Close())) return false;
        FWorldMemoStore Wrong;
        TestFalse(TEXT("Refuse other project before upgrade"),Wrong.Open(Folder,TEXT("Elsewhere")));
    }
    {
        FSQLiteDatabase D;
        int32 V=-1;
        if (!TestTrue(TEXT("Wrong key did not migrate"),D.Open(*DbPath) && D.GetUserVersion(V) && V==1 && D.Close())) return false;
    }
    TArray<FWorldMemoMarker> Pins;
    {
        FWorldMemoStore D;
        if (!TestTrue(TEXT("Upgrade"),D.Open(Folder,TEXT("Pins")))) return false;
        auto Fetch = [&](int32 Count, bool bHide=true)
        {
            return D.QueryMarkers(Map,Eye,100.,Count,bHide,Pins);
        };
        TestTrue(TEXT("Nearest hit, not pawn"),Fetch(1) && Pins.Num()==1 && Pins[0].Id==Far.Id
            && Pins[0].Position.Equals(Far.Hit,.001));
        TestTrue(TEXT("Sphere, map and location filters"),Fetch(12) && Pins.Num()==2
            && Pins[1].Id==Remote.Id && Pins[1].Position.Equals(Remote.Camera,.001));
        TestTrue(TEXT("Map boundary"),D.QueryMarkers(Map+TEXT("Other"),Eye,100.,12,false,Pins) && Pins.IsEmpty());
        TestTrue(TEXT("Inclusive radius"),D.QueryMarkers(Map,Eye,5.,12,false,Pins) && Pins.Num()==1);
        Far.Status=TEXT("Resolved");
        TestTrue(TEXT("Hide resolved"),D.Put(Far) && Fetch(10) && Pins.Num()==1 && Pins[0].Id==Remote.Id);
        TestTrue(TEXT("Include resolved"),Fetch(10,false) && Pins.Num()==2);
        TestTrue(TEXT("Trash not in index result"),D.Trash(Remote) && Fetch(12) && Pins.IsEmpty());
        TestTrue(TEXT("Restore to map"),D.Trash(Remote,true) && Fetch(12) && Pins.Num()==1);
        Remote.bHasCamera=false;
        TestTrue(TEXT("Remove a missing position"),D.Put(Remote) && Fetch(12) && Pins.IsEmpty());
        TestTrue(TEXT("Undo marker edit"),D.Undo(Remote) && Fetch(12) && Pins.Num()==1);
        FWorldMemo Check;
        TestTrue(TEXT("Unrelated record preserved"),D.Find(Near.Id,Check) && Check.Body==Near.Body
            && Check.Revision==Near.Revision && Check.Hit.Equals(Near.Hit,.001));
    }
    {
        FSQLiteDatabase D;
        int32 V=-1;
        TestTrue(TEXT("v2 on disk"),D.Open(*DbPath) && D.GetUserVersion(V) && V==2 && D.Close());
    }
    return true;
}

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

#include "WorldMemoStore.h"
#include "MemoStoreInternal.h"
#include "MemoJson.h"
#include "WorldMemoSettings.h"
#include "GeneralProjectSettings.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

using EMemoStep = ESQLitePreparedStatementStepResult;

namespace WorldMemoStorage
{
static FCriticalSection RegistryGate;
static TMap<FString,TUniquePtr<FMemoConnection>> Registry;

static FString Canonical(const FString& Directory)
{
    if (Directory.IsEmpty()) return {};
    FString Result = FPaths::ConvertRelativePathToFull(Directory);
    FPaths::NormalizeDirectoryName(Result);
    FPaths::CollapseRelativeDirectories(Result);
#if PLATFORM_WINDOWS
    Result.ToLowerInline();
#endif
    return Result;
}

static FMemoConnection& Acquire(const FString& Key)
{
    FScopeLock Guard(&RegistryGate);
    auto& Slot = Registry.FindOrAdd(Key);
    if (!Slot) Slot = MakeUnique<FMemoConnection>();
    ++Slot->Users;
    return *Slot;
}

static bool SafeKey(const FString& Value)
{
    if (Value.IsEmpty() || Value.Len() > 128) return false;
    for (TCHAR C : Value) if (!FChar::IsAlnum(C) && C != '_' && C != '-') return false;
    return true;
}

static FString SearchText(const FWorldMemo& N)
{
    TArray<FString> Fields = { N.Body, N.Steps, N.Target, N.Actor, N.Component, N.Asset, N.Map,
        N.Category, N.Status, N.Assignee, N.Build, N.Id, FString::Join(N.Tags, TEXT(" ")) };
    FString S = FString::Join(Fields, TEXT("\n"));
    for (const auto& P : N.Metadata) S += TEXT("\n") + P.Key + TEXT(" ") + P.Value;
    return S.ToLower();
}

static bool DiskRoom(const FString& Path, int64 Bytes)
{
    uint64 Total = 0, Free = 0;
    return !FPlatformMisc::GetDiskTotalAndFreeSpace(*Path, Total, Free)
        || (Free > uint64(Bytes) + 8 * 1024 * 1024);
}
}

FWorldMemoStore::FImpl::FImpl(const FString& Directory)
    : Key(WorldMemoStorage::Canonical(Directory)), Shared(WorldMemoStorage::Acquire(Key)), DB(Shared.DB)
{}

FWorldMemoStore::FImpl::~FImpl()
{
    FScopeLock Guard(&WorldMemoStorage::RegistryGate);
    if (--Shared.Users == 0) WorldMemoStorage::Registry.Remove(Key);
}

FWorldMemoStore::FWorldMemoStore() : Impl(MakeUnique<FImpl>()) {}
FWorldMemoStore::~FWorldMemoStore() = default;
FString FWorldMemoStore::Root() const { return Impl->Path; }
FString FWorldMemoStore::Error() const { return Impl->Message; }
FString FWorldMemoStore::NewId() { return FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower(); }

FString FWorldMemoStore::ProjectKey()
{
    FString Key = GetDefault<UWorldMemoSettings>()->ProjectKey;
    if (WorldMemoStorage::SafeKey(Key)) return Key;
    const auto* Settings = GetDefault<UGeneralProjectSettings>();
    return Settings->ProjectID.IsValid() ? Settings->ProjectID.ToString(EGuidFormats::Digits).ToLower() : FString(FApp::GetProjectName());
}

FString FWorldMemoStore::DefaultRoot()
{
    FString Base = GetDefault<UWorldMemoSettings>()->StorageRoot.Path;
    if (Base.IsEmpty()) Base = FPaths::ProjectSavedDir() / TEXT("WorldMemo");
    return FPaths::ConvertRelativePathToFull(Base / ProjectKey());
}

bool FWorldMemoStore::OpenDefault()
{
    const auto* Config = GetDefault<UWorldMemoSettings>();
    if (!Config->Active()) { Impl->bReady = false; return Impl->Fail(TEXT("disabled")); }
    return Open(DefaultRoot(), ProjectKey(), Config->QuotaMiB);
}

bool FWorldMemoStore::Open(const FString& Directory, const FString& Project, int32 QuotaMiB)
{
    Impl->bReady = false;
    if (Directory.IsEmpty() || !WorldMemoStorage::SafeKey(Project)) return false;
    auto Next = MakeUnique<FImpl>(Directory);
    Next->Path = FPaths::ConvertRelativePathToFull(Directory);
    Next->Project = Project;
    Impl = MoveTemp(Next);
    auto& I = *Impl;
    FScopeLock Guard(&I.Shared.Gate);
    I.Quota = int64(FMath::Clamp(QuotaMiB, 8, 65536)) * 1024 * 1024;
    if (!I.DB.IsValid())
    {
        auto& FS = IFileManager::Get();
        const FString File = I.Path / TEXT("worldmemo.sqlite");
        // SQLiteCore's virtual file system can skip hot-journal recovery.
        // Preserve every byte of an interrupted store for an offline recovery copy.
        if (FS.FileSize(*(File+TEXT("-journal"))) > 0 || FS.FileSize(*(File+TEXT("-wal"))) > 0)
            return I.Fail(TEXT("recovery-required"));
        if (!FS.MakeDirectory(*I.Path,true) || !I.DB.Open(*File)) return I.Fail(TEXT("open"));
    }
    int32 Version = -1;
    if (!I.Sql(TEXT("PRAGMA busy_timeout=750")) || !I.Sql(TEXT("PRAGMA trusted_schema=OFF"))
        || !I.Sql(TEXT("PRAGMA synchronous=FULL")) || !I.DB.GetUserVersion(Version)
        || Version < 0 || Version > 2) return I.Fail(TEXT("version"));
    if (!Version)
    {
        if (!I.Sql(TEXT("BEGIN IMMEDIATE"))) return I.Fail(TEXT("busy"));
        bool bOk = I.Sql(TEXT("CREATE TABLE IF NOT EXISTS settings(project TEXT PRIMARY KEY)"))
            && I.Sql(TEXT("CREATE TABLE IF NOT EXISTS notes(id TEXT PRIMARY KEY, rev INTEGER NOT NULL, payload TEXT NOT NULL,"
                "previous TEXT, created TEXT, updated TEXT, category TEXT, status TEXT, tags TEXT, map TEXT, "
                "severity INTEGER, x REAL, y REAL, z REAL, search TEXT, trash INTEGER DEFAULT 0)"))
            && I.Sql(TEXT("CREATE INDEX IF NOT EXISTS recent ON notes(trash,updated DESC,id)"))
            && I.Sql(TEXT("CREATE INDEX IF NOT EXISTS place ON notes(trash,map,x,y)"))
            && I.Sql(TEXT("CREATE TABLE IF NOT EXISTS media(path TEXT PRIMARY KEY, bytes INTEGER NOT NULL)"));
        FSQLitePreparedStatement Set(I.DB, TEXT("INSERT INTO settings VALUES(?)"));
        bOk = bOk && Set.SetBindingValueByIndex(1, Project) && Set.Execute() && I.DB.SetUserVersion(1);
        if (!I.Finish(bOk)) return I.Fail(TEXT("schema"));
    }
    FSQLitePreparedStatement Check(I.DB, TEXT("SELECT project FROM settings"));
    FString Stored;
    if (Check.Step() != EMemoStep::Row || !Check.GetColumnValueByIndex(0, Stored)
        || !Stored.Equals(I.Project, ESearchCase::CaseSensitive) || Check.Step() != EMemoStep::Done)
        return I.Fail(TEXT("project"));
    if (Version<2)
    {
        if (!I.Sql(TEXT("BEGIN IMMEDIATE"))) return I.Fail(TEXT("busy"));
        if (!I.Finish(I.AddMarkerIndex())) return I.Fail(TEXT("marker-migration"));
    }
    I.bReady = true;
    return true;
}

bool FWorldMemoStore::FImpl::IndexMarker(const FWorldMemo& N)
{
    // The nearest camera or pawn need not be the nearest world-space marker.
    // Keep this derived point in the note transaction, including edits and imports.
    if (N.Map.IsEmpty() || (!N.bHasHit && !N.HasInspectionOrigin()))
    {
        FSQLitePreparedStatement Remove(DB,TEXT("DELETE FROM marker_points WHERE id=?"));
        return Remove.SetBindingValueByIndex(1,N.Id) && Remove.Execute();
    }
    const FVector P = N.bHasHit ? N.Hit : N.InspectionOrigin();
    FSQLitePreparedStatement Set(DB, TEXT("INSERT INTO marker_points(id,map,x,y,z) VALUES(?,?,?,?,?) "
        "ON CONFLICT(id) DO UPDATE SET map=excluded.map,x=excluded.x,y=excluded.y,z=excluded.z "
        "WHERE map<>excluded.map OR x<>excluded.x OR y<>excluded.y OR z<>excluded.z"));
    return Set.SetBindingValueByIndex(1,N.Id) && Set.SetBindingValueByIndex(2,N.Map)
        && Set.SetBindingValueByIndex(3,P.X) && Set.SetBindingValueByIndex(4,P.Y)
        && Set.SetBindingValueByIndex(5,P.Z) && Set.Execute();
}

bool FWorldMemoStore::FImpl::AddMarkerIndex()
{
    if (!Sql(TEXT("CREATE TABLE marker_points(id TEXT PRIMARY KEY, map TEXT NOT NULL, "
        "x REAL NOT NULL,y REAL NOT NULL,z REAL NOT NULL)"))) return false;
    {
        FSQLitePreparedStatement Rows(DB,TEXT("SELECT id,payload FROM notes"));
        for (;;)
        {
            const auto State = Rows.Step();
            if (State == EMemoStep::Done) break;
            FWorldMemo N;
            FString Id,Json;
            if (State != EMemoStep::Row || !Rows.GetColumnValueByIndex(0,Id) || !Rows.GetColumnValueByIndex(1,Json)
                || !FWorldMemoStore::Decode(Json,N) || !N.Id.Equals(Id,ESearchCase::CaseSensitive)
                || !N.Project.Equals(Project,ESearchCase::CaseSensitive) || !IndexMarker(N)) return false;
        }
    }
    return Sql(TEXT("CREATE INDEX pin_area ON marker_points(map,x,y,z)")) && HasRoom(0) && DB.SetUserVersion(2);
}

bool FWorldMemoStore::QueryMarkers(const FString& Map, const FVector& Eye, double RadiusCm, int32 Limit,
    bool bHideResolved, TArray<FWorldMemoMarker>& Out)
{
    Out.Reset();
    auto& I = *Impl;
    if (!I.bReady || Map.IsEmpty() || Eye.ContainsNaN() || !FMath::IsFinite(RadiusCm) || RadiusCm<=0. || Limit<1)
        return false;
    FScopeLock Guard(&I.Shared.Gate);
    // Prefilter in space. Do not load bodies, image paths or other JSON for a HUD refresh.
    FSQLitePreparedStatement Rows(I.DB,TEXT(
        "SELECT m.id,n.category,m.x,m.y,m.z,(m.x-?2)*(m.x-?2)+(m.y-?3)*(m.y-?3)+(m.z-?4)*(m.z-?4) AS d2 "
        "FROM marker_points AS m CROSS JOIN notes AS n ON n.id=m.id "
        "WHERE m.map=?1 AND m.x BETWEEN ?2-?5 AND ?2+?5 AND m.y BETWEEN ?3-?5 AND ?3+?5 "
        "AND m.z BETWEEN ?4-?5 AND ?4+?5 AND d2<=?5*?5 AND n.trash=0 AND (?6=0 OR n.status<>'Resolved' COLLATE NOCASE) "
        "ORDER BY d2,m.id LIMIT ?7"));
    if (!Rows.SetBindingValueByIndex(1,Map) || !Rows.SetBindingValueByIndex(2,Eye.X)
        || !Rows.SetBindingValueByIndex(3,Eye.Y) || !Rows.SetBindingValueByIndex(4,Eye.Z)
        || !Rows.SetBindingValueByIndex(5,RadiusCm) || !Rows.SetBindingValueByIndex(6,int32(bHideResolved))
        || !Rows.SetBindingValueByIndex(7,FMath::Min(Limit,500))) return I.Fail(TEXT("markers"));
    for (;;)
    {
        const auto State = Rows.Step();
        if (State == EMemoStep::Done) return true;
        FWorldMemoMarker Pin;
        if (State != EMemoStep::Row || !Rows.GetColumnValueByIndex(0,Pin.Id)
            || !Rows.GetColumnValueByIndex(1,Pin.Category) || !Rows.GetColumnValueByIndex(2,Pin.Position.X)
            || !Rows.GetColumnValueByIndex(3,Pin.Position.Y) || !Rows.GetColumnValueByIndex(4,Pin.Position.Z)
            || Pin.Position.ContainsNaN())
        {
            Out.Reset();
            return I.Fail(TEXT("markers"));
        }
        Out.Add(MoveTemp(Pin));
    }
}

bool FWorldMemoStore::FImpl::Finish(bool bOk)
{
    if (bOk && Sql(TEXT("COMMIT"))) return true;
    Sql(TEXT("ROLLBACK"));
    if (Message.IsEmpty()) Message = TEXT("write");
    return false;
}

bool FWorldMemoStore::FImpl::HasRoom(int64 Extra)
{
    FSQLitePreparedStatement Use(DB, TEXT("SELECT (SELECT page_count FROM pragma_page_count) * "
        "(SELECT page_size FROM pragma_page_size) + COALESCE(SUM(bytes),0) FROM media"));
    int64 Size = 0;
    return (Use.Step() == EMemoStep::Row && Use.GetColumnValueByIndex(0, Size) && Size + Extra <= Quota
        && WorldMemoStorage::DiskRoom(Path, Extra)) || Fail(TEXT("quota"));
}

bool FWorldMemoStore::FImpl::Write(FWorldMemo& N, bool bImport)
{
    if (N.Project.IsEmpty()) N.Project = Project;
    if (!N.Project.Equals(Project, ESearchCase::CaseSensitive) || N.Revision < 0 || N.Revision >= MAX_int32 - 1) return Fail(TEXT("project"));
    const int32 Previous = N.Revision;
    if (!bImport)
    {
        if (N.Id.IsEmpty()) N.Id = FWorldMemoStore::NewId();
        N.Body.TrimStartAndEndInline();
        N.UpdatedUtc = FDateTime::UtcNow().ToIso8601();
        if (N.CreatedUtc.IsEmpty()) N.CreatedUtc = N.UpdatedUtc;
        ++N.Revision;
    }
    else N.Revision = FMath::Max(1, Previous);
    FWorldMemo Checked;
    if (!WorldMemoJson::Read(WorldMemoJson::Write(N), Checked)) return Fail(TEXT("invalid"));
    // Migrated or explicitly staged files may predate the first engine connection.
    // Do not resolve a path supplied by an import until the record has passed validation.
    for (const FString& Image : N.Images)
    {
        const int64 Length = IFileManager::Get().FileSize(*(Path / Image));
        if (Length < 0) continue;
        if (Length > 32*1024*1024) return Fail(TEXT("image"));
        FSQLitePreparedStatement Media(DB, TEXT("INSERT INTO media(path,bytes) VALUES(?,?) "
            "ON CONFLICT(path) DO UPDATE SET bytes=excluded.bytes WHERE bytes<>excluded.bytes"));
        if (!Media.SetBindingValueByIndex(1,Image) || !Media.SetBindingValueByIndex(2,Length)
            || !Media.Execute()) return Fail(TEXT("media"));
    }
    const FString Payload = FWorldMemoStore::Encode(N);
    if (Payload.IsEmpty() || Payload.Len() > 524288) return Fail(TEXT("invalid"));
    const bool bUpdate = !bImport && Previous > 0;
    const TCHAR* SQL = bUpdate
        ? TEXT("UPDATE notes SET previous=payload,rev=?1,payload=?2,created=?3,updated=?4,category=?5,status=?6,"
            "tags=?7,map=?8,severity=?9,x=?10,y=?11,z=?12,search=?13 WHERE id=?14 AND rev=?15 AND trash=0")
        : TEXT("INSERT INTO notes(rev,payload,created,updated,category,status,tags,map,severity,x,y,z,search,id) "
            "VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?)");
    FSQLitePreparedStatement St(DB, SQL);
    const FVector P = N.InspectionOrigin();
    if (!St.SetBindingValueByIndex(1, N.Revision) || !St.SetBindingValueByIndex(2, Payload)
        || !St.SetBindingValueByIndex(3, N.CreatedUtc) || !St.SetBindingValueByIndex(4, N.UpdatedUtc)
        || !St.SetBindingValueByIndex(5, N.Category) || !St.SetBindingValueByIndex(6, N.Status)
        || !St.SetBindingValueByIndex(7, TEXT("\n") + FString::Join(N.Tags, TEXT("\n")).ToLower() + TEXT("\n"))
        || !St.SetBindingValueByIndex(8, N.Map) || !St.SetBindingValueByIndex(9, N.Severity)
        || !St.SetBindingValueByIndex(10, P.X) || !St.SetBindingValueByIndex(11, P.Y)
        || !St.SetBindingValueByIndex(12, P.Z) || !St.SetBindingValueByIndex(13, WorldMemoStorage::SearchText(N))
        || !St.SetBindingValueByIndex(14, N.Id) || (bUpdate && !St.SetBindingValueByIndex(15, Previous))
        || !St.Execute()) return Fail(TEXT("conflict"));
    FSQLitePreparedStatement Changed(DB, TEXT("SELECT changes()"));
    int32 Count = 0;
    if (Changed.Step() != EMemoStep::Row || !Changed.GetColumnValueByIndex(0, Count) || Count != 1)
        return Fail(TEXT("conflict"));
    return IndexMarker(N) || Fail(TEXT("marker-write"));
}

bool FWorldMemoStore::Put(FWorldMemo& Note)
{
    auto& I = *Impl;
    FScopeLock Guard(&I.Shared.Gate);
    I.Message.Reset();
    if (!I.bReady || !I.Sql(TEXT("BEGIN IMMEDIATE"))) return I.Fail(TEXT("busy"));
    FWorldMemo Copy = Note;
    if (!I.Finish(I.Write(Copy, false) && I.HasRoom(0))) return false;
    Note = MoveTemp(Copy);
    return true;
}

bool FWorldMemoStore::Find(const FString& Id, FWorldMemo& Note, bool bTrash)
{
    if (!Impl->bReady) return false;
    FScopeLock Guard(&Impl->Shared.Gate);
    FSQLitePreparedStatement Get(Impl->DB, TEXT("SELECT payload FROM notes WHERE id=? AND trash=?"));
    FString Payload;
    FWorldMemo Loaded;
    if (!Get.SetBindingValueByIndex(1, Id) || !Get.SetBindingValueByIndex(2, int32(bTrash))
        || Get.Step() != EMemoStep::Row || !Get.GetColumnValueByIndex(0, Payload) || !Decode(Payload, Loaded)
        || !Loaded.Project.Equals(Impl->Project, ESearchCase::CaseSensitive) || Loaded.Id != Id) return false;
    Note = MoveTemp(Loaded);
    return true;
}

bool FWorldMemoStore::Trash(const FWorldMemo& N, bool bRestore)
{
    auto& I = *Impl;
    if (!I.bReady || !N.Project.Equals(I.Project, ESearchCase::CaseSensitive)) return false;
    FScopeLock Guard(&I.Shared.Gate);
    FSQLitePreparedStatement St(I.DB, TEXT("UPDATE notes SET trash=? WHERE id=? AND rev=? AND trash=?"));
    if (!St.SetBindingValueByIndex(1, int32(!bRestore)) || !St.SetBindingValueByIndex(2, N.Id)
        || !St.SetBindingValueByIndex(3, N.Revision) || !St.SetBindingValueByIndex(4, int32(bRestore))
        || !St.Execute()) return I.Fail(TEXT("write"));
    FSQLitePreparedStatement Changed(I.DB, TEXT("SELECT changes()"));
    int32 Count = 0;
    return (Changed.Step() == EMemoStep::Row && Changed.GetColumnValueByIndex(0,Count) && Count == 1)
        || I.Fail(TEXT("conflict"));
}

bool FWorldMemoStore::Undo(const FWorldMemo& N)
{
    if (!Impl->bReady) return false;
    if (!N.Project.Equals(Impl->Project, ESearchCase::CaseSensitive)) return false;
    FWorldMemo Old;
    {
        FScopeLock Guard(&Impl->Shared.Gate);
        FSQLitePreparedStatement Get(Impl->DB, TEXT("SELECT previous FROM notes WHERE id=? AND rev=? AND trash=0"));
        FString Payload;
        if (!Get.SetBindingValueByIndex(1, N.Id) || !Get.SetBindingValueByIndex(2, N.Revision)
            || Get.Step() != EMemoStep::Row || !Get.GetColumnValueByIndex(0, Payload)
            || !Decode(Payload, Old) || Old.Id != N.Id) return false;
    }
    Old.Revision = N.Revision;
    return Put(Old);
}

bool FWorldMemoStore::Query(const FWorldMemoQuery& F, TArray<FWorldMemo>& Out, int32& Total)
{
    Total = 0;
    Out.Reset();
    auto& I = *Impl;
    if (!I.bReady || F.Origin.ContainsNaN()) return false;
    FString Where = TEXT(" FROM notes WHERE trash=?");
    TArray<FString> Args;
    auto Add = [&](const TCHAR* Clause, const FString& Value)
    {
        if (!Value.IsEmpty()) { Where += Clause; Args.Add(Value); }
    };
    Add(TEXT(" AND instr(search,?)>0"), F.Text.TrimStartAndEnd().ToLower());
    Add(TEXT(" AND category=?"), F.Category);
    if (!F.Tag.IsEmpty()) Add(TEXT(" AND instr(tags,?)>0"), TEXT("\n") + F.Tag.ToLower() + TEXT("\n"));
    Add(TEXT(" AND map=?"), F.Map);
    Add(TEXT(" AND status=?"), F.Status);
    if (F.bHideResolved) Where += TEXT(" AND status <> 'Resolved' COLLATE NOCASE");
    auto Bind = [&](FSQLitePreparedStatement& S)
    {
        if (!S.SetBindingValueByIndex(1, int32(F.bTrash))) return false;
        for (int32 A = 0; A < Args.Num(); ++A) if (!S.SetBindingValueByIndex(2 + A, Args[A])) return false;
        return true;
    };
    FScopeLock Guard(&I.Shared.Gate);
    FSQLitePreparedStatement Count(I.DB, *(TEXT("SELECT count(*)") + Where));
    if (!Bind(Count) || Count.Step() != EMemoStep::Row || !Count.GetColumnValueByIndex(0, Total)) return I.Fail(TEXT("query"));
    FString Sort = TEXT("updated DESC,id");
    if (F.Order == EWorldMemoOrder::Created) Sort = TEXT("created DESC,id");
    if (F.Order == EWorldMemoOrder::Severity) Sort = TEXT("severity DESC,updated DESC,id");
    if (F.Order == EWorldMemoOrder::Distance) Sort = TEXT("(x-?)*(x-?)+(y-?)*(y-?)+(z-?)*(z-?),id");
    FSQLitePreparedStatement Rows(I.DB, *(TEXT("SELECT payload") + Where + TEXT(" ORDER BY ") + Sort + TEXT(" LIMIT ? OFFSET ?")));
    if (!Bind(Rows)) return I.Fail(TEXT("query"));
    int32 Index = 2 + Args.Num();
    if (F.Order == EWorldMemoOrder::Distance)
        for (double V : {F.Origin.X, F.Origin.X, F.Origin.Y, F.Origin.Y, F.Origin.Z, F.Origin.Z})
            if (!Rows.SetBindingValueByIndex(Index++, V)) return false;
    if (!Rows.SetBindingValueByIndex(Index++, FMath::Clamp(F.Limit, 1, 500))
        || !Rows.SetBindingValueByIndex(Index, FMath::Max(F.Offset, 0))) return false;
    for (;;)
    {
        const auto State = Rows.Step();
        if (State == EMemoStep::Done) return true;
        FString Json;
        FWorldMemo N;
        if (State != EMemoStep::Row || !Rows.GetColumnValueByIndex(0, Json) || !Decode(Json, N)
            || N.Project != I.Project) return I.Fail(TEXT("payload"));
        Out.Add(MoveTemp(N));
    }
}

bool FWorldMemoStore::ListMaps(TArray<FString>& Maps)
{
    Maps.Reset();
    if (!Impl->bReady) return false;
    FScopeLock Guard(&Impl->Shared.Gate);
    FSQLitePreparedStatement Rows(Impl->DB, TEXT("SELECT DISTINCT map FROM notes WHERE map<>'' ORDER BY map"));
    for (;;)
    {
        const auto Result = Rows.Step();
        if (Result == EMemoStep::Done) return true;
        FString Name;
        if (Result != EMemoStep::Row || !Rows.GetColumnValueByIndex(0,Name) || Name.Len() > 1024)
            return Impl->Fail(TEXT("map"));
        Maps.Add(MoveTemp(Name));
    }
}

bool FWorldMemoStore::Backup(FString& File)
{
    if (!Impl->bReady) return false;
    File = Root() / TEXT("backups") / (NewId() + TEXT(".sqlite"));
    if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true)) return false;
    FScopeLock Guard(&Impl->Shared.Gate);
    FSQLitePreparedStatement Snapshot(Impl->DB, TEXT("VACUUM INTO ?"));
    FSQLiteDatabase Test;
    if (!Snapshot.SetBindingValueByIndex(1, File) || !Snapshot.Execute()
        || !Test.Open(*File, ESQLiteDatabaseOpenMode::ReadOnly)) return false;
    const bool bVerified = Test.PerformQuickIntegrityCheck();
    return Test.Close() && bVerified;
}

bool FWorldMemoStore::PutWithImage(FWorldMemo& Note, const FString& Relative, const TArray64<uint8>& Bytes)
{
    return WriteImage(Relative,Bytes,&Note);
}

bool FWorldMemoStore::SaveImage(const FString& Relative, const TArray64<uint8>& Bytes)
{
    return WriteImage(Relative,Bytes,nullptr);
}

bool FWorldMemoStore::WriteImage(const FString& Relative, const TArray64<uint8>& Bytes, FWorldMemo* Note)
{
    auto& I = *Impl;
    I.Message.Reset();
    if (!I.bReady || !ValidImage(Relative) || Bytes.Num() < 16 || Bytes.Num() > 32*1024*1024) return false;
    auto& FS = IFileManager::Get();
    const FString Target = I.Path / Relative;
    const FString Stage = Target + TEXT(".") + NewId() + TEXT(".part");
    if (!FS.MakeDirectory(*FPaths::GetPath(Target), true) || FS.FileExists(*Target)
        || !WorldMemoStorage::DiskRoom(I.Path, Bytes.Num())) return false;
    if (!FFileHelper::SaveArrayToFile(Bytes,*Stage,&FS,FILEWRITE_NoReplaceExisting)
        || FS.FileSize(*Stage) != Bytes.Num())
    {
        FS.Delete(*Stage, false, false, true);
        return I.Fail(TEXT("image"));
    }
    FWorldMemo Changed;
    if (Note)
    {
        Changed = *Note;
        Changed.Images.AddUnique(Relative);
    }
    FScopeLock Guard(&I.Shared.Gate);
    bool bMoved = false, bCommitted = false;
    if (I.Sql(TEXT("BEGIN IMMEDIATE")))
    {
        FSQLitePreparedStatement Row(I.DB,TEXT("INSERT INTO media(path,bytes) VALUES(?,?)"));
        const bool bValid = !FS.FileExists(*Target) && Row.SetBindingValueByIndex(1,Relative)
            && Row.SetBindingValueByIndex(2,int64(Bytes.Num())) && Row.Execute()
            && (!Note || I.Write(Changed,false)) && I.HasRoom(0);
        // Publish the immutable file first. An abrupt exit may leave an orphan, but
        // a committed note never points to a partially written capture.
        if (bValid) bMoved = FS.Move(*Target,*Stage,false,false,false,true);
        bCommitted = I.Finish(bMoved);
    }
    else I.Fail(TEXT("busy"));
    if (!bCommitted) FS.Delete(bMoved ? *Target : *Stage,false,false,true);
    else if (Note) *Note = MoveTemp(Changed);
    return bCommitted;
}

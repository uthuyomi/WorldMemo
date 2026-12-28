#pragma once

#include "CoreMinimal.h"
#include "WorldMemoTypes.h"

/** Compact marker projection in absolute Unreal centimetres. */
struct WORLDMEMORUNTIME_API FWorldMemoMarker
{
    FString Id;
    FString Category;
    FVector Position = FVector::ZeroVector;
};

/** One store per caller. Connections to the same file are serialized within this process. */
class WORLDMEMORUNTIME_API FWorldMemoStore
{
public:
    struct FImpl;
    FWorldMemoStore();
    ~FWorldMemoStore();
    FWorldMemoStore(const FWorldMemoStore&) = delete;
    FWorldMemoStore& operator=(const FWorldMemoStore&) = delete;

    static FString ProjectKey();
    static FString DefaultRoot();
    static FString NewId();
    static FString Encode(const FWorldMemo& Note);
    static bool Decode(const FString& Json, FWorldMemo& Note);
    static bool ValidImage(const FString& Relative);
    static FString Markdown(const FWorldMemo& Note);

    bool Open(const FString& Directory, const FString& Project, int32 QuotaMiB = 2048);
    bool OpenDefault();
    bool Put(FWorldMemo& Note);
    bool Find(const FString& Id, FWorldMemo& Note, bool bTrash = false);
    bool Query(const FWorldMemoQuery& Filter, TArray<FWorldMemo>& Out, int32& Total);
    /** Nearest non-trashed pins by hit point or fallback inspection origin, up to 500. */
    bool QueryMarkers(const FString& Map, const FVector& Eye, double RadiusCm, int32 Limit, bool bHideResolved,
        TArray<FWorldMemoMarker>& Out);
    bool ListMaps(TArray<FString>& Maps);
    bool Trash(const FWorldMemo& Note, bool bRestore = false);
    bool Undo(const FWorldMemo& Note);
    bool Backup(FString& File);
    /** Commit an image reference and the edited note together. No change to Note on failure. */
    bool PutWithImage(FWorldMemo& Note, const FString& Relative, const TArray64<uint8>& Bytes);
    bool SaveImage(const FString& Relative, const TArray64<uint8>& Bytes);
    bool Import(const FString& File, int32& Added, int32& Duplicates);
    bool Export(const TArray<FWorldMemo>& Notes, FString& Directory);
    FString Root() const;
    FString Error() const;

private:
    bool WriteImage(const FString& Relative, const TArray64<uint8>& Bytes, FWorldMemo* Note);
    TUniquePtr<FImpl> Impl;
};

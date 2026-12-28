#pragma once

#include "CoreMinimal.h"
#include "WorldMemoTypes.generated.h"

/** All positions are absolute UE centimetres (local origin added). Rotations use degrees. */
USTRUCT(BlueprintType)
struct WORLDMEMORUNTIME_API FWorldMemo
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Id;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    int32 Revision = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString CreatedUtc;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString UpdatedUtc;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Project;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Map;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString MapName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Level;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Body;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Category = TEXT("General");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Status = TEXT("Open");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    int32 Severity = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Assignee;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    TArray<FString> Tags;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Steps;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Target;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    bool bHasPlayer = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FVector Player = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FRotator PlayerRotation = FRotator::ZeroRotator;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    bool bHasCamera = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FVector Camera = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FRotator CameraRotation = FRotator::ZeroRotator;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    double Fov = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    bool bHasHit = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FVector Hit = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Actor;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Component;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Asset;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString EngineVersion;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString ProjectVersion;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Build;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    TArray<FString> Images;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString IssueUrl;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    TMap<FString, FString> Metadata;

    /** In a remote inspection the player remains behind at the departure point. */
    bool IsPreviewRecord() const { return Metadata.Contains(TEXT("worldmemo.previewOf")); }
    bool CanUsePlayerPosition() const { return bHasPlayer && !IsPreviewRecord(); }
    bool HasInspectionOrigin() const { return CanUsePlayerPosition() || bHasCamera; }
    FVector InspectionOrigin() const { return CanUsePlayerPosition() ? Player : Camera; }
};

UENUM(BlueprintType)
enum class EWorldMemoOrder : uint8 { Updated, Distance, Severity, Created };

USTRUCT(BlueprintType)
struct WORLDMEMORUNTIME_API FWorldMemoQuery
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Text;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Category;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Tag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Map;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FString Status;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    EWorldMemoOrder Order = EWorldMemoOrder::Updated;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    FVector Origin = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    int32 Offset = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    int32 Limit = 100;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    bool bTrash = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="WorldMemo")
    bool bHideResolved = false;
};

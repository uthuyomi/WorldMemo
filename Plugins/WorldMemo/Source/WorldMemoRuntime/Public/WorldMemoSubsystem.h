#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "WorldMemoTypes.h"
#include "WorldMemoSubsystem.generated.h"

class FWorldMemoSession;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWorldMemoSaved, const FWorldMemo&, Note);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWorldMemoTravelFinished, bool, Success, const FString&, Reason);

/** Get this from the owning local player. No replacement controller or HUD is required. */
UCLASS()
class WORLDMEMORUNTIME_API UWorldMemoSubsystem : public ULocalPlayerSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

    UPROPERTY(BlueprintAssignable, Category="WorldMemo")
    FWorldMemoSaved OnSaved;

    UPROPERTY(BlueprintAssignable, Category="WorldMemo")
    FWorldMemoTravelFinished OnTravelFinished;

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    bool OpenQuickMemo();

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    bool OpenNotebook();

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    void CloseNotebook();

    UFUNCTION(BlueprintPure, Category="WorldMemo")
    bool IsNotebookOpen() const;

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    void SetShortcutsEnabled(bool Enabled);

    /** At least one Slate paint completed after capture or the current page query. */
    UFUNCTION(BlueprintPure, Category="WorldMemo")
    bool IsNotebookReady() const;

    /** Snapshot now, even if text entry will be deferred. No image is taken by this method. */
    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    FWorldMemo Snapshot() const;

    /** Synchronous single edit. Use the returned revision for the next edit. */
    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    bool SaveMemo(UPARAM(ref) FWorldMemo& Note);

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    bool ReadMemo(const FString& Id, FWorldMemo& Note) const;

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    bool SearchMemos(const FWorldMemoQuery& Filter, TArray<FWorldMemo>& Notes, int32& Total) const;

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    bool DeleteMemo(const FWorldMemo& Note, bool Restore = false);

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    bool ExportMemos(const TArray<FWorldMemo>& Notes, FString& Directory) const;

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    bool ImportMemos(const FString& JsonFile, int32& Added, int32& Duplicates);

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    bool SetMarkersVisible(bool Visible);

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    bool InspectMarker();

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    bool NavigateToMemo(const FString& Id);

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    void ClearNavigation();

    /** Returns whether the request started. Observe OnTravelFinished for the result. */
    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    bool Revisit(const FString& Id, bool CameraOnly = false);

    UFUNCTION(BlueprintCallable, Category="WorldMemo")
    void EndCameraPreview();

private:
    TSharedPtr<FWorldMemoSession> Session;
};

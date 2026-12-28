#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"
#include "WorldMemoSettings.generated.h"

UENUM()
enum class EWorldMemoLanguage : uint8 { System, English, Japanese };

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="WorldMemo"))
class WORLDMEMORUNTIME_API UWorldMemoSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UWorldMemoSettings();
    virtual FName GetCategoryName() const override { return TEXT("Plugins"); }
    bool Active() const;

    UPROPERTY(Config, EditAnywhere, Category="General")
    bool bEnabled = true;

    /** Shipping is inert by default. Enabling permits local notes, never teleportation. */
    UPROPERTY(Config, EditAnywhere, Category="General")
    bool bShippingNotes = false;

    UPROPERTY(Config, EditAnywhere, Category="General")
    bool bAllowTravel = false;

    UPROPERTY(Config, EditAnywhere, Category="General")
    bool bPauseWhileWriting = true;

    UPROPERTY(Config, EditAnywhere, Category="Input")
    bool bShortcuts = true;

    UPROPERTY(Config, EditAnywhere, Category="Input")
    FKey QuickKey;

    UPROPERTY(Config, EditAnywhere, Category="Input")
    FKey ListKey;

    UPROPERTY(Config, EditAnywhere, Category="Input")
    FKey MarkerKey;

    UPROPERTY(Config, EditAnywhere, Category="Input")
    FKey InspectKey;

    UPROPERTY(Config, EditAnywhere, Category="Display")
    EWorldMemoLanguage Language = EWorldMemoLanguage::System;

    UPROPERTY(Config, EditAnywhere, Category="Display")
    bool bLightTheme = false;

    UPROPERTY(Config, EditAnywhere, Category="Display")
    TArray<FString> Categories;

    UPROPERTY(Config, EditAnywhere, Category="Display", meta=(ClampMin="1", ClampMax="10000"))
    float MarkerRangeMetres = 150;

    UPROPERTY(Config, EditAnywhere, Category="Display", meta=(ClampMin="1", ClampMax="128"))
    int32 MarkerLimit = 32;

    UPROPERTY(Config, EditAnywhere, Category="Display")
    bool bHideResolved = true;

    UPROPERTY(Config, EditAnywhere, Category="Capture")
    bool bAutoCapture = true;

    /** Include Slate inside the game viewport. Native HUD Canvas may appear in either mode. */
    UPROPERTY(Config, EditAnywhere, Category="Capture")
    bool bIncludeUI = false;

    /** Longest edge in pixels, never upscaled. Zero preserves the original dimensions. */
    UPROPERTY(Config, EditAnywhere, Category="Capture", meta=(ClampMin="0", ClampMax="8192"))
    int32 MaxImageEdge = 1920;

    UPROPERTY(Config, EditAnywhere, Category="Capture")
    bool bUseJpeg = false;

    UPROPERTY(Config, EditAnywhere, Category="Capture", meta=(ClampMin="1", ClampMax="100"))
    int32 JpegQuality = 90;

    /** Base directory. Empty uses ProjectSavedDir/WorldMemo. */
    UPROPERTY(Config, EditAnywhere, Category="Storage")
    FDirectoryPath StorageRoot;

    /** Stable namespace shared across builds. Use letters, digits, hyphen or underscore. */
    UPROPERTY(Config, EditAnywhere, Category="Storage")
    FString ProjectKey;

    UPROPERTY(Config, EditAnywhere, Category="Storage", meta=(ClampMin="8", ClampMax="65536"))
    int32 QuotaMiB = 2048;

    UPROPERTY(Config, EditAnywhere, Category="General")
    FString BuildLabel;
};

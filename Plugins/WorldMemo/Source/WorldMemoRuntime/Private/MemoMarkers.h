#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SLeafWidget.h"
#include "WorldMemoStore.h"

class APlayerController;

class SMemoMarkers : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SMemoMarkers) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&, APlayerController* InController);
    void Refresh();
    void ShowPins(bool bVisible);
    void Guide(const FWorldMemo* Note);
    FString Closest() const { return Selected; }
    bool Pins() const { return bPins; }
    bool Active() const { return bPins || Goal.IsSet(); }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1,1); }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&,
        int32, const FWidgetStyle&, bool) const override;

private:
    TWeakObjectPtr<APlayerController> PC;
    TArray<FWorldMemoMarker> Records;
    TOptional<FWorldMemo> Goal;
    bool bPins = false;
    int32 Request = 0;
    mutable FString Selected;
    FString LoadedMap;
    FSlateRoundedBoxBrush Round{FLinearColor::White,7.f};
};

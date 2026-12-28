#include "MemoMarkers.h"
#include "MemoCapture.h"
#include "WorldMemoSettings.h"
#include "WorldMemoStore.h"
#include "WorldMemoWidgets.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

void SMemoMarkers::Construct(const FArguments&, APlayerController* InController)
{
    PC = InController;
    SetVisibility(EVisibility::HitTestInvisible);
    SetCanTick(false);
    ForceVolatile(true);
}

void SMemoMarkers::ShowPins(bool bVisible)
{
    bPins = bVisible;
    Refresh();
}

void SMemoMarkers::Guide(const FWorldMemo* Note)
{
    if (Note) Goal = *Note;
    else Goal.Reset();
}

void SMemoMarkers::Refresh()
{
    Records.Reset();
    Selected.Reset();
    if (!bPins || !PC.IsValid()) return;
    FVector Here;
    FRotator Facing;
    PC->GetPlayerViewPoint(Here, Facing);
    auto* World = PC->GetWorld();
    Last = FMemoCapture::Absolute(World, Here);
    LoadedMap = FMemoCapture::Package(World, World);
    FWorldMemoQuery Q;
    Q.Order = EWorldMemoOrder::Distance;
    Q.Map = LoadedMap;
    Q.Origin = Last;
    Q.Limit = FMath::Clamp(GetDefault<UWorldMemoSettings>()->MarkerLimit * 2, 1, 256);
    FWorldMemoStore Store;
    int32 Total;
    if (Store.OpenDefault()) Store.Query(Q, Records, Total);
}

int32 SMemoMarkers::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&,
    FSlateWindowElementList& Elements, int32 Z, const FWidgetStyle&, bool) const
{
    Selected.Reset();
    if (!PC.IsValid()) return Z;
    auto* World = PC->GetWorld();
    FVector Eye;
    FRotator Facing;
    PC->GetPlayerViewPoint(Eye, Facing);
    const FVector Camera = FMemoCapture::Absolute(World, Eye);
    const FVector2D Size = G.GetLocalSize();
    int32 X, Y;
    PC->GetViewportSize(X, Y);
    if (X < 1 || Y < 1) return Z;
    const auto* Settings = GetDefault<UWorldMemoSettings>();
    const auto Font = FCoreStyle::GetDefaultFontStyle("Bold", 10);
    auto Text = [&](FVector2D P, const FString& Label, FLinearColor Accent, float Width)
    {
        const auto Geo = G.ToPaintGeometry(FVector2f(Width,25), FSlateLayoutTransform(FVector2f(P)));
        FSlateDrawElement::MakeBox(Elements, Z, Geo, FCoreStyle::Get().GetBrush("WhiteBrush"),
            ESlateDrawEffect::None, FLinearColor(.008f,.018f,.036f,.94f));
        FSlateDrawElement::MakeBox(Elements, Z+1, G.ToPaintGeometry(FVector2f(4,25), FSlateLayoutTransform(FVector2f(P))),
            FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Accent);
        FSlateDrawElement::MakeText(Elements, Z+2, G.ToPaintGeometry(FVector2f(Width,25),
            FSlateLayoutTransform(FVector2f(P+FVector2D(10,4)))), Label, Font, ESlateDrawEffect::None, FLinearColor::White);
    };
    double Nearest = DBL_MAX;
    int32 Count = 0;
    TArray<FVector2D> Placed;
    for (const auto& N : Records)
    {
        if (Count >= FMath::Clamp(Settings->MarkerLimit,1,128)) break;
        if ((Settings->bHideResolved && N.Status == TEXT("Resolved")) || (!N.bHasHit && !N.bHasPlayer && !N.bHasCamera)) continue;
        const FVector Target = N.bHasHit ? N.Hit : N.bHasPlayer ? N.Player : N.Camera;
        const double Distance = FVector::Distance(Camera,Target)*.01;
        if (Distance > Settings->MarkerRangeMetres) continue;
        FVector2D P;
        if (!PC->ProjectWorldLocationToScreen(FMemoCapture::Local(World,Target), P)) continue;
        P = P * Size / FVector2D(X,Y);
        if (P.X < 0 || P.X > Size.X || P.Y < 0 || P.Y > Size.Y) continue;
        if (Placed.ContainsByPredicate([&](FVector2D V){return FMath::Abs(P.X-V.X)<150 && FMath::Abs(P.Y-V.Y)<28;})) continue;
        Placed.Add(P);
        ++Count;
        const double Delta = (P-Size*.5).SizeSquared();
        if (Delta < Nearest) { Nearest = Delta; Selected = N.Id; }
        const auto Tint = FLinearColor::MakeFromHSV8(uint8(GetTypeHash(N.Category)),160,255);
        Text(P-FVector2D(70,26), FString::Printf(TEXT("%s  %.0f m"), *WorldMemoWidgets::Label(N.Category).Left(12), Distance), Tint, 150);
    }
    if (Goal.IsSet())
    {
        const FVector D = (Goal->bHasPlayer ? Goal->Player : Goal->Camera) - Camera;
        const double Angle = FRotator::NormalizeAxis(D.Rotation().Yaw-Facing.Yaw);
        const FString Word = FMath::Abs(Angle) < 6 ? TEXT("^") : Angle < 0 ? TEXT("<<") : TEXT(">>");
        Text({Size.X*.5-103,32}, FString::Printf(TEXT("%s   %.1f m    %.0f°    Z %+.1f m"),
            *Word, D.Size()*.01, FMath::Abs(Angle), D.Z*.01), FLinearColor(.15f,.92f,.65f), 206);
    }
    return Z + 2;
}

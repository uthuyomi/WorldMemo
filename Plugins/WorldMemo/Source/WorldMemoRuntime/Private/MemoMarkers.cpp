#include "MemoMarkers.h"
#include "MemoCapture.h"
#include "MemoTasks.h"
#include "WorldMemoSettings.h"
#include "WorldMemoStore.h"
#include "WorldMemoWidgets.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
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
    const int32 Ticket = ++Request;
    if (!bPins || !PC.IsValid())
    {
        Records.Reset();
        Selected.Reset();
        return;
    }
    FVector Here;
    FRotator Facing;
    PC->GetPlayerViewPoint(Here, Facing);
    auto* World = PC->GetWorld();
    FWorldMemoQuery Q;
    Q.Map = FMemoCapture::Package(World, World);
    if (LoadedMap != Q.Map) { Records.Reset(); Selected.Reset(); }
    LoadedMap = Q.Map;
    Q.Origin = FMemoCapture::Absolute(World, Here);
    const auto* Settings = GetDefault<UWorldMemoSettings>();
    Q.Limit = FMath::Clamp(Settings->MarkerLimit,1,128) * 3;
    Q.bHideResolved = Settings->bHideResolved;
    auto Candidates = MakeShared<TArray<FWorldMemoMarker>>();
    const double RadiusCm = Settings->MarkerRangeMetres*100.;
    MemoTasks::Run([Candidates,Q,RadiusCm,Loc=FMemoLocation::Current()]()
    {
        FWorldMemoStore Store;
        if (Loc.Connect(Store) && !Store.QueryMarkers(Q.Map,Q.Origin,RadiusCm,Q.Limit,Q.bHideResolved,*Candidates))
            Candidates->Reset();
    }, [Weak=SharedThis(this).ToWeakPtr(),Ticket,Candidates]()
    {
        if (auto Self=Weak.Pin(); Self && Self->Request==Ticket)
        {
            Self->Records = MoveTemp(*Candidates);
            Self->Selected.Reset();
        }
    });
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
    const auto Font = FCoreStyle::GetDefaultFontStyle("Bold", 12);
    const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const FLinearColor Back(.007f,.017f,.032f,.95f);
    constexpr double Height = 34.;
    TArray<FBox2D,TInlineAllocator<32>> Placed;
    auto Box = [&](int32 Layer, const FVector2D& P, float Width, float H, FLinearColor Color)
    {
        FSlateDrawElement::MakeBox(Elements,Layer,
            G.ToPaintGeometry(FVector2f(Width,H),FSlateLayoutTransform(FVector2f(P))),&Round,
            ESlateDrawEffect::None, Color);
    };
    auto Label = [&](FVector2D Centre, const FString& Value, FLinearColor Accent)
    {
        const float LayoutScale = FMath::Max(.1f,G.GetAccumulatedLayoutTransform().GetScale());
        const FVector2D TextSize = FVector2D(Measure->Measure(FStringView(Value),Font,LayoutScale))/LayoutScale;
        const double Width = TextSize.X + 46.;
        const FVector2D P(FMath::Clamp(Centre.X-Width*.5,0.,FMath::Max(0.,Size.X-Width)),
            FMath::Clamp(Centre.Y-Height,0.,FMath::Max(0.,Size.Y-Height)));
        const FBox2D Bounds(P-FVector2D(4,4),P+FVector2D(Width+4,Height+4));
        if (Placed.ContainsByPredicate([&](const FBox2D& Occupied){return Bounds.Intersect(Occupied);})) return false;
        Placed.Add(Bounds);
        Box(Z,P,Width,Height,Back);
        Box(Z+1,P+FVector2D(11,12),10,10,Accent);
        FSlateDrawElement::MakeText(Elements,Z+2,G.ToPaintGeometry(FVector2f(TextSize),
            FSlateLayoutTransform(FVector2f(P+FVector2D(28,(Height-TextSize.Y)*.5)))),Value,Font,
            ESlateDrawEffect::None,FLinearColor::White);
        return true;
    };
    if (Goal.IsSet())
    {
        const bool JP = WorldMemoWidgets::Japanese();
        const FVector D = Goal->InspectionOrigin()-Camera;
        const double Angle = FRotator::NormalizeAxis(D.Rotation().Yaw-Facing.Yaw);
        const TCHAR* Turn = FMath::Abs(Angle)<6. ? (JP ? TEXT("正面") : TEXT("Ahead"))
            : Angle<0. ? (JP ? TEXT("左") : TEXT("Left")) : (JP ? TEXT("右") : TEXT("Right"));
        FString Cue;
        if (D.Size()<50.) Cue = JP ? TEXT("記録位置に到着") : TEXT("At the recorded position");
        else
        {
            const FString Direction = D.Size2D()<10. ? (JP ? TEXT("同じ水平位置") : TEXT("Same XY"))
                : FString::Printf(TEXT("%s %.0f°"),Turn,FMath::Abs(Angle));
            Cue = FString::Printf(TEXT("%s   %.1f m    /    %s    /    Z %+.1f m"),
                JP ? TEXT("記録位置") : TEXT("To note"),D.Size()*.01,*Direction,D.Z*.01);
        }
        Label({Size.X*.5,65},Cue,FLinearColor(.15f,.92f,.65f));
    }
    double Nearest = DBL_MAX;
    int32 Count = 0;
    for (const auto& N : Records)
    {
        if (Count >= FMath::Clamp(Settings->MarkerLimit,1,128)) break;
        const FVector Target = N.Position;
        const double Distance = FVector::Distance(Camera,Target)*.01;
        if (Distance > Settings->MarkerRangeMetres) continue;
        FVector2D P;
        if (!PC->ProjectWorldLocationToScreen(FMemoCapture::Local(World,Target), P)) continue;
        P = P * Size / FVector2D(X,Y);
        if (P.X < 0 || P.X > Size.X || P.Y < 0 || P.Y > Size.Y) continue;
        const auto Tint = FLinearColor::MakeFromHSV8(uint8(GetTypeHash(N.Category)),160,255);
        const FString Category = WorldMemoWidgets::Label(N.Category);
        const FString Title = Category.IsEmpty() ? WorldMemoWidgets::Label(TEXT("General")) : Category.Left(18);
        const FString Value = FString::Printf(TEXT("%s   /   %.0f m"),*Title,Distance);
        const double Offset = P.Y>Height+12. ? -11. : Height+11.;
        if (!Label(P+FVector2D(0,Offset),Value,Tint)) continue;
        Box(Z,P-FVector2D(7,7),14,14,Back);
        Box(Z+1,P-FVector2D(4,4),8,8,Tint);
        ++Count;
        const double Delta = (P-Size*.5).SizeSquared();
        if (Delta < Nearest) { Nearest = Delta; Selected = N.Id; }
    }
    return Z + 2;
}

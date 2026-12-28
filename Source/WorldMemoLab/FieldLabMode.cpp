#include "FieldLabMode.h"
#include "FieldLabCheck.h"
#include "Modules/ModuleManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, WorldMemoLab, "WorldMemoLab");

AFieldLabMode::AFieldLabMode()
{
    DefaultPawnClass = ADefaultPawn::StaticClass();
    Cube = ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube")).Object;
    Cylinder = ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")).Object;
    Sphere = ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere")).Object;
    Paint = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")).Object;
}

void AFieldLabMode::InitGame(const FString& Map, const FString& Options, FString& Error)
{
    Super::InitGame(Map, Options, Error);
    CourtStart = GetWorld()->SpawnActor<APlayerStart>(FVector(-980, 0, 155), FRotator(0, 0, 0));
}

AActor* AFieldLabMode::ChoosePlayerStart_Implementation(AController* Player)
{
    return IsValid(CourtStart) ? CourtStart.Get() : Super::ChoosePlayerStart_Implementation(Player);
}

void AFieldLabMode::StartPlay()
{
    UWorld* W = GetWorld();
    auto* Sun = W->SpawnActor<ADirectionalLight>();
    auto* Key = CastChecked<UDirectionalLightComponent>(Sun->GetLightComponent());
    Key->SetMobility(EComponentMobility::Movable);
    Sun->SetActorRotation(FRotator(-38, 48, 0));
    Key->SetIntensity(4.7f);
    Key->SetLightColor(FLinearColor(1.f, .9f, .77f));
    Key->SetAtmosphereSunLight(true);

    auto* Sky = W->SpawnActor<AActor>();
    auto* Air = NewObject<USkyAtmosphereComponent>(Sky);
    Sky->SetRootComponent(Air);
    Air->RegisterComponent();
    auto* Fill = W->SpawnActor<ASkyLight>()->GetLightComponent();
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetIntensity(1.15f);
    Fill->SetLowerHemisphereColor(FLinearColor(.34f, .33f, .32f));
    Fill->RecaptureSky();

    // An original sculpture court. All geometry exists only in this play session.
    const FColor Chalk(239,228,204), Sand(204,183,151), Clay(202,81,46), Ink(34,54,67),
        Sea(41,161,173), Grass(63,129,102), Sunlit(158,182,91), Brass(245,176,55);
    int32 Serial = 0;
    TMap<FColor, UMaterialInstanceDynamic*> Palette;
    auto Shape = [&](const TCHAR* Label, UStaticMesh* Mesh, FVector P, FVector Size,
        FColor Color, FRotator R = FRotator::ZeroRotator)
    {
        FActorSpawnParameters Params;
        Params.Name = FName(*FString::Printf(TEXT("Lab_%s_%03d"), Label, ++Serial));
        Params.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Requested;
        auto* A = W->SpawnActor<AStaticMeshActor>(P, R, Params);
        auto* M = A->GetStaticMeshComponent();
        M->SetMobility(EComponentMobility::Movable);
        M->SetStaticMesh(Mesh);
        M->SetWorldScale3D(Size / 100.0);
        auto*& Mat = Palette.FindOrAdd(Color);
        if (!Mat)
        {
            Mat = UMaterialInstanceDynamic::Create(Paint, this);
            Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(Color));
        }
        M->SetMaterial(0, Mat);
    };
    Shape(TEXT("Sea"), Cube, {0,0,-95}, {65000,65000,24}, Sea);
    Shape(TEXT("Pier"), Cube, {-750,0,-62}, {1700,570,124}, Sand);
    for (int I=0; I<11; ++I)
        Shape(TEXT("Paving"), Cube, {-1530.0+I*150,0,1}, {147,540,2}, Chalk);
    Shape(TEXT("Plaza"), Cylinder, {580,0,-60}, {1390,1390,125}, Chalk);
    Shape(TEXT("Base"), Cylinder, {530,0,24}, {360,360,45}, Ink);
    Shape(TEXT("BaseRim"), Cylinder, {530,0,48}, {320,320,9}, Brass);
    Shape(TEXT("Stone"), Cube, {530,0,176}, {160,164,205}, Clay, {11,36,15});
    Shape(TEXT("Orb"), Sphere, {520,0,365}, {151,151,151}, Brass);
    for (int Side : {-1,1})
    {
        const double S = double(Side);
        Shape(TEXT("Walkway"), Cube, {350,S*730,-60}, {2350,550,124}, Sand);
        Shape(TEXT("Colonnade"), Cube, {480,S*835,548}, {2040,330,55}, Side > 0 ? Clay : Chalk);
        Shape(TEXT("Fascia"), Cube, {480,S*835,584}, {2110,385,20}, Ink);
        for (int I=0; I<8; ++I)
        {
            const double X = -450.0+I*265;
            Shape(TEXT("Pillar"), Cube, {X,S*790,260}, {59,75,525}, Chalk);
            Shape(TEXT("Footing"), Cube, {X,S*790,27}, {79,95,54}, Clay);
        }
        for (int I=0; I<6; ++I)
        {
            const double X = -680.0+I*390, Y = S * (570.0+(I%2)*52);
            Shape(TEXT("Planter"), Cylinder, {X,Y,38}, {142,142,76}, Ink);
            Shape(TEXT("Trunk"), Cylinder, {X,Y,156}, {24,24,180}, Clay);
            Shape(TEXT("Crown"), Sphere, {X,Y,300.0+I*9}, {158,158,257.0+I*19}, I%2 ? Grass : Sunlit);
        }
        for (int I=0; I<6; ++I)
        {
            const double X = -1450.0+I*230;
            Shape(TEXT("Bollard"), Cylinder, {X,S*269,37}, {22,22,74}, Ink);
            Shape(TEXT("Cap"), Cylinder, {X,S*269,77}, {22,22,9}, Brass);
        }
        Shape(TEXT("Beacon"), Cube, {1550,S*920,460}, {450,430,1060}, Side>0 ? Sand : Clay);
        for (int I=0; I<4; ++I)
            Shape(TEXT("Slit"), Cube, {1322,S*920,665.0+I*65}, {15,238,24}, Ink);
    }
    FRandomStream Random(2311);
    for (int I=0; I<32; ++I)
    {
        const double Y = (I-16.0)*570;
        Shape(TEXT("Cliff"), Cube, {Random.FRandRange(4200.f,6800.f),Y,-350},
            {1300,900,Random.FRandRange(1400.f,3500.f)}, I%2 ? Grass : Ink,
            {Random.FRandRange(-15.f,15.f),21,Random.FRandRange(-26.f,26.f)});
    }
    Super::StartPlay();
#if !UE_BUILD_SHIPPING
    RunFieldLabChecks(W);
#endif
}

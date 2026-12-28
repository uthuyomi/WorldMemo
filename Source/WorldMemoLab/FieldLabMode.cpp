#include "FieldLabMode.h"
#include "FieldLabCheck.h"
#include "Modules/ModuleManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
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

void AFieldLabMode::RestartPlayer(AController* NewPlayer)
{
    Super::RestartPlayer(NewPlayer);
    // The flying pawn's editor sphere is also visible from an external viewpoint.
    // Hide this sample mesh only. Leave collision, movement and host projects alone.
    if (auto* Fly = NewPlayer ? Cast<ADefaultPawn>(NewPlayer->GetPawn()) : nullptr)
        if (auto* Mesh = Fly->GetMeshComponent()) Mesh->SetHiddenInGame(true);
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

    auto* Haze = W->SpawnActor<AActor>();
    auto* Fog = NewObject<UExponentialHeightFogComponent>(Haze);
    Haze->SetRootComponent(Fog);
    Fog->SetMobility(EComponentMobility::Movable);
    Fog->RegisterComponent();
    Fog->SetFogDensity(.047f);
    Fog->SetFogHeightFalloff(.105f);
    Fog->SetStartDistance(1350.f);
    Fog->SetFogInscatteringColor(FLinearColor(.38f,.61f,.76f));
    Fog->SetFogMaxOpacity(.85f);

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
    Shape(TEXT("Orb"), Sphere, {520,0,405}, {145,145,145}, Brass);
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
    // Finishing details use instances rather than one actor per trim piece.
    auto* Ornaments = W->SpawnActor<AActor>();
    auto* Pivot = NewObject<USceneComponent>(Ornaments);
    Ornaments->SetRootComponent(Pivot);
    Pivot->RegisterComponent();
    TMap<FColor,UInstancedStaticMeshComponent*> Batches;
    auto Inlay = [&](FVector P, FVector Size, FColor Color, FRotator R=FRotator::ZeroRotator)
    {
        auto*& Batch = Batches.FindOrAdd(Color);
        if (!Batch)
        {
            Batch = NewObject<UInstancedStaticMeshComponent>(Ornaments);
            Batch->SetMobility(EComponentMobility::Movable);
            Batch->SetupAttachment(Pivot);
            Batch->SetStaticMesh(Cube);
            auto* Material = UMaterialInstanceDynamic::Create(Paint,Ornaments);
            Material->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(Color));
            Batch->SetMaterial(0,Material);
            Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Batch->SetCanEverAffectNavigation(false);
            Batch->RegisterComponent();
        }
        Batch->AddInstance(FTransform(R,P,Size/100.0));
    };
    const FColor Ochre(220,137,45), Pine(15,87,88), Pale(247,213,152);
    // A sun dial with two sweeping inlaid curves behind the central sculpture.
    for (int I=-24;I<=24;++I)
    {
        const double Angle=I*6., A=FMath::DegreesToRadians(Angle);
        const FVector Out(0,FMath::Sin(A),FMath::Cos(A));
        const FRotator R(0,0,Angle);
        Inlay(FVector(690,0,299)+Out*236.,{23,26,21},Pine,R);
        Inlay(FVector(676,0,299)+Out*240.,{7,26.5,6.5},Brass,R);
        Inlay(FVector(677,0,299)+Out*226.,{5,24.5,4.5},Chalk,R);
        if (I%3==0) Inlay(FVector(689,0,299)+Out*268.,{18,9,I%6==0?40.:21.},Ochre,R);
    }
    for (int Side : {-1,1})
    {
        const double S=double(Side);
        Inlay({690,139*S,55},{32,22,111},Pine);
        Inlay({678,139*S,55},{11,8,111},Brass);
        Inlay({-790,245*S,2.6},{1610,13,.8},Pine);
        Inlay({-790,229*S,2.6},{1610,5,.8},Ochre);
        Inlay({-790,266*S,2.6},{1610,5,.8},Brass);
        for(int I=0;I<10;++I)
        {
            const double X=-1380.+I*150.;
            Inlay({X,192*S,2.65},{19,19,1.},Ochre,{0,45,0});
            Inlay({X,192*S,3.2},{9,9,.5},Pine,{0,45,0});
        }
        for(int I=0;I<6;++I)
        {
            const double X=-680.+I*390, Y=S*(570.+(I%2)*52.);
            Shape(TEXT("Rim"), Cylinder,{X,Y,71.},{148,148,9},Ochre);
            Shape(TEXT("Soil"), Cylinder,{X,Y,78.},{139,139,5},Grass);
            Shape(TEXT("Bough"), Sphere,{X+37,Y-22*S,244.+I*9},{111,108,158},I%2 ? Sunlit : Grass,{8,0,-17*S});
            Inlay({X+32,Y-24*S,158.},{11,12,147},Clay,{19,0,0});
        }
        for(int I=0;I<8;++I)
        {
            const double X=-450.+I*265;
            Inlay({X,S*790,62},{87,98,15},Pine);
            Inlay({X,S*790,75},{71,84,9},Brass);
            Inlay({X,S*790,500},{88,101,37},Pine);
            Inlay({X,S*790,478},{82,96,10},Ochre);
            Inlay({X-30,S*790,269},{3,18,365},Pale);
            Inlay({X-31,S*790,417},{4,12,12},Pine,{0,0,45});
        }
        Inlay({480,S*668,543},{2042,8,11},Brass);
        Inlay({480,S*667,569},{2042,8,8},Pine);
        for(int I=0;I<38;++I) Inlay({-515.+I*54,S*666,542},{8,9,12},Pine);
        // Recessed stripes and a stepped roof on the far towers.
        Inlay({1550,S*920,996},{505,482,26},Pine);
        Inlay({1550,S*920,1019},{421,412,19},Ochre);
        Inlay({1550,S*920,1040},{373,371,28},Chalk);
        Inlay({1550,S*920,1066},{310,321,36},Pine);
        Inlay({1550,S*920,1146},{24,24,158},Brass);
        for (int I=0;I<9;++I) Inlay({1323,S*920+(I-4)*31,361},{9,12,486},Pine);
        for(int I=0;I<6;++I)
        {
            double X=-1450.+I*230.;
            Inlay({X,S*255.,43},{10,8,42},Pale);
            if (I<5) Inlay({X+115,S*269.,54},{230,4,4},Brass);
        }
    }
    FRandomStream Random(2311);
    for (int I=0; I<32; ++I)
    {
        const double Y = (I-16.0)*570;
        Shape(TEXT("Cliff"), Cube, {Random.FRandRange(4200.f,6800.f),Y,-350},
            {1300,900,Random.FRandRange(1400.f,3500.f)}, I%2 ? Grass : Ink,
            {Random.FRandRange(-15.f,15.f),21,Random.FRandRange(-26.f,26.f)});
    }
    for (int I=0; I<14; ++I)
    {
        const double Y = (I-7.0)*1430;
        Shape(TEXT("Range"),Cube,{Random.FRandRange(9150.f,11350.f),Y,-1650},
            {2750,3130,Random.FRandRange(5800.f,9900.f)},FColor(113,151,161),
            {Random.FRandRange(-17.f,19.f),17,Random.FRandRange(-31.f,37.f)});
    }
    Super::StartPlay();
    RunFieldLabChecks(W);
}

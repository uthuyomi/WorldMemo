#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FieldLabMode.generated.h"

/** The host deliberately keeps the engine's stock flying pawn and player controller. */
UCLASS()
class AFieldLabMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AFieldLabMode();
    virtual void InitGame(const FString& Map, const FString& Options, FString& Error) override;
    virtual void RestartPlayer(AController* NewPlayer) override;
    virtual void StartPlay() override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

private:
    UPROPERTY()
    TObjectPtr<AActor> CourtStart;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Cube;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Cylinder;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Sphere;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> Paint;
};

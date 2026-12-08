// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/GameModeBase.h>
#include "ROPGameModeBase.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API AROPGameModeBase : public AGameModeBase
{
	GENERATED_BODY()
	
public:
    AROPGameModeBase();

private:
    virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = TEXT("")) override;
    virtual void HandleSeamlessTravelPlayer(AController*& C) override;
    virtual void PostSeamlessTravel() override;
    virtual void StartToLeaveMap() override;
};

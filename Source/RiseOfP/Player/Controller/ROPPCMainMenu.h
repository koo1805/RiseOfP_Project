// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/PlayerController.h>
#include "ROPPCMainMenu.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API AROPPCMainMenu : public APlayerController
{
	GENERATED_BODY()

private:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
public:
    /* 입력받은 주소로 데디케이티드 서버 접속을 요청한다. */
    UFUNCTION(BlueprintCallable, Category = "Network")
    bool ConnectToServer(const FString& HostAddress, int32 Port, const FString& PlayerName);
};

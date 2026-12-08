// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/GameInstance.h>
#include "ROPGameInstance.generated.h"

class UROPWidgetLoading;

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
    /* 로딩 스크린 표시 */
    void ShowLoadingScreen();

private:
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading")
    TSubclassOf<UROPWidgetLoading> LoadingScreenWidgetClass;
};

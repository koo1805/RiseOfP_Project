// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/HUD.h>
#include "ROPHUDMainMenu.generated.h"

class UROPWidgetMainMenu;

/**
 * 
 */
UCLASS()
class RISEOFP_API AROPHUDMainMenu : public AHUD
{
	GENERATED_BODY()
	
protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY()
    TObjectPtr<UROPWidgetMainMenu> MainMenuWidget;

private:
    UPROPERTY(EditAnywhere)
    TSubclassOf<UROPWidgetMainMenu> MainMenuWidgetClass;



};

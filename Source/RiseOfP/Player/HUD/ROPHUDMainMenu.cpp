// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPHUDMainMenu.h"
#include <UI/Widget/MainMenu/ROPWidgetMainMenu.h>
#include <GlobalDefines/ROPLogDefines.h>

void AROPHUDMainMenu::BeginPlay()
{
    Super::BeginPlay();

    MainMenuWidget = CreateWidget<UROPWidgetMainMenu>(GetWorld(), MainMenuWidgetClass);
    checkf(MainMenuWidget, TEXT("[%s] - Invalid MainMenuWidget"), LOG_CALLINFO);
    MainMenuWidget->AddToViewport();
}

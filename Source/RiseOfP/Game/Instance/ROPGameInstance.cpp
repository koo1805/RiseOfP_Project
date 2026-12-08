// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGameInstance.h"
#include <UI/Widget/Loading/ROPWidgetLoading.h>

void UROPGameInstance::ShowLoadingScreen()
{
    if (IsDedicatedServerInstance())
    {
        return;
    }

    if (!LoadingScreenWidgetClass)
    {
        return;
    }

    //Loading Widget 생성 및 표시
    UROPWidgetLoading* LoadingScreenWidget = CreateWidget<UROPWidgetLoading>(this, LoadingScreenWidgetClass);
    if (LoadingScreenWidget)
    {
        LoadingScreenWidget->AddToViewport(1000);
    }
}

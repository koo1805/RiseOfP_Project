// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelSetting.h"

void UROPViewModelSetting::RequestReturnToTitle()
{
    OnReturnToTitleRequested.Broadcast();
}

void UROPViewModelSetting::RequestQuitGame()
{
    OnQuitGameRequested.Broadcast();
}

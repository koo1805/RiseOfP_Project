// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_RootMotionScale.h"

UROPAnimNotifyState_RootMotionScale::UROPAnimNotifyState_RootMotionScale()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(200, 150, 70, 255);
#endif
}

FString UROPAnimNotifyState_RootMotionScale::GetNotifyName_Implementation() const
{
    return FString::Printf(TEXT("RootMotion x%.2f"), TranslationScale);
}

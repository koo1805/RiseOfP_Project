// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelDepartureInfo.h"
#include <Engine/Texture2D.h>

void UROPViewModelDepartureInfo::SetDestination(const FText& InDestinationName, const TSoftObjectPtr<UTexture2D>& InPreviewImage)
{
    DestinationName = InDestinationName;
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(DestinationName);

    PreviewImage = InPreviewImage;
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(PreviewImage);
}

void UROPViewModelDepartureInfo::SetIsActive(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsActive, bNewValue);
}

void UROPViewModelDepartureInfo::SetHeadcount(int32 NewGatheredCount, int32 NewPlayerCount)
{
    UE_MVVM_SET_PROPERTY_VALUE(GatheredCount, NewGatheredCount);
    UE_MVVM_SET_PROPERTY_VALUE(PlayerCount, NewPlayerCount);
}

void UROPViewModelDepartureInfo::SetIsCounting(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsCounting, bNewValue);
}

void UROPViewModelDepartureInfo::SetRemainingSeconds(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(RemainingSeconds, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetRemainingPercent);
    }
}

void UROPViewModelDepartureInfo::SetTotalSeconds(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(TotalSeconds, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetRemainingPercent);
    }
}

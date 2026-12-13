// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelHUDCountdown.h"

FText UROPViewModelHUDCountdown::GetTimeText() const
{
    const int32 TotalMilliseconds = FMath::FloorToInt32(FMath::Max(0.f, RemainingSeconds) * 1000.f);
    const int32 Minutes = TotalMilliseconds / 60000;
    const int32 Seconds = (TotalMilliseconds / 1000) % 60;
    return FText::FromString(FString::Printf(TEXT("%02d : %02d"), Minutes, Seconds));
}

FText UROPViewModelHUDCountdown::GetMillisecondText() const
{
    const int32 TotalMilliseconds = FMath::FloorToInt32(FMath::Max(0.f, RemainingSeconds) * 1000.f);
    return FText::FromString(FString::Printf(TEXT(".%03d"), TotalMilliseconds % 1000));
}

void UROPViewModelHUDCountdown::SetIsCounting(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsCounting, bNewValue);
}

void UROPViewModelHUDCountdown::SetCountdownType(EROPHUDCountdownType NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(CountdownType, NewValue);
}

void UROPViewModelHUDCountdown::SetRemainingSeconds(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(RemainingSeconds, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetRemainingPercent);
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetTimeText);
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetMillisecondText);
    }
}

void UROPViewModelHUDCountdown::SetTotalSeconds(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(TotalSeconds, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetRemainingPercent);
    }
}

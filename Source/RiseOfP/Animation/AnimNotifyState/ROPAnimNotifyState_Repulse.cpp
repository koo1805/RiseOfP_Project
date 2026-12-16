// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/AnimNotifyState/ROPAnimNotifyState_Repulse.h"

UROPAnimNotifyState_Repulse::UROPAnimNotifyState_Repulse()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(120, 200, 255);
#endif
}

FString UROPAnimNotifyState_Repulse::GetNotifyName_Implementation() const
{
    if (TraceEndSocket.IsNone())
    {
        return FString::Printf(TEXT("Repulse %s"), *TraceStartSocket.ToString());
    }

    return FString::Printf(TEXT("Repulse %s -> %s"), *TraceStartSocket.ToString(), *TraceEndSocket.ToString());
}

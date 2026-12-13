// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPCoopSettings.h"
#include <Data/Coop/ROPCoopRules.h>
#include <GlobalDefines/ROPLogDefines.h>

const UROPCoopRules* UROPCoopSettings::GetDefaultCoopRules()
{
    const UROPCoopSettings* Settings = GetDefault<UROPCoopSettings>();
    if (Settings && !Settings->DefaultCoopRules.IsNull())
    {
        if (const UROPCoopRules* Rules = Settings->DefaultCoopRules.LoadSynchronous())
        {
            return Rules;
        }

        /* ROP_LOG는 액터 정보(this)를 쓰므로 정적 함수에서는 UE_LOG */
        UE_LOG(LogROPGame, Warning, TEXT("DefaultCoopRules load failed [%s]. Using class defaults."),
            *Settings->DefaultCoopRules.ToString());
    }

    return GetDefault<UROPCoopRules>();
}

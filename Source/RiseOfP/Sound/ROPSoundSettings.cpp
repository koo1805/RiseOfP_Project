// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPSoundSettings.h"
#include <Engine/DataTable.h>

UROPSoundSettings::UROPSoundSettings()
{
    BGMTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Data/Table/DT_BGM.DT_BGM")));
    BossMonologueTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Data/Table/DT_BossMonologue.DT_BossMonologue")));
}

// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPBossSpawnPoint.h"
#include <Components/ArrowComponent.h>
#include <Character/Monster/ROPMonsterBase.h>

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPBossSpawnPoint)

AROPBossSpawnPoint::AROPBossSpawnPoint(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    ArenaCenterPoint = CreateDefaultSubobject<UArrowComponent>(TEXT("ArenaCenterPoint"));
    ArenaCenterPoint->SetupAttachment(GetRootComponent());
    ArenaCenterPoint->SetArrowColor(FLinearColor(1.0f, 0.1f, 0.1f));
    ArenaCenterPoint->ArrowSize = 3.0f;
}

FTransform AROPBossSpawnPoint::GetArenaCenterTransform() const
{
    return ArenaCenterPoint ? ArenaCenterPoint->GetComponentTransform() : GetActorTransform();
}

// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPLegionArmBase.h"
#include <Components/SkeletalMeshComponent.h>

AROPLegionArmBase::AROPLegionArmBase()
{
    ArmMeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ArmMeshComponent"));
    SetRootComponent(ArmMeshComponent);

    /* 모습만 맡는다. 이동을 막거나 판정에 걸리지 않는다 */
    ArmMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ArmMeshComponent->SetGenerateOverlapEvents(false);
    ArmMeshComponent->SetCanEverAffectNavigation(false);

    /* 몸 자세에 따라 움직이므로 화면에 보이는지는 몸 메시의 범위로 판단한다 */
    ArmMeshComponent->bUseAttachParentBound = true;

    /* 서버가 스폰해 복제한다. 소유 캐릭터가 보이는 클라이언트에게만 함께 보낸다 (무기와 같음) */
    bReplicates = true;
    bNetUseOwnerRelevancy = true;

    PrimaryActorTick.bCanEverTick = false;
}

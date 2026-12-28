// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_BossEntryWalk.h"
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <Components/BoxComponent.h>
#include <MotionWarpingComponent.h>
#include <Character/ROPCharacterBase.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <LevelObject/BossGate/ROPBossGate.h>
#include <GlobalDefines/ROPGameplayTags.h>

UROPGA_BossEntryWalk::UROPGA_BossEntryWalk()
{
    /* 게임모드가 입장을 시작하며 막에 상호작용한 플레이어에게 보내는 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_BossEntry_Walk;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);
}

#pragma region [Member Functions]
void UROPGA_BossEntryWalk::StartEntry(const FGameplayEventData& EventData)
{
    SetWalkWarpTarget();
    SetPassThrough(true);

    if (IsServer())
    {
        WaitEntryEvents();
    }

    PlayEntryMontage(WalkActionName);
}

void UROPGA_BossEntryWalk::CleanupEntry()
{
    ClearWalkWarpTarget();
    SetPassThrough(false);
}

void UROPGA_BossEntryWalk::SetWalkWarpTarget()
{
    const AROPBossGate* EntryGate = GetGate();
    UMotionWarpingComponent* MotionWarpingComp = UROPGameplayFunctionLibrary::GetMotionWarpingComponent(GetAvatarActorFromActorInfo());
    if (!EntryGate || !MotionWarpingComp || WalkWarpTargetName.IsNone())
    {
        return;
    }

    /* 몽타주의 워핑 구간이 끝날 때 이 자리·방향에 오게 된다 (서버와 조작 중인 클라이언트가 같은 값을 넣는다 : 막은 움직이지 않는다) */
    const FTransform StandTransform = EntryGate->GetStandTransform();
    MotionWarpingComp->AddOrUpdateWarpTargetFromLocationAndRotation(WalkWarpTargetName, StandTransform.GetLocation(), StandTransform.Rotator());
    bAddedWalkWarpTarget = true;
}

void UROPGA_BossEntryWalk::ClearWalkWarpTarget()
{
    if (!bAddedWalkWarpTarget)
    {
        return;
    }

    if (UMotionWarpingComponent* MotionWarpingComp = UROPGameplayFunctionLibrary::GetMotionWarpingComponent(GetAvatarActorFromActorInfo()))
    {
        MotionWarpingComp->RemoveWarpTarget(WalkWarpTargetName);
    }

    bAddedWalkWarpTarget = false;
}

void UROPGA_BossEntryWalk::SetPassThrough(bool bPassThrough)
{
    if (bPassThrough == bPassingThrough)
    {
        return;
    }

    AROPCharacterBase* AvatarCharacter = Cast<AROPCharacterBase>(GetAvatarActorFromActorInfo());

    /* 막 : 액터 전체가 아니라 차단 상자만 뺀다 (모임 범위와의 겹침은 유지) */
    const AROPBossGate* EntryGate = GetGate();
    UPrimitiveComponent* AvatarRoot = AvatarCharacter ? Cast<UPrimitiveComponent>(AvatarCharacter->GetRootComponent()) : nullptr;
    UBoxComponent* GateBlocker = EntryGate ? EntryGate->GetBlocker() : nullptr;
    if (AvatarRoot && GateBlocker)
    {
        AvatarRoot->IgnoreComponentWhenMoving(GateBlocker, bPassThrough);
    }

    /* 다른 캐릭터 : 막 앞에서 무릎 꿇고 기다리는 동료에게 걸음이 막히지 않게 통과한다.
       끝날 때 겹쳐 있으면 떨어질 때까지 기다렸다 충돌이 돌아온다 (UROPCapsuleComponent) */
    if (AvatarCharacter)
    {
        if (bPassThrough)
        {
            AvatarCharacter->PushMoveCollisionDisable(PassThroughSourceId);
        }
        else
        {
            AvatarCharacter->PopMoveCollisionDisable(PassThroughSourceId);
        }
    }

    bPassingThrough = bPassThrough;
}

void UROPGA_BossEntryWalk::WaitEntryEvents()
{
    UAbilityTask_WaitGameplayEvent* WallOpenTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_Ability_BossEntry_WallOpen, nullptr, true, true);
    WallOpenTask->EventReceived.AddDynamic(this, &ThisClass::OnWallOpenEvent);
    WallOpenTask->ReadyForActivation();

    UAbilityTask_WaitGameplayEvent* InsideTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_Ability_BossEntry_WalkerInside, nullptr, true, true);
    InsideTask->EventReceived.AddDynamic(this, &ThisClass::OnWalkerInsideEvent);
    InsideTask->ReadyForActivation();
}

void UROPGA_BossEntryWalk::OnWallOpenEvent(FGameplayEventData Payload)
{
    if (AROPBossGate* EntryGate = GetGate())
    {
        EntryGate->NotifyEntryStageReached(EROPBossEntryStage::WallOpen);
    }
}

void UROPGA_BossEntryWalk::OnWalkerInsideEvent(FGameplayEventData Payload)
{
    if (AROPBossGate* EntryGate = GetGate())
    {
        EntryGate->NotifyEntryStageReached(EROPBossEntryStage::WalkerInside);
    }
}
#pragma endregion

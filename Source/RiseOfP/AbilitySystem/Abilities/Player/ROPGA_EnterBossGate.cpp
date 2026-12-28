// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_EnterBossGate.h"
#include <LevelObject/BossGate/ROPBossGate.h>
#include <GameFramework/PlayerController.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPGA_EnterBossGate::UROPGA_EnterBossGate()
{
    /* 막이 돌려주는 상호작용 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Interact_BossGate;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Interact_BossGate));

    /* 요청만 하고 바로 끝난다 : 이동 정지·대상 쪽 회전은 쓰지 않는다 */
    bStopMovement = false;
    FacingWarpTargetName = NAME_None;
}

void UROPGA_EnterBossGate::OnInteract(AActor* Target, const FGameplayEventData& EventData)
{
    /* 서버 : 막에 알리기만 한다. 입장시킬지는 막의 OnInteracted를 받는 쪽(GameMode)이 판단한다 */
    if (HasAuthority(&CurrentActivationInfo))
    {
        AROPBossGate* Gate = Cast<AROPBossGate>(Target);
        AController* Interactor = CurrentActorInfo ? Cast<AController>(CurrentActorInfo->PlayerController.Get()) : nullptr;
        if (Gate && Interactor)
        {
            Gate->NotifyInteracted(Interactor);
        }
    }

    /* 입장이 시작됐으면 통과 Ability가 발동하면서 이 Ability를 이미 끊었다 */
    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

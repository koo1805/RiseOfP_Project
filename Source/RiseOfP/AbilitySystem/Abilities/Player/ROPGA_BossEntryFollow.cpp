// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_BossEntryFollow.h"
#include <Components/CapsuleComponent.h>
#include <Engine/World.h>
#include <GameFramework/Character.h>
#include <GameFramework/Controller.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include <Components/SceneComponent.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>

UROPGA_BossEntryFollow::UROPGA_BossEntryFollow()
{
    /* 게임모드가 입장을 시작하며 나머지 플레이어에게 보내는 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_BossEntry_Follow;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);
}

#pragma region [Member Functions]
void UROPGA_BossEntryFollow::StartEntry(const FGameplayEventData& EventData)
{
    AppearPoint = Cast<USceneComponent>(EventData.OptionalObject2.Get());
    bRisen = false;
    bEntrySeen = false;

    /* 그 자리에서 무릎 꿇고 대기 (몽타주의 마지막 섹션이 스스로 반복된다) */
    if (!PlayEntryMontage(KneelActionName, true))
    {
        return;
    }

    /* 통과하는 플레이어가 안쪽에 들어설 때까지 기다린다 (복제되는 입장 단계) */
    const UWorld* World = GetWorld();
    if (AROPGSInGame* InGameGS = World ? World->GetGameState<AROPGSInGame>() : nullptr)
    {
        BoundGameState = InGameGS;
        BossEntryChangedHandle = InGameGS->OnBossEntryChanged.AddUObject(this, &ThisClass::HandleBossEntryChanged);
    }

    /* 이미 넘어가 있으면(클라이언트 발동이 늦은 경우) 바로 일어난다 */
    HandleBossEntryChanged();
}

void UROPGA_BossEntryFollow::CleanupEntry()
{
    if (AROPGSInGame* InGameGS = BoundGameState.Get())
    {
        InGameGS->OnBossEntryChanged.Remove(BossEntryChangedHandle);
    }

    BossEntryChangedHandle.Reset();
    BoundGameState.Reset();
    AppearPoint.Reset();
}

void UROPGA_BossEntryFollow::HandleBossEntryChanged()
{
    if (!IsActive() || bRisen)
    {
        return;
    }

    const AROPGSInGame* InGameGS = BoundGameState.Get();
    const bool bEntryRunning = InGameGS && InGameGS->GetBossEntry().IsValid();

    if (!bEntryRunning)
    {
        /* 봤던 입장이 사라졌다 = 취소됐다 → 제자리에서 일어난다.
           아직 본 적이 없으면(클라이언트 : 입장 내용이 복제되기 전) 기다린다. GameState가 없으면 기다릴 것이 없다 */
        if (bEntrySeen || !InGameGS)
        {
            Rise(false);
        }
        return;
    }

    bEntrySeen = true;

    /* 통과하는 플레이어가 안쪽에 들어섰다 → 안쪽에서 일어난다 */
    if (InGameGS->GetBossEntry().Stage >= EROPBossEntryStage::WalkerInside)
    {
        Rise(true);
    }
}

void UROPGA_BossEntryFollow::Rise(bool bMoveInside)
{
    bRisen = true;

    if (bMoveInside)
    {
        MoveToAppearPoint();
    }

    /* 일어나는 몽타주. 서버는 이 몽타주가 끝나면 Ability를 끝낸다 */
    PlayEntryMontage(RiseActionName);
}

void UROPGA_BossEntryFollow::MoveToAppearPoint()
{
    ACharacter* AvatarCharacter = Cast<ACharacter>(GetAvatarActorFromActorInfo());
    const USceneComponent* Point = AppearPoint.Get();
    if (!AvatarCharacter || !Point)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("Boss entry follow : no appear point (Avatar[%s])"), *GetNameSafe(AvatarCharacter));
        return;
    }

    /* 등장 지점은 바닥 높이에 놓는다 → 캡슐 절반 높이만큼 올린다 */
    const FTransform AppearTransform = Point->GetComponentTransform();
    const FRotator Facing(0.f, AppearTransform.Rotator().Yaw, 0.f);
    const FVector Location = AppearTransform.GetLocation() + FVector(0.f, 0.f, AvatarCharacter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

    AvatarCharacter->TeleportTo(Location, Facing, false, true);

    /* 조작 중인 머신 : 시점도 같은 방향으로 (등장 직후 보스방 안쪽을 보게) */
    if (IsLocallyControlledAvatar())
    {
        if (AController* Controller = AvatarCharacter->GetController())
        {
            Controller->SetControlRotation(Facing);
        }
    }
}
#pragma endregion

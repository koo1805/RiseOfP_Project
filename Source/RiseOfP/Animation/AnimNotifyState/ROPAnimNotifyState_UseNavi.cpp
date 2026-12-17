// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/AnimNotifyState/ROPAnimNotifyState_UseNavi.h"
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPAnimNotifyState_UseNavi::UROPAnimNotifyState_UseNavi()
{
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

void UROPAnimNotifyState_UseNavi::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    if (!UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    AActor* Owner = MeshComp->GetOwner();
    if (!bEnabled || !Owner || !Owner->HasAuthority())
    {
        return;
    }

    UROPCharacterMovementComponent* MovementComp = UROPGameplayFunctionLibrary::GetCharacterMovementComponent(Owner);
    if (!MovementComp)
    {
        return;
    }

    /* 대상 = 지금 쓰는 스킬의 대상 (몬스터 콤보 어빌리티가 스킬 컴포넌트에 넣어 둔다).
       어빌리티의 연결 조건 검사와 같은 대상이라, 쫓는 대상과 거리를 재는 대상이 어긋나지 않는다 */
    const UROPMonsterSkillComponent* SkillComp = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Owner);
    AActor* SkillTarget = SkillComp ? SkillComp->GetCurrentSkillTarget() : nullptr;

    const bool bFromSelf = TargetType == EROPAINaviTargetType::Self || TargetType == EROPAINaviTargetType::Home;
    if (!bFromSelf && !SkillTarget)
    {
        if (UROPMonsterSkillComponent::IsDebugLogEnabled())
        {
            UE_LOG(LogROPCharacter, Warning, TEXT("[AINavi] [%s] %s : no skill target (%s)"), *GetNameSafe(Owner), *GetNameSafe(Animation),
                SkillComp ? TEXT("skill component has none") : TEXT("no monster skill component"));
        }
        return;
    }

    FROPAINaviRequest Request;

    /* 속도 : MoveSpeed가 있으면 그 값, 없으면 기본 걷기 속도 × 배율 (둘 다 0이면 회전만) */
    /* GetMaxSpeed는 우리 클래스에서 private이라 엔진 부모(public, 가상)로 부른다. 아직 내비 이동 전이라 기본 걷기 속도가 나온다 */
    const float BaseSpeed = static_cast<const UMovementComponent*>(MovementComp)->GetMaxSpeed();
    Request.MoveSpeed = MoveSpeed > 0.f ? MoveSpeed : BaseSpeed * FMath::Abs(MoveSpeedRate);
    Request.TurnSpeed = TurnSpeed;
    Request.AcceptanceRadius = RadiusRange;

    /* 목적지 : 기준점 + 시작할 때 몬스터 방향 기준 오프셋.
       대상을 오프셋 없이 따라가면 액터를 목표로, 아니면 그 순간의 지점으로 고정 */
    const AActor* Base = bFromSelf ? Owner : SkillTarget;
    if (!bFromSelf && TargetOffset.IsNearlyZero() && bMovableTargetCheck)
    {
        Request.GoalActor = SkillTarget;
    }
    else
    {
        Request.GoalLocation = Base->GetActorLocation() + FRotator(0.f, Owner->GetActorRotation().Yaw, 0.f).RotateVector(TargetOffset);
    }

    /* 바라볼 곳 : 대상 지정이면 대상, 아니면 이동 방향 (이동이 없으면 대상 쪽으로 돈다) */
    if (DirectionType == EROPAINaviDirectionType::PrimaryTarget || Request.MoveSpeed <= 0.f)
    {
        Request.FocusActor = SkillTarget;
    }

    MovementComp->StartAINavi(Request);

    /* 도착 후 다음 스킬(ArriveSkillCodeName)로 넘기는 건 여기서 하지 않는다.
       원작도 같은 구간에 연결 노티파이(NPCSkillLink, 거리 조건)가 있고,
       몬스터 콤보 어빌리티가 그 연결 조건을 매 틱 검사해 넘긴다 */
}

void UROPAnimNotifyState_UseNavi::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    AActor* Owner = MeshComp->GetOwner();
    if (!Owner || !Owner->HasAuthority())
    {
        return;
    }

    if (UROPCharacterMovementComponent* MovementComp = UROPGameplayFunctionLibrary::GetCharacterMovementComponent(Owner))
    {
        MovementComp->EndAINavi();
    }
}

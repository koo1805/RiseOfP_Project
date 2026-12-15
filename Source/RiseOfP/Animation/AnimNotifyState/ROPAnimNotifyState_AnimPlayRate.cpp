// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_AnimPlayRate.h"
#include <Components/SkeletalMeshComponent.h>
#include <Animation/AnimInstance.h>
#include <Animation/AnimMontage.h>
#include <Animation/ActiveMontageInstanceScope.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>

UROPAnimNotifyState_AnimPlayRate::UROPAnimNotifyState_AnimPlayRate()
{
    /* 같은 몽타주가 겹쳐 재생될 때 재생마다 시작 / 끝을 따로 받는다 (헤더 설명 참고) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

void UROPAnimNotifyState_AnimPlayRate::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    if (FAnimMontageInstance* MontageInstance = FindTargetMontageInstance(MeshComp, EventReference))
    {
        MontageInstance->SetPlayRate(MontageInstance->GetPlayRate() * AnimRateScale);
    }
}

void UROPAnimNotifyState_AnimPlayRate::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    /* 몽타주가 중간에 끊겨 인스턴스가 이미 없으면 되돌릴 것도 없다 */
    if (FAnimMontageInstance* MontageInstance = FindTargetMontageInstance(MeshComp, EventReference))
    {
        MontageInstance->SetPlayRate(MontageInstance->GetPlayRate() / AnimRateScale);
    }
}

FString UROPAnimNotifyState_AnimPlayRate::GetNotifyName_Implementation() const
{
    return FString::Printf(TEXT("PlayRate x%.2f"), AnimRateScale);
}

FAnimMontageInstance* UROPAnimNotifyState_AnimPlayRate::FindTargetMontageInstance(USkeletalMeshComponent* MeshComp, const FAnimNotifyEventReference& EventReference) const
{
    /* 배율 1은 할 일이 없고, 0 이하는 되돌릴 수 없다 */
    if (!MeshComp || AnimRateScale <= KINDA_SMALL_NUMBER || FMath::IsNearlyEqual(AnimRateScale, 1.f))
    {
        return nullptr;
    }

    /* 다른 클라이언트의 화면 : ASC가 서버의 재생 속도를 복제해 주므로 여기서 또 곱하지 않는다.
       ASC가 없는 액터(애니메이션 에디터 미리보기 등)는 복제가 없으니 직접 적용한다. */
    const AActor* Owner = MeshComp->GetOwner();
    if (Owner && Owner->GetLocalRole() == ROLE_SimulatedProxy && UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner))
    {
        return nullptr;
    }

    /* 몽타주가 낸 노티파이에만 몽타주 인스턴스 ID가 실려 온다 */
    const UE::Anim::FAnimNotifyMontageInstanceContext* MontageContext = EventReference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
    if (!MontageContext)
    {
        return nullptr;
    }

    UAnimInstance* AnimInstance = MeshComp->GetAnimInstance();
    return AnimInstance ? AnimInstance->GetMontageInstanceForID(MontageContext->MontageInstanceID) : nullptr;
}

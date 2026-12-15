// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_DefenseWindow.h"
#include <Components/SkeletalMeshComponent.h>
#include <Animation/AnimSequenceBase.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_DefenseWindow::UROPAnimNotifyState_DefenseWindow()
{
    /* 같은 몽타주가 겹쳐 재생될 때(이전 재생이 블렌드 아웃 중인데 다시 재생) 재생마다 시작 / 끝을 따로 받는다.
       기본 동작은 같은 노티파이를 하나로 합쳐서, 새 재생의 시작 콜백이 불리지 않는다 (UAnimInstance::TriggerAnimNotifies) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);

#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(90, 150, 220, 255);
#endif
}

void UROPAnimNotifyState_DefenseWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    /* 끊겼거나 블렌드 아웃 중인 재생의 구간은 알리지 않는다.
       (받는 쪽은 몽타주로만 구분하므로, 이전 재생의 늦은 닫힘이 같은 몽타주의 새 재생 구간을 닫지 않게 한다.
        끊긴 재생의 닫힘은 나가지 않으며, 받는 어빌리티가 종료할 때 방어 구간을 닫는다) */
    if (UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        SendWindowEvent(MeshComp, Animation, ROPGameplayTags::Event_DefenseWindow_Open);
    }
}

void UROPAnimNotifyState_DefenseWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    if (UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        SendWindowEvent(MeshComp, Animation, ROPGameplayTags::Event_DefenseWindow_Close);
    }
}

FString UROPAnimNotifyState_DefenseWindow::GetNotifyName_Implementation() const
{
    /* 타임라인에서 어떤 구간인지 알아볼 수 있게 구간 태그를 이름으로 쓴다 */
    return WindowTag.IsValid() ? WindowTag.ToString() : FString(TEXT("DefenseWindow"));
}

void UROPAnimNotifyState_DefenseWindow::SendWindowEvent(const USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation, const FGameplayTag& EventTag) const
{
    if (!WindowTag.IsValid())
    {
        return;
    }

    /* 피격 판정은 서버가 한다. 클라이언트에서는 알릴 필요가 없다 */
    AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    if (!Owner || !Owner->HasAuthority())
    {
        return;
    }

    /* 애니메이션 에디터 미리보기처럼 ASC가 없으면 아무것도 하지 않는다 */
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
    if (!ASC)
    {
        return;
    }

    FGameplayEventData Payload;
    Payload.EventTag = EventTag;
    Payload.Instigator = Owner;
    Payload.Target = Owner;
    Payload.InstigatorTags.AddTag(WindowTag);   /* 어떤 방어 구간인지 */
    Payload.OptionalObject = Animation;         /* 보낸 몽타주 */

    ASC->HandleGameplayEvent(EventTag, &Payload);
}

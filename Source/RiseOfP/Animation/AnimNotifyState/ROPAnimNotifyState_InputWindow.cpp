// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_InputWindow.h"
#include <Components/SkeletalMeshComponent.h>
#include <Animation/AnimSequenceBase.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AbilitySystemBlueprintLibrary.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_InputWindow::UROPAnimNotifyState_InputWindow()
{
    /* 같은 몽타주가 겹쳐 재생될 때 재생마다 시작 / 끝을 따로 받는다 (헤더 설명 참고) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

void UROPAnimNotifyState_InputWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    SendWindowEvent(MeshComp, Animation, EventReference, ROPGameplayTags::Event_InputWindow_Open);
}

//void UROPAnimNotifyState_InputWindow::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference)
//{
//    Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);
//
//    SendWindowEvent(MeshComp, Animation, EventReference, ROPGameplayTags::Event_InputWindow_Open);
//}

void UROPAnimNotifyState_InputWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    SendWindowEvent(MeshComp, Animation, EventReference, ROPGameplayTags::Event_InputWindow_Close);
}

FString UROPAnimNotifyState_InputWindow::GetNotifyName_Implementation() const
{
    /* 타임라인에서 어떤 구간인지 알아볼 수 있게 구간 태그를 이름으로 쓴다 */
    return WindowTag.IsValid() ? WindowTag.ToString() : FString(TEXT("InputWindow"));
}

void UROPAnimNotifyState_InputWindow::SendWindowEvent(const USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference, const FGameplayTag& EventTag) const
{
    if (!WindowTag.IsValid())
    {
        return;
    }

    /* 끊겼거나 블렌드 아웃 중인 재생의 구간은 알리지 않는다 */
    if (!UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    /* 애니메이션 에디터 미리보기처럼 ASC가 없으면 아무것도 하지 않는다 */
    AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    UAbilitySystemComponent* ASC = Owner ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner) : nullptr;
    if (!ASC)
    {
        return;
    }

    FGameplayEventData Payload;
    Payload.EventTag = EventTag;
    Payload.Instigator = Owner;
    Payload.Target = Owner;
    Payload.InstigatorTags.AddTag(WindowTag);   /* 어떤 구간인지 */
    Payload.OptionalObject = Animation;         /* 보낸 몽타주 */

    ASC->HandleGameplayEvent(EventTag, &Payload);
}

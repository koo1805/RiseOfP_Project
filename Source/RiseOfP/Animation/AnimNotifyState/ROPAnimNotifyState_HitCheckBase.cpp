// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/AnimNotifyState/ROPAnimNotifyState_HitCheckBase.h"
#include <GlobalDefines/ROPGameplayTags.h>

#include <Engine/World.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Components/SkeletalMeshComponent.h>

UROPAnimNotifyState_HitCheckBase::UROPAnimNotifyState_HitCheckBase()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(255, 80, 80, 255);
#endif
}

void UROPAnimNotifyState_HitCheckBase::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    SendHitCheckEvent(MeshComp, ROPGameplayTags::Event_HitCheck_Open);
}

void UROPAnimNotifyState_HitCheckBase::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);

#if WITH_EDITOR
    // 애니메이션 에디터 미리보기에서만 도형을 그림 (게임 중 디버그 그리기는 히트 태스크 쪽에서)
    if (false == bDrawInEditorPreview || nullptr == MeshComp)
    {
        return;
    }

    const UWorld* World = MeshComp->GetWorld();
    if (nullptr == World || World->WorldType != EWorldType::EditorPreview)
    {
        return;
    }

    TArray<FROPHitCheckWorldShape> Shapes;
    if (BuildWorldShapes(MeshComp, Shapes))
    {
        for (const FROPHitCheckWorldShape& Shape : Shapes)
        {
            ROPHitCheck::DrawShape(World, Shape, FColor::Red, 0.0f);
        }
    }
#endif
}

void UROPAnimNotifyState_HitCheckBase::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    SendHitCheckEvent(MeshComp, ROPGameplayTags::Event_HitCheck_Close);
}

void UROPAnimNotifyState_HitCheckBase::SendHitCheckEvent(USkeletalMeshComponent* MeshComp, const FGameplayTag& EventTag) const
{
    AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;

    // 서버에서 판정
    if (nullptr == Owner || false == Owner->HasAuthority())
    {
        return;
    }

    // ASC가 없으면 건너뜀
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
    if (nullptr == ASC)
    {
        return;
    }

    FGameplayEventData Payload;

    Payload.EventTag = EventTag;
    Payload.Instigator = Owner;
    Payload.Target = Owner;
    Payload.OptionalObject = this;
    Payload.OptionalObject2 = MeshComp;

    ASC->HandleGameplayEvent(EventTag, &Payload);
}

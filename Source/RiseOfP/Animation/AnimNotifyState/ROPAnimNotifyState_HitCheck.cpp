// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/AnimNotifyState/ROPAnimNotifyState_HitCheck.h"
#include <GlobalDefines/ROPGameplayTags.h>
#include <Components/SkeletalMeshComponent.h>
#include <Engine/World.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>

UROPAnimNotifyState_HitCheck::UROPAnimNotifyState_HitCheck()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(255, 80, 80, 255);
#endif
}

void UROPAnimNotifyState_HitCheck::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    SendHitCheckEvent(MeshComp, ROPGameplayTags::Event_HitCheck_Open);
}

void UROPAnimNotifyState_HitCheck::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference)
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

    FROPHitCheckWorldShape Shape;
    if (ShapeInfo.BuildWorldShape(MeshComp, Shape))
    {
        ROPHitCheck::DrawShape(World, Shape, FColor::Red, 0.0f);
    }
#endif
}

void UROPAnimNotifyState_HitCheck::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    SendHitCheckEvent(MeshComp, ROPGameplayTags::Event_HitCheck_Close);
}

FString UROPAnimNotifyState_HitCheck::GetNotifyName_Implementation() const
{
    // 타임라인에서 구분되게 도형/소켓/번호를 이름으로 씀 (예: Hit Capsule [Bip001-R-Hand] #1)
    const FString ShapeName = UEnum::GetDisplayValueAsText(ShapeInfo.ShapeType).ToString();
    const FString SocketName = ShapeInfo.SocketName.IsNone() ? TEXT("-") : ShapeInfo.SocketName.ToString();

    return FString::Printf(TEXT("Hit %s [%s] #%d"), *ShapeName, *SocketName, HitIndex);
}

void UROPAnimNotifyState_HitCheck::SendHitCheckEvent(USkeletalMeshComponent* MeshComp, const FGameplayTag& EventTag) const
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

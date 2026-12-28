// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/AnimNotifyState/ROPAnimNotifyState_Repulse.h"
#include <AbilitySystem/Abilities/Common/ROPGA_HitReact.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPCollisionDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Weapon/ROPWeaponBase.h>

#include <Components/PrimitiveComponent.h>
#include <Components/SkeletalMeshComponent.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <DrawDebugHelpers.h>
#include <Engine/World.h>
#include <HAL/IConsoleManager.h>

namespace
{
    // 소켓이 비어 있을 때 쓰는 기본 소켓 (날 뿌리 -> 날 중간)
    const FName DefaultRepulseStartSocket(TEXT("AttachPoint_Handle"));
    const FName DefaultRepulseEndSocket(TEXT("Weapon_Repulse"));

    // 맞은 면의 Normal Z가 이 값 이상이면 바닥으로 보고 튕기지 않음 (약 45도)
    constexpr float RepulseFloorNormalZ = 0.7f;
}

UROPAnimNotifyState_Repulse::UROPAnimNotifyState_Repulse()
{
    // 같은 몽타주가 겹쳐 재생될 때 재생마다 시작을 따로 받음 (Hit Check 노티파이와 같음)
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);

#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(120, 200, 255);
#endif
}

void UROPAnimNotifyState_Repulse::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    // 서버에서 검사 (에디터 미리보기는 제외)
    AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    const UWorld* World = MeshComp ? MeshComp->GetWorld() : nullptr;
    if (nullptr == Owner || nullptr == World || false == World->IsGameWorld() || false == Owner->HasAuthority())
    {
        return;
    }

    // 끊겼거나 다른 몽타주에 밀려 블렌드 아웃 중인 재생은 검사하지 않음
    if (false == UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
    if (nullptr == ASC)
    {
        return;
    }

    // 여기서 바로 검사하지 않음 : 날은 다음 틱에 앞을 지나가고 한 틱에 2m 넘게 움직임 -> 태스크가 매 틱 이어서 검사
    FGameplayEventData Payload;
    Payload.EventTag = ROPGameplayTags::Event_HitCheck_Repulse;
    Payload.Instigator = Owner;
    Payload.Target = Owner;
    Payload.OptionalObject = this;
    Payload.OptionalObject2 = MeshComp;
    Payload.EventMagnitude = TotalDuration;   // 검사 시간 = 노티파이 구간 길이

    ASC->HandleGameplayEvent(Payload.EventTag, &Payload);
}

FString UROPAnimNotifyState_Repulse::GetNotifyName_Implementation() const
{
    if (TraceEndSocket.IsNone())
    {
        return FString::Printf(TEXT("Repulse %s"), *TraceStartSocket.ToString());
    }

    return FString::Printf(TEXT("Repulse %s -> %s"), *TraceStartSocket.ToString(), *TraceEndSocket.ToString());
}

bool UROPAnimNotifyState_Repulse::GetTracePoints(const AActor* Owner, FVector& OutStart, FVector& OutEnd) const
{
    const UROPEquipmentActorComponent* EquipmentComp = Owner ? Owner->FindComponentByClass<UROPEquipmentActorComponent>() : nullptr;
    if (nullptr == EquipmentComp)
    {
        return false;
    }

    // 손 -> 장비 슬롯
    const FGameplayTag SlotTag = (EROPWeaponAttachPoint::Left == WeaponAttachPoint) ? ROPGameplayTags::Item_EquipmentSlots_WeaponSub : ROPGameplayTags::Item_EquipmentSlots_Weapons;

    const AROPWeaponBase* Weapon = Cast<AROPWeaponBase>(EquipmentComp->GetEquipmentActor(SlotTag));
    if (nullptr == Weapon)
    {
        return false;
    }

    auto FindSocketLocation = [Weapon](const FName& SocketName, FVector& OutLocation)
        {
            const USkeletalMeshComponent* Meshes[] = { Weapon->GetBladeMeshComponent(), Weapon->GetHandleMeshComponent() };
            for (const USkeletalMeshComponent* WeaponMesh : Meshes)
            {
                if (WeaponMesh && WeaponMesh->DoesSocketExist(SocketName))
                {
                    OutLocation = WeaponMesh->GetSocketLocation(SocketName);
                    return true;
                }
            }
            return false;
        };

    return FindSocketLocation(TraceStartSocket.IsNone() ? DefaultRepulseStartSocket : TraceStartSocket, OutStart)
        && FindSocketLocation(TraceEndSocket.IsNone() ? DefaultRepulseEndSocket : TraceEndSocket, OutEnd);
}

bool UROPAnimNotifyState_Repulse::TraceObject(const AActor* Owner, const FVector& Start, const FVector& End, FHitResult& OutHit) const
{
    const UWorld* World = Owner ? Owner->GetWorld() : nullptr;
    if (nullptr == World)
    {
        return false;
    }

    // 공격자와 공격자에 붙은 액터(무기 등)는 제외
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ROPObjectRepulse), false, Owner);
    TArray<AActor*> AttachedActors;
    Owner->GetAttachedActors(AttachedActors, true, true);
    Params.AddIgnoredActors(AttachedActors);

    const FCollisionShape Sphere = FCollisionShape::MakeSphere(TraceSphereRadius);

    // 게임에서 보이지 않는 콜리전(Blocking Volume, 숨긴 프록시 등)은 빼고 다시 검사 (HitTrace의 벽 차단과 같은 규칙)
    constexpr int32 MaxRetrace = 4;

    for (int32 Attempt = 0; Attempt <= MaxRetrace; ++Attempt)
    {
        if (false == World->SweepSingleByChannel(OutHit, Start, End, FQuat::Identity, ROPCollision::TargetOcclusion, Sphere, Params))
        {
            return false;
        }

        UPrimitiveComponent* HitComponent = OutHit.GetComponent();
        const AActor* HitActor = OutHit.GetActor();
        const bool bHidden =
            (nullptr != HitComponent && (false == HitComponent->IsVisible() || HitComponent->bHiddenInGame)) ||
            (nullptr != HitActor && HitActor->IsHidden());

        // 바닥/완만한 경사는 빼고 다시 검사
        const bool bFloor = OutHit.ImpactNormal.Z >= RepulseFloorNormalZ;

        if (false == bHidden && false == bFloor)
        {
            return true;
        }

        if (nullptr == HitComponent)
        {
            return false;
        }

        Params.AddIgnoredComponent(HitComponent);
    }

    return false;
}
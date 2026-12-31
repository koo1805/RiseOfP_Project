// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/AnimNotify/ROPAnimNotify_FireProjectile.h"
#include <Data/Projectile/ROPProjectileData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>

#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Components/SkeletalMeshComponent.h>

void UROPAnimNotify_FireProjectile::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::Notify(MeshComp, Animation, EventReference);

    // 생성은 서버만
    AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    if (nullptr == Owner || false == Owner->HasAuthority() || nullptr == ProjectileData)
    {
        return;
    }

    // 끊겼거나 블렌드 아웃 중인 재생의 노티파이는 무시
    if (false == UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
    if (nullptr == ASC)
    {
        return;
    }

    FGameplayEventData Payload;
    Payload.EventTag = ROPGameplayTags::Event_Ability_Projectile_Fire;
    Payload.Instigator = Owner;
    Payload.Target = Owner;
    Payload.OptionalObject = this;
    Payload.OptionalObject2 = MeshComp;

    ASC->HandleGameplayEvent(Payload.EventTag, &Payload);
}

FString UROPAnimNotify_FireProjectile::GetNotifyName_Implementation() const
{
    return FString::Printf(TEXT("Fire %s"), ProjectileData ? *ProjectileData->GetName() : TEXT("Projectile"));
}

FTransform UROPAnimNotify_FireProjectile::GetSpawnTransform(const USkeletalMeshComponent* MeshComp) const
{
    const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    if (nullptr == Owner || nullptr == ProjectileData)
    {
        return FTransform::Identity;
    }

    FRotator BaseRotation(0.0, Owner->GetActorRotation().Yaw, 0.0);
    if (ProjectileData->bUseSocketDirection)
    {
        const FRotator SocketRotation = MeshComp->GetSocketRotation(ProjectileData->SpawnSocketName).GetNormalized();
        BaseRotation.Pitch = FMath::Clamp(SocketRotation.Pitch, -ProjectileData->SocketPitchLimit, ProjectileData->SocketPitchLimit);
        BaseRotation.Yaw = SocketRotation.Yaw;
    }

    const FTransform BaseTransform(BaseRotation, MeshComp->GetSocketLocation(ProjectileData->SpawnSocketName));
    return FTransform(OffsetRotation, OffsetLocation) * BaseTransform;
}
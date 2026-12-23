// Fill out your copyright notice in the Description page of Project Settings.


#include "AbilitySystem/GameplayCue/ROPGameplayCueNotify_HitFx.h"
#include <Animation/ROPAnimInstance.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Components/SkeletalMeshComponent.h>
#include <Data/Fx/ROPFxSettings.h>
#include <Data/Fx/ROPFxSubsystem.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Camera/CameraShakeBase.h>
#include <Camera/PlayerCameraManager.h>
#include <GameFramework/PlayerController.h>
#include <Kismet/GameplayStatics.h>
#include <Sound/SoundBase.h>
#include <Weapon/ROPWeaponBase.h>
#include <GameFramework/Character.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <HAL/IConsoleManager.h>
#include <NiagaraComponent.h>
#include <NiagaraFunctionLibrary.h>
#include <NiagaraSystem.h>
#include <PhysicalMaterials/PhysicalMaterial.h>

namespace
{
    /* ROP.Debug.HitFx 1 : 큐를 받을 때마다 조건과 고른 FX를 로그로 남긴다 */
    TAutoConsoleVariable<int32> CVarHitFxDebug(TEXT("ROP.Debug.HitFx"), 0, TEXT("1 = log hit fx cue (query and chosen systems)"));
}

bool UROPGameplayCueNotify_HitFx::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
    const ACharacter* VictimCharacter = Cast<ACharacter>(MyTarget);
    USkeletalMeshComponent* VictimMesh = VictimCharacter ? VictimCharacter->GetMesh() : nullptr;

    /* 움찔 : 맞은 캐릭터의 애디티브 (BS_Endure 축 = 오른쪽, 앞). 몽타주 위에도 겹친다 */
    const bool bPlayAdditive = Parameters.AggregatedSourceTags.HasTagExact(ROPGameplayTags::HitFx_Option_Additive);
    if (bPlayAdditive)
    {
        if (UROPAnimInstance* AnimInstance = VictimMesh ? Cast<UROPAnimInstance>(VictimMesh->GetAnimInstance()) : nullptr)
        {
            AnimInstance->PlayHitAdditive(FVector2D(Parameters.NormalizedMagnitude, Parameters.RawMagnitude), 1.f);
        }
    }

    const UROPFxSubsystem* FxSubsystem = UROPFxSubsystem::Get(MyTarget);
    if (nullptr == FxSubsystem || Parameters.AggregatedSourceTags.HasTagExact(ROPGameplayTags::HitFx_Option_NoFx))
    {
        return bPlayAdditive;
    }

    /* 재질 : 맞은 쪽 몸, 공격자 무기 (무기가 없으면 Default) */
    const AActor* Attacker = Parameters.Instigator.Get();
    const EPhysicalSurface VictimSurface = GetBodySurface(MyTarget);
    const EPhysicalSurface WeaponSurface = GetWeaponSurface(Attacker);
    const FName* VictimSurfaceName = GetDefault<UROPFxSettings>()->HitFxSurfaceNames.Find(VictimSurface);

    /* FX 조건 */
    FROPHitFxQuery Query;
    const bool bFuryPerfectGuard = Parameters.AggregatedSourceTags.HasTagExact(ROPGameplayTags::HitFx_Event_PerfectGuard_Fury);
    const bool bPerfectGuard = bFuryPerfectGuard || Parameters.AggregatedSourceTags.HasTagExact(ROPGameplayTags::HitFx_Event_PerfectGuard);
    const bool bGuarded = bPerfectGuard || Parameters.AggregatedSourceTags.HasTagExact(ROPGameplayTags::HitFx_Event_Guard);
    Query.Event = bGuarded ? EROPHitFxEvent::Defence : EROPHitFxEvent::NormalAttack;
    Query.AttackName = bFuryPerfectGuard ? FName(TEXT("FuryAttack")) : bPerfectGuard ? FName(TEXT("PerfectGuard")) : bGuarded ? FName(TEXT("Guard")) : GetAttackName(Parameters.AggregatedSourceTags);
    Query.VictimSurfaceName = VictimSurfaceName ? *VictimSurfaceName : NAME_None;
    Query.AttackerSurface = WeaponSurface;
    Query.bVictimIsPlayer = (nullptr != Cast<AROPPlayerCharacter>(MyTarget));
    Query.Level = static_cast<EROPHitFxLevel>(FMath::Clamp(Parameters.GameplayEffectLevel, 0, static_cast<int32>(EROPHitFxLevel::VeryHeavy)));

    TArray<const FROPHitFxEntry*> Entries;
    FxSubsystem->GatherHitFx(Query, Entries);

    /* FX의 +X = 맞은 지점에서 공격 쪽 (맞은 표면에서 튀어나오는 방향) */
    const FVector Location = Parameters.Location;
    const FRotator Rotation = Parameters.Normal.IsNearlyZero() ? FRotator::ZeroRotator : FVector(Parameters.Normal).Rotation();
    FString DebugSystems;

    for (const FROPHitFxEntry* Entry : Entries)
    {
        /* 서브시스템이 시작할 때 불러 둔 것을 받는다 (여기서 불러오지 않는다). 아직 만들지 않은 시스템이면 nullptr -> 건너뜀 */
        UNiagaraSystem* System = Entry->Niagara.Get();
        if (nullptr == System)
        {
            continue;
        }

        /* User 값을 넣은 뒤에 켠다 */
        UNiagaraComponent* Component = nullptr;
        if (!Entry->SocketToAttach.IsNone() && VictimMesh && VictimMesh->DoesSocketExist(Entry->SocketToAttach))
        {
            Component = UNiagaraFunctionLibrary::SpawnSystemAttached(System, VictimMesh, Entry->SocketToAttach,
                FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true, false);
        }
        else
        {
            Component = UNiagaraFunctionLibrary::SpawnSystemAtLocation(MyTarget, System, Location, Rotation, FVector::OneVector, true, false);
        }

        if (nullptr == Component)
        {
            continue;
        }

        for (const TPair<FName, float>& Pair : Entry->ScalarParameters)
        {
            Component->SetVariableFloat(Pair.Key, Pair.Value);
        }

        for (const TPair<FName, FLinearColor>& Pair : Entry->ColorParameters)
        {
            Component->SetVariableLinearColor(Pair.Key, Pair.Value);
        }

        Component->Activate(true);
        DebugSystems += System->GetName() + TEXT(" ");
    }

    /*
     * 소리 : 한 번 맞으면 하나
     * 그대로 맞음 = 맞은 몸의 재질이 가른다. 가드 = 공격을 받아 낸 것(막은 쪽 무기, 없으면 막은 쪽 몸)의 재질이 가른다 (원작 행 구성으로 본 추정)
     */
    FROPHitSoundQuery SoundQuery;
    SoundQuery.Event = bPerfectGuard ? EROPHitSoundEvent::PhysicalPerfectGuard : bGuarded ? EROPHitSoundEvent::PhysicalGuard : EROPHitSoundEvent::NormalAttack;
    SoundQuery.Attribute = bFuryPerfectGuard ? FName(TEXT("FuryAttack")) : bGuarded ? FName() : Query.AttackName;
    SoundQuery.AttackerSurface = WeaponSurface;
    SoundQuery.Surface = VictimSurface;
    SoundQuery.bVictimIsPlayer = Query.bVictimIsPlayer;
    SoundQuery.Level = Query.Level;

    if (bGuarded)
    {
        const EPhysicalSurface GuardWeaponSurface = GetWeaponSurface(MyTarget);
        SoundQuery.Surface = (SurfaceType_Default != GuardWeaponSurface) ? GuardWeaponSurface : VictimSurface;
    }

    USoundBase* Sound = (bGuarded || false == SoundQuery.Attribute.IsNone()) ? FxSubsystem->FindHitSound(SoundQuery) : nullptr;

    /* 퍼펙트 가드 : 원작 표에 그 재질의 행이 없으면(무기 없이 막은 탄소 몸 등) 설정의 대신 쓰는 재질로 한 번 더 찾는다 */
    if (nullptr == Sound && bPerfectGuard)
    {
        SoundQuery.Surface = GetDefault<UROPFxSettings>()->PerfectGuardFallbackSurface;
        Sound = FxSubsystem->FindHitSound(SoundQuery);
    }

    if (Sound)
    {
        UGameplayStatics::PlaySoundAtLocation(MyTarget, Sound, Location);
    }

    /* 퍼펙트 가드 : 막은 본인 화면만 흔든다 */
    if (bPerfectGuard)
    {
        const APawn* VictimPawn = Cast<APawn>(MyTarget);
        APlayerController* PlayerController = (VictimPawn && VictimPawn->IsLocallyControlled()) ? Cast<APlayerController>(VictimPawn->GetController()) : nullptr;
        const TSubclassOf<UCameraShakeBase> CameraShake = FxSubsystem->GetPerfectGuardCameraShake(bFuryPerfectGuard);
        if (PlayerController && PlayerController->PlayerCameraManager && CameraShake)
        {
            PlayerController->PlayerCameraManager->StartCameraShake(CameraShake);
        }
    }

    if (CVarHitFxDebug.GetValueOnGameThread() > 0)
    {
        UE_LOG(LogROPAbility, Log, TEXT("HitFx : %s | additive=%d (right %.2f, front %.2f) | %s attack=%s surface=%s weapon=%d player=%d level=%d -> %s| sound=%s"),
            *GetNameSafe(MyTarget), bPlayAdditive ? 1 : 0, Parameters.NormalizedMagnitude, Parameters.RawMagnitude, bGuarded ? TEXT("Defence") : TEXT("Hit"), *Query.AttackName.ToString(), *Query.VictimSurfaceName.ToString(), static_cast<int32>(WeaponSurface),
            Query.bVictimIsPlayer ? 1 : 0, static_cast<int32>(Query.Level), DebugSystems.IsEmpty() ? TEXT("(none) ") : *DebugSystems, *GetNameSafe(Sound));
    }

    return true;
}

FName UROPGameplayCueNotify_HitFx::GetAttackName(const FGameplayTagContainer& SourceTags)
{
    if (SourceTags.HasTagExact(ROPGameplayTags::Damage_Type_Physical_Slash))
    {
        return FName(TEXT("Slash"));
    }

    if (SourceTags.HasTagExact(ROPGameplayTags::Damage_Type_Physical_Strike))
    {
        return FName(TEXT("Strike"));
    }

    if (SourceTags.HasTagExact(ROPGameplayTags::Damage_Type_Physical_Pierce))
    {
        return FName(TEXT("Pierce"));
    }

    return NAME_None;
}

EPhysicalSurface UROPGameplayCueNotify_HitFx::GetBodySurface(const AActor* Actor)
{
    const ACharacter* Character = Cast<ACharacter>(Actor);
    const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
    if (nullptr == Mesh)
    {
        return SurfaceType_Default;
    }

    /* 원작처럼 캐릭터 몸 메시에 지정한 피직스 머티리얼 하나가 그 캐릭터의 재질이다 */
    const UPhysicalMaterial* PhysicalMaterial = Mesh->BodyInstance.GetSimplePhysicalMaterial();
    return PhysicalMaterial ? PhysicalMaterial->SurfaceType.GetValue() : SurfaceType_Default;
}

EPhysicalSurface UROPGameplayCueNotify_HitFx::GetWeaponSurface(const AActor* Attacker)
{
    /* 무기 액터는 모든 클라이언트에 복제되므로 각자 읽는다. 왼손 무기(WeaponSub)는 따로 가리지 않는다 */
    const UROPEquipmentActorComponent* EquipmentComponent = UROPGameplayFunctionLibrary::GetEquipmentActorComponent(Attacker);
    const AROPWeaponBase* Weapon = EquipmentComponent ? Cast<AROPWeaponBase>(EquipmentComponent->GetEquipmentActor(ROPGameplayTags::Item_EquipmentSlots_Weapons)) : nullptr;
    return Weapon ? Weapon->GetWeaponSurfaceType() : SurfaceType_Default;
}

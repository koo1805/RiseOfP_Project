// Fill out your copyright notice in the Description page of Project Settings.


#include "AbilitySystem/GameplayCue/ROPGameplayCueNotify_HitFx.h"
#include <Animation/ROPAnimInstance.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Components/SkeletalMeshComponent.h>
#include <AbilitySystem/ROPGameplayEffectContext.h>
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
    Query.bKilled = Parameters.AggregatedSourceTags.HasTagExact(ROPGameplayTags::HitFx_Option_Dead);

    TArray<const FROPHitFxEntry*> Entries;
    FxSubsystem->GatherHitFx(Query, Entries);

    /* 무기 전용 FX (원작 WeaponCustomHitFxData) : 이 타격의 히트 데이터 행에 전용 줄이 있으면 표의 FX 위에 덧붙인다. 막은 타격에는 없다 */
    const FROPGameplayEffectContext* ROPContext = FROPGameplayEffectContext::Get(Parameters.EffectContext);
    const FName CustomHitRowName = (ROPContext && false == bGuarded) ? ROPContext->SkillHitRowName : NAME_None;
    if (const FROPHitFxRow* CustomFxRow = FxSubsystem->FindCustomHitFxRow(CustomHitRowName))
    {
        /*
         * 전용 표는 세기 칸이 일부만 채워져 있다 (원작 장미검 손잡이 페이블 : 히트 행의 세기는 VeryHeavy인데 전용 FX는 Light 칸에만 있음).
         * 그 세기 칸이 비었으면 가장 가까운 채워진 칸을 쓴다 (원작 영상에서 손잡이 타격마다 붉은 섬광이 보이는 것에 맞춘 추정)
         */
        if (const FROPHitFxEntry* CustomEntry = CustomFxRow->FindNearestEntry(Query.Level))
        {
            Entries.Add(CustomEntry);
        }
    }

    const FVector Location = Parameters.Location;
    /*
     * 기준 : 맞은 지점 -> 공격자 (수평). 피격 FX는 "+X = 공격자 쪽, Y-Z = 공격자가 보는 면"으로 만들어져 있다.
     * 서버가 주는 Normal은 맞은 부위에서 무기 쪽으로 향하는 접촉 방향이라 타격마다 옆·위로 제각각 -> 공격자를 모를 때만 쓴다
     */
    FVector ToAttacker = Attacker ? (Attacker->GetActorLocation() - Location).GetSafeNormal2D() : FVector::ZeroVector;
    if (ToAttacker.IsNearlyZero())
    {
        ToAttacker = FVector(Parameters.Normal);
    }

    FRotator Rotation = ToAttacker.IsNearlyZero() ? FRotator::ZeroRotator : ToAttacker.Rotation();

    /*
     * 베기 각도 (원작 _hit_fx_angle) : 공격자가 대상을 볼 때 칼날이 지나가는 방향. 위쪽 0, 양수 = 오른쪽, 음수 = 왼쪽 (추정)
     * 피격 FX는 불티가 날아가는 기본 방향이 112도 (오른쪽 아래)로 만들어져 있다 -> 그 차이만큼 +X 축으로 기울인다.
     * 0 = 각도 없음 (찌르기 등) -> FX 기본 방향 그대로. 막은 타격은 서버가 각도를 보내지 않는다
     */
    static constexpr float FxDefaultSlashAngle = 112.0f;
    const float HitFxAngle = (ROPContext && false == bGuarded) ? ROPContext->HitFxAngle : 0.0f;
    if (false == FMath::IsNearlyZero(HitFxAngle))
    {
        Rotation.Roll = FRotator::NormalizeAxis(FxDefaultSlashAngle - HitFxAngle);
    }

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
    const bool bGuardBroken = Parameters.AggregatedSourceTags.HasTagExact(ROPGameplayTags::HitFx_Event_Guard_Break);
    SoundQuery.Event = bPerfectGuard ? EROPHitSoundEvent::PhysicalPerfectGuard : bGuardBroken ? EROPHitSoundEvent::GuardBreak : bGuarded ? EROPHitSoundEvent::PhysicalGuard : EROPHitSoundEvent::NormalAttack;
    SoundQuery.Attribute = bFuryPerfectGuard ? FName(TEXT("FuryAttack")) : bGuarded ? FName() : Query.AttackName;
    SoundQuery.AttackerSurface = WeaponSurface;
    SoundQuery.Surface = VictimSurface;
    SoundQuery.bVictimIsPlayer = Query.bVictimIsPlayer;
    SoundQuery.Level = Query.Level;

    /* 가드가 깨진 소리는 재질을 가리지 않는 한 줄뿐이다 (원작 표) */
    if (bGuardBroken)
    {
        SoundQuery.Surface = SurfaceType_Default;
    }
    else if (bGuarded)
    {
        const EPhysicalSurface GuardWeaponSurface = GetWeaponSurface(MyTarget);
        SoundQuery.Surface = (SurfaceType_Default != GuardWeaponSurface) ? GuardWeaponSurface : VictimSurface;
    }

    USoundBase* Sound = (bGuarded || false == SoundQuery.Attribute.IsNone()) ? FxSubsystem->FindHitSound(SoundQuery) : nullptr;

    /* 무기 전용 소리 (원작 WeaponCustomHitSFxData) : 전용 줄이 있으면 표의 피격 소리 대신 낸다 */
    if (const FROPHitSoundRow* CustomSoundRow = FxSubsystem->FindCustomHitSoundRow(CustomHitRowName))
    {
        if (USoundBase* CustomSound = CustomSoundRow->GetSound(SoundQuery.Level).Get())
        {
            Sound = CustomSound;
        }
    }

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

    /* 막타 : 원작 표에서 덧붙는 소리(ADDITIONAL)라 피격 소리 위에 겹쳐 낸다. 원작 표에는 약한 두 단계에만 소리가 있다 */
    USoundBase* DeadSound = nullptr;
    if (Parameters.AggregatedSourceTags.HasTagExact(ROPGameplayTags::HitFx_Option_Dead))
    {
        FROPHitSoundQuery DeadQuery;
        DeadQuery.Event = EROPHitSoundEvent::Dead;
        DeadQuery.bVictimIsPlayer = Query.bVictimIsPlayer;
        DeadQuery.Level = Query.Level;

        DeadSound = FxSubsystem->FindHitSound(DeadQuery);
        if (DeadSound)
        {
            UGameplayStatics::PlaySoundAtLocation(MyTarget, DeadSound, Location);
        }
    }

    /* 가드 | 퍼펙트 가드 : 막은 본인 화면만 흔든다 */
    TSubclassOf<UCameraShakeBase> PlayedCameraShake;
    if (bGuarded)
    {
        const APawn* VictimPawn = Cast<APawn>(MyTarget);
        APlayerController* PlayerController = (VictimPawn && VictimPawn->IsLocallyControlled()) ? Cast<APlayerController>(VictimPawn->GetController()) : nullptr;

        const bool bGuardStrong = Parameters.AggregatedSourceTags.HasTagExact(ROPGameplayTags::HitFx_Event_Guard_Strong);
        const TSubclassOf<UCameraShakeBase> CameraShake = bPerfectGuard ? FxSubsystem->GetPerfectGuardCameraShake(bFuryPerfectGuard) : FxSubsystem->GetGuardCameraShake(bGuardBroken, bGuardStrong);
        if (PlayerController && PlayerController->PlayerCameraManager && CameraShake)
        {
            PlayerController->PlayerCameraManager->StartCameraShake(CameraShake);
            PlayedCameraShake = CameraShake;
        }
    }

    if (CVarHitFxDebug.GetValueOnGameThread() > 0)
    {
        UE_LOG(LogROPAbility, Log, TEXT("HitFx : %s | additive=%d (right %.2f, front %.2f) | %s attack=%s surface=%s weapon=%d player=%d level=%d angle=%.0f -> %s| sound=%s dead=%s custom=%s shake=%s"),
            *GetNameSafe(MyTarget), bPlayAdditive ? 1 : 0, Parameters.NormalizedMagnitude, Parameters.RawMagnitude, bGuardBroken ? TEXT("GuardBreak") : bGuarded ? TEXT("Defence") : TEXT("Hit"), *Query.AttackName.ToString(), *Query.VictimSurfaceName.ToString(), static_cast<int32>(WeaponSurface),
            Query.bVictimIsPlayer ? 1 : 0, static_cast<int32>(Query.Level), HitFxAngle, DebugSystems.IsEmpty() ? TEXT("(none) ") : *DebugSystems, *GetNameSafe(Sound), *GetNameSafe(DeadSound), *CustomHitRowName.ToString(), * GetNameSafe(PlayedCameraShake.Get()));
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

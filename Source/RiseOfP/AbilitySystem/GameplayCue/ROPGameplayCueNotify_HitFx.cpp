// Fill out your copyright notice in the Description page of Project Settings.


#include "AbilitySystem/GameplayCue/ROPGameplayCueNotify_HitFx.h"
#include <Animation/ROPAnimInstance.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Components/SkeletalMeshComponent.h>
#include <Data/Fx/ROPFxSettings.h>
#include <Data/Fx/ROPFxSubsystem.h>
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

    /* FX 조건 */
    FROPHitFxQuery Query;
    const bool bGuarded = Parameters.AggregatedSourceTags.HasTagExact(ROPGameplayTags::HitFx_Event_Guard);
    Query.Event = bGuarded ? EROPHitFxEvent::Defence : EROPHitFxEvent::NormalAttack;
    Query.AttackName = bGuarded ? FName(TEXT("Guard")) : GetAttackName(Parameters.AggregatedSourceTags);
    Query.VictimSurfaceName = GetVictimSurfaceName(MyTarget);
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

    if (CVarHitFxDebug.GetValueOnGameThread() > 0)
    {
        UE_LOG(LogROPAbility, Log, TEXT("HitFx : %s | additive=%d (right %.2f, front %.2f) | %s attack=%s surface=%s player=%d level=%d -> %s"),
            *GetNameSafe(MyTarget), bPlayAdditive ? 1 : 0, Parameters.NormalizedMagnitude, Parameters.RawMagnitude, bGuarded ? TEXT("Defence") : TEXT("Hit"), *Query.AttackName.ToString(), *Query.VictimSurfaceName.ToString(),
            Query.bVictimIsPlayer ? 1 : 0, static_cast<int32>(Query.Level), DebugSystems.IsEmpty() ? TEXT("(none)") : *DebugSystems);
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

FName UROPGameplayCueNotify_HitFx::GetVictimSurfaceName(const AActor* Victim)
{
    const ACharacter* Character = Cast<ACharacter>(Victim);
    const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
    if (nullptr == Mesh)
    {
        return NAME_None;
    }

    /* 원작처럼 캐릭터 몸 메시에 지정한 피직스 머티리얼 하나가 그 캐릭터의 재질이다 */
    const UPhysicalMaterial* PhysicalMaterial = Mesh->BodyInstance.GetSimplePhysicalMaterial();
    if (nullptr == PhysicalMaterial)
    {
        return NAME_None;
    }

    const FName* SurfaceName = GetDefault<UROPFxSettings>()->HitFxSurfaceNames.Find(PhysicalMaterial->SurfaceType);
    return SurfaceName ? *SurfaceName : NAME_None;
}

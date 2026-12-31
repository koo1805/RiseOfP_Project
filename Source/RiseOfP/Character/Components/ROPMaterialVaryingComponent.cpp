// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPMaterialVaryingComponent.h"
#include <Character/ROPCharacterBase.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Components/MeshComponent.h>
#include <Components/SkeletalMeshComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Materials/MaterialInstanceDynamic.h>
#include <Materials/MaterialInterface.h>
#include <Weapon/ROPWeaponBase.h>

UROPMaterialVaryingComponent::UROPMaterialVaryingComponent()
{
    /* 재생 중인 항목이 있을 때만 틱한다 */
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UROPMaterialVaryingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    /* 시작한 순서대로 넣는다 : 같은 파라미터는 나중에 시작한 항목이 덮는다 */
    for (int32 Index = 0; Index < Playbacks.Num(); ++Index)
    {
        FROPMaterialVaryingPlayback& Playback = Playbacks[Index];
        bool bFinished = false;

        /* 대상 메시가 모두 사라졌으면(분신이 없어짐 등) 끝 */
        Playback.Materials.RemoveAll([](const TWeakObjectPtr<UMaterialInstanceDynamic>& Material) { return !Material.IsValid(); });
        if (!Playback.Data || Playback.Materials.Num() == 0)
        {
            bFinished = true;
        }
        else if (Playback.bFadingOut)
        {
            /* 끊김 : 멈춘 값에서 원래 값으로 */
            Playback.FadeElapsed += DeltaTime;
            const float Alpha = InterruptFadeTime > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(Playback.FadeElapsed / InterruptFadeTime, 0.f, 1.f) : 1.f;
            ApplyPlayback(Playback, Alpha);
            bFinished = Alpha >= 1.f;
        }
        else
        {
            Playback.Elapsed += DeltaTime;
            ApplyPlayback(Playback, 0.f);

            /* 구간이 끝난 항목은 커브를 끝까지 재생하면 마지막 값을 남기고 사라진다 */
            bFinished = Playback.bReleased && Playback.Elapsed * Playback.Data->TimeScale >= Playback.CurveLength;
            if (bFinished)
            {
                const UObject* FinishedSource = Playback.SourceObject;
                FinishedPlaybacks.RemoveAll([FinishedSource](const FROPMaterialVaryingPlayback& Finished) { return Finished.SourceObject == FinishedSource; });
                FinishedPlaybacks.Add(Playback);
            }
        }

        if (bFinished)
        {
            Playbacks.RemoveAt(Index);
            --Index;
        }
    }

    if (Playbacks.Num() == 0)
    {
        SetComponentTickEnabled(false);
    }
}

void UROPMaterialVaryingComponent::Play(int32 SourceId, const UObject* SourceObject, const UROPMaterialVaryingData* Data, USkeletalMeshComponent* CalledMesh,
    EROPMaterialVaryingTarget Target, bool bCleanOnEnd, bool bReverse)
{
    /* 순수 연출 : 데디케이티드 서버는 그리지 않는다 */
    if (!Data || !CalledMesh || IsNetMode(NM_DedicatedServer))
    {
        return;
    }

    TArray<UMeshComponent*> Meshes;
    ResolveTargetMeshes(CalledMesh, Target, Meshes);

    FROPMaterialVaryingPlayback Playback;
    GatherMaterials(Meshes, *Data, Playback.Materials);
    if (Playback.Materials.Num() == 0)
    {
        return;
    }

    Playback.SourceId = SourceId;
    Playback.SourceObject = SourceObject;
    Playback.Data = Data;
    Playback.CurveLength = GetCurveLength(*Data);
    Playback.bCleanOnEnd = bCleanOnEnd;
    Playback.bReverse = bReverse;

    /* 첫 값은 바로 넣는다 (다음 틱까지 이전 값이 보이지 않게) */
    ApplyPlayback(Playback, 0.f);
    Playbacks.Add(MoveTemp(Playback));
    SetComponentTickEnabled(true);
}

void UROPMaterialVaryingComponent::Stop(int32 SourceId, const UObject* SourceObject, bool bInterrupted)
{
    const int32 Index = Playbacks.IndexOfByPredicate([SourceId, SourceObject](const FROPMaterialVaryingPlayback& Playback)
    {
        return Playback.SourceId == SourceId && Playback.SourceObject == SourceObject && !Playback.bReleased && !Playback.bFadingOut;
    });
    if (Index == INDEX_NONE)
    {
        return;
    }

    FROPMaterialVaryingPlayback& Playback = Playbacks[Index];
    if (bInterrupted)
    {
        /* 몽타주가 끊김 : 지금 값에서 원래 값으로 돌아간다 */
        Playback.bFadingOut = true;
        Playback.FadeElapsed = 0.f;
    }
    else if (Playback.bCleanOnEnd)
    {
        /* 즉시 원래 값으로 */
        ApplyPlayback(Playback, 1.f);
        Playbacks.RemoveAt(Index);
    }
    else
    {
        /* 커브를 끝까지 재생하고 사라진다 */
        Playback.bReleased = true;
    }
}

void UROPMaterialVaryingComponent::ClearRemainingValues()
{
    for (const FROPMaterialVaryingPlayback& Finished : FinishedPlaybacks)
    {
        ApplyPlayback(Finished, 1.f);
    }
    FinishedPlaybacks.Reset();

    /* 같은 파라미터를 쓰는 재생 중인 연출의 값은 다시 넣는다 (다음 틱까지 원래 값이 보이지 않게) */
    for (const FROPMaterialVaryingPlayback& Playback : Playbacks)
    {
        if (!Playback.bFadingOut)
        {
            ApplyPlayback(Playback, 0.f);
        }
    }
}

void UROPMaterialVaryingComponent::ResolveTargetMeshes(USkeletalMeshComponent* CalledMesh, EROPMaterialVaryingTarget Target, TArray<UMeshComponent*>& OutMeshes) const
{
    const AROPCharacterBase* Character = Cast<AROPCharacterBase>(GetOwner());
    USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
    if (!Character || !Body || !CalledMesh)
    {
        return;
    }

    /* 분신 메시에서 불렸으면 그 분신이 기준, 아니면 본체 몸 메시가 기준 */
    const bool bCalledFromCopy = CalledMesh != Body;
    USkeletalMeshComponent* BaseMesh = bCalledFromCopy ? CalledMesh : Body;

    /* 기준 메시 + 거기 붙은 캐릭터 소유 메시 (머리카락·얼굴, 분신이면 무기 복사본 포함) */
    auto AddBaseWithChildren = [Character, &OutMeshes](USkeletalMeshComponent* Base)
    {
        /* GetChildrenComponents는 넘겨받은 배열을 비우고 채운다 */
        TArray<USceneComponent*> BaseChildren;
        Base->GetChildrenComponents(true, BaseChildren);
        OutMeshes.Add(Base);
        for (USceneComponent* Child : BaseChildren)
        {
            UMeshComponent* ChildMesh = Cast<UMeshComponent>(Child);
            if (ChildMesh && ChildMesh->GetOwner() == Character)
            {
                OutMeshes.Add(ChildMesh);
            }
        }
    };

    auto AddActorMeshes = [&OutMeshes](const AActor* TargetActor)
    {
        if (TargetActor)
        {
            TInlineComponentArray<UMeshComponent*> ActorMeshes(TargetActor);
            OutMeshes.Append(ActorMeshes);
        }
    };

    const UROPEquipmentActorComponent* EquipmentComp = Character->GetEquipmentActorComponent();
    const AActor* WeaponR = EquipmentComp ? EquipmentComp->GetEquipmentActor(ROPGameplayTags::Item_EquipmentSlots_Weapons) : nullptr;
    const AActor* LegionArm = EquipmentComp ? EquipmentComp->GetEquipmentActor(ROPGameplayTags::Item_EquipmentSlots_LegionArm) : nullptr;

    switch (Target)
    {
    case EROPMaterialVaryingTarget::All:
        AddBaseWithChildren(BaseMesh);
        if (!bCalledFromCopy && EquipmentComp)
        {
            for (const FROPEquipmentActorEntry& Entry : EquipmentComp->GetEquipmentActorEntries())
            {
                AddActorMeshes(Entry.Actor);
            }
        }
        break;

    case EROPMaterialVaryingTarget::Character:
        AddBaseWithChildren(BaseMesh);

        /* 리전암은 별도 액터지만 몸의 일부로 친다 (분신의 팔은 캐릭터 소유 복사본이라 위에서 이미 들어간다) */
        if (!bCalledFromCopy)
        {
            AddActorMeshes(LegionArm);
        }
        break;

    case EROPMaterialVaryingTarget::Body:
        OutMeshes.Add(BaseMesh);
        break;

    case EROPMaterialVaryingTarget::Weapon_R:
        AddActorMeshes(WeaponR);
        break;

    case EROPMaterialVaryingTarget::Weapon_L:
        AddActorMeshes(EquipmentComp ? EquipmentComp->GetEquipmentActor(ROPGameplayTags::Item_EquipmentSlots_WeaponSub) : nullptr);
        break;

    case EROPMaterialVaryingTarget::Blade_R:
        if (const AROPWeaponBase* Weapon = Cast<AROPWeaponBase>(WeaponR))
        {
            if (USkeletalMeshComponent* Blade = Weapon->GetBladeMeshComponent())
            {
                OutMeshes.Add(Blade);
            }
        }
        break;

    case EROPMaterialVaryingTarget::Handle_R:
        if (const AROPWeaponBase* Weapon = Cast<AROPWeaponBase>(WeaponR))
        {
            if (USkeletalMeshComponent* Handle = Weapon->GetHandleMeshComponent())
            {
                OutMeshes.Add(Handle);
            }
        }
        break;

    case EROPMaterialVaryingTarget::CopyMesh:
        if (bCalledFromCopy)
        {
            AddBaseWithChildren(BaseMesh);
        }
        else
        {
            Character->GetCopyMeshComponents(OutMeshes);
        }
        break;
    }
}

void UROPMaterialVaryingComponent::GatherMaterials(const TArray<UMeshComponent*>& Meshes, const UROPMaterialVaryingData& Data, TArray<TWeakObjectPtr<UMaterialInstanceDynamic>>& OutMaterials) const
{
    for (UMeshComponent* Mesh : Meshes)
    {
        if (!Mesh)
        {
            continue;
        }

        for (int32 MaterialIndex = 0; MaterialIndex < Mesh->GetNumMaterials(); ++MaterialIndex)
        {
            /* 슬롯 이름이 지정돼 있으면 그 슬롯만 */
            if (Data.MaterialSlotNames.Num() > 0)
            {
                const bool bSlotMatched = Data.MaterialSlotNames.ContainsByPredicate([Mesh, MaterialIndex](const FName& SlotName)
                {
                    return Mesh->GetMaterialIndex(SlotName) == MaterialIndex;
                });
                if (!bSlotMatched)
                {
                    continue;
                }
            }

            /* 이 연출의 파라미터가 하나도 없는 머티리얼은 건드리지 않는다 */
            UMaterialInterface* Material = Mesh->GetMaterial(MaterialIndex);
            if (!Material || !HasAnyParameter(*Material, Data))
            {
                continue;
            }

            /* 이미 동적 인스턴스면 그대로 쓰고, 아니면 만들어 그 슬롯에 넣는다 */
            UMaterialInstanceDynamic* DynamicMaterial = Cast<UMaterialInstanceDynamic>(Material);
            if (!DynamicMaterial)
            {
                DynamicMaterial = Mesh->CreateAndSetMaterialInstanceDynamic(MaterialIndex);
            }
            if (DynamicMaterial)
            {
                OutMaterials.AddUnique(DynamicMaterial);
            }
        }
    }
}

void UROPMaterialVaryingComponent::ApplyPlayback(const FROPMaterialVaryingPlayback& Playback, float RestoreAlpha) const
{
    if (!Playback.Data)
    {
        return;
    }

    const UROPMaterialVaryingData& Data = *Playback.Data;
    const float ScaledTime = Playback.Elapsed * Data.TimeScale;
    const float Time = Playback.bReverse ? FMath::Max(Playback.CurveLength - ScaledTime, 0.f) : ScaledTime;

    for (const TWeakObjectPtr<UMaterialInstanceDynamic>& WeakMaterial : Playback.Materials)
    {
        UMaterialInstanceDynamic* Material = WeakMaterial.Get();
        const UMaterialInterface* Parent = Material ? Material->Parent.Get() : nullptr;
        if (!Material || !Parent)
        {
            continue;
        }

        for (const FROPMaterialVaryingScalar& Scalar : Data.ScalarValues)
        {
            float NewValue = Scalar.Evaluate(Time);
            if (RestoreAlpha > 0.f)
            {
                /* 원래 값 = 동적 인스턴스의 부모가 가진 값. 그 파라미터가 없는 머티리얼이면 건드리지 않는다 */
                float OriginalValue = 0.f;
                if (!Parent->GetScalarParameterValue(FHashedMaterialParameterInfo(Scalar.ParameterName), OriginalValue))
                {
                    continue;
                }
                NewValue = FMath::Lerp(NewValue, OriginalValue, RestoreAlpha);
            }
            Material->SetScalarParameterValue(Scalar.ParameterName, NewValue);
        }

        for (const FROPMaterialVaryingColor& Color : Data.ColorValues)
        {
            FLinearColor NewValue = Color.Evaluate(Time);
            if (RestoreAlpha > 0.f)
            {
                FLinearColor OriginalValue = FLinearColor::Black;
                if (!Parent->GetVectorParameterValue(FHashedMaterialParameterInfo(Color.ParameterName), OriginalValue))
                {
                    continue;
                }
                NewValue = FMath::Lerp(NewValue, OriginalValue, RestoreAlpha);
            }
            Material->SetVectorParameterValue(Color.ParameterName, NewValue);
        }
    }
}

bool UROPMaterialVaryingComponent::HasAnyParameter(const UMaterialInterface& Material, const UROPMaterialVaryingData& Data)
{
    for (const FROPMaterialVaryingScalar& Scalar : Data.ScalarValues)
    {
        float ScalarValue = 0.f;
        if (Material.GetScalarParameterValue(FHashedMaterialParameterInfo(Scalar.ParameterName), ScalarValue))
        {
            return true;
        }
    }
    for (const FROPMaterialVaryingColor& Color : Data.ColorValues)
    {
        FLinearColor ColorValue = FLinearColor::Black;
        if (Material.GetVectorParameterValue(FHashedMaterialParameterInfo(Color.ParameterName), ColorValue))
        {
            return true;
        }
    }
    return false;
}

float UROPMaterialVaryingComponent::GetCurveLength(const UROPMaterialVaryingData& Data)
{
    float Length = 0.f;
    for (const FROPMaterialVaryingScalar& Scalar : Data.ScalarValues)
    {
        const FRichCurve* Curve = Scalar.CurveValue.GetRichCurveConst();
        if (Curve && Curve->GetNumKeys() > 0)
        {
            Length = FMath::Max(Length, Curve->GetLastKey().Time);
        }
    }
    for (const FROPMaterialVaryingColor& Color : Data.ColorValues)
    {
        for (const FRichCurve& Curve : Color.CurveValue.ColorCurves)
        {
            if (Curve.GetNumKeys() > 0)
            {
                Length = FMath::Max(Length, Curve.GetLastKey().Time);
            }
        }
    }
    return Length;
}

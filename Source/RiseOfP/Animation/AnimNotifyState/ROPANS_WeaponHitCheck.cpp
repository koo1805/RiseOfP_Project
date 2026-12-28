// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/AnimNotifyState/ROPANS_WeaponHitCheck.h"
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Weapon/ROPWeaponBase.h>

#include <Components/CapsuleComponent.h>
#include <Components/SkeletalMeshComponent.h>

UROPANS_WeaponHitCheck::UROPANS_WeaponHitCheck()
{
#if WITH_EDITORONLY_DATA
    // 소켓 도형 판정(빨강)과 구분되게 주황
    NotifyColor = FColor(255, 150, 40, 255);
#endif
}

bool UROPANS_WeaponHitCheck::BuildWorldShapes(const USkeletalMeshComponent* MeshComp, TArray<FROPHitCheckWorldShape>& OutShapes) const
{
    OutShapes.Reset();

    const AROPWeaponBase* Weapon = FindWeapon(MeshComp);
    if (nullptr == Weapon)
    {
        return false;
    }

    FROPHitCheckWorldShape Shape;

    if (bUseBladeCapsule && MakeCapsuleShape(Weapon->GetBladeCollisionComponent(), Shape))
    {
        OutShapes.Add(Shape);
    }

    if (bUseHandleCapsule && MakeCapsuleShape(Weapon->GetHandleCollisionComponent(), Shape))
    {
        OutShapes.Add(Shape);
    }

    return OutShapes.Num() > 0;
}

FName UROPANS_WeaponHitCheck::GetShapeBoneName(const USkeletalMeshComponent* MeshComp) const
{
    const AROPWeaponBase* Weapon = FindWeapon(MeshComp);
    const USceneComponent* WeaponRoot = Weapon ? Weapon->GetRootComponent() : nullptr;

    // 이 메쉬에 붙어 있지 않으면 애니메이션으로 위치를 계산 할 수 없음
    if (nullptr == WeaponRoot || WeaponRoot->GetAttachParent() != MeshComp)
    {
        return NAME_None;
    }

    // 소켓이면 소켓이 붙은 본 / 본 이름이면 그대로
    return MeshComp->GetSocketBoneName(WeaponRoot->GetAttachSocketName());
}

FString UROPANS_WeaponHitCheck::GetNotifyName_Implementation() const
{
    const FString HandName = UEnum::GetDisplayValueAsText(WeaponAttachPoint).ToString();

    FString CapsuleName;
    if (bUseBladeCapsule && bUseHandleCapsule)
    {
        CapsuleName = TEXT("Blade+Handle");
    }
    else if (bUseBladeCapsule)
    {
        CapsuleName = TEXT("Blade");
    }
    else if (bUseHandleCapsule)
    {
        CapsuleName = TEXT("Handle");
    }
    else
    {
        CapsuleName = TEXT("None");
    }

    return FString::Printf(TEXT("Weapon Hit [%s] %s #%d"), *HandName, *CapsuleName, HitIndex);
}

const AROPWeaponBase* UROPANS_WeaponHitCheck::FindWeapon(const USkeletalMeshComponent* MeshComp) const
{
    const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    const UROPEquipmentActorComponent* EquipmentComp = Owner ? Owner->FindComponentByClass<UROPEquipmentActorComponent>() : nullptr;
    if (nullptr == EquipmentComp)
    {
        return nullptr;
    }

    // 손 -> 장비 슬롯
    const FGameplayTag SlotTag = (WeaponAttachPoint == EROPWeaponAttachPoint::Left) ? ROPGameplayTags::Item_EquipmentSlots_WeaponSub : ROPGameplayTags::Item_EquipmentSlots_Weapons;

    // 무기 액터는 저장하지 않고 매번 찾음 (공격 중 무기 전환으로 이전 액터가 파괴될 수 있음)
    return Cast<AROPWeaponBase>(EquipmentComp->GetEquipmentActor(SlotTag));
}

bool UROPANS_WeaponHitCheck::MakeCapsuleShape(const UCapsuleComponent* Capsule, FROPHitCheckWorldShape& OutShape)
{
    if (nullptr == Capsule || false == Capsule->IsRegistered())
    {
        return false;
    }

    // 무기 BP에 지정한 캡슐 크기 그대로 반영
    const float Radius = Capsule->GetScaledCapsuleRadius();
    if (Radius <= 0.0f)
    {
        return false;
    }

    const float HalfHeight = FMath::Max(Capsule->GetScaledCapsuleHalfHeight(), Radius);
    const float SegmentHalfLength = HalfHeight - Radius;

    const FTransform& Transform = Capsule->GetComponentTransform();
    const FVector Axis = Transform.GetRotation().GetAxisZ();

    OutShape = FROPHitCheckWorldShape();
    OutShape.ShapeType = EROPHitCheckShapeType::Capsule;
    OutShape.Center = Transform.GetLocation();
    OutShape.Rotation = Transform.GetRotation();
    OutShape.Radius = Radius;
    OutShape.PointA = OutShape.Center - Axis * SegmentHalfLength;
    OutShape.PointB = OutShape.Center + Axis * SegmentHalfLength;

    return true;
}

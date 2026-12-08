// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPActionGroupComponent.h"
#include <Animation/AnimInstance.h>
#include <Animation/AnimMontage.h>
#include <Components/SkeletalMeshComponent.h>
#include <GameFramework/Character.h>
#include <Data/ActionGroup/ROPActionGroupData.h>

UROPActionGroupComponent::UROPActionGroupComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UROPActionGroupComponent::BeginPlay()
{
    Super::BeginPlay();

    /* 복제된 장비 정보로 이미 그룹이 지정된 경우(클라이언트)는 덮어쓰지 않는다 */
    if (!CurrentActionGroup)
    {
        SetActionGroup(nullptr);
    }
}

#pragma region[Member Functions]
void UROPActionGroupComponent::SetActionGroup(const UROPActionGroupData* NewActionGroup)
{
    /* 지정된 그룹이 없으면 기본 그룹 */
    const UROPActionGroupData* TargetActionGroup = NewActionGroup ? NewActionGroup : DefaultActionGroup.Get();

    /* 연결할 레이어 : 대상 그룹의 레이어 → 없으면 기본 그룹의 레이어 → 그것도 없으면 그대로 */
    TSubclassOf<UAnimInstance> AnimLayerClass = TargetActionGroup ? TargetActionGroup->LocomotionAnimLayerClass : nullptr;
    if (!AnimLayerClass && DefaultActionGroup)
    {
        AnimLayerClass = DefaultActionGroup->LocomotionAnimLayerClass;
    }

    LinkAnimLayer(AnimLayerClass);

    if (CurrentActionGroup == TargetActionGroup)
    {
        return;
    }

    CurrentActionGroup = TargetActionGroup;
    OnActionGroupChanged.Broadcast(CurrentActionGroup);
}

UAnimMontage* UROPActionGroupComponent::GetMontage(const FName& ActionName) const
{
    if (CurrentActionGroup)
    {
        if (UAnimMontage* Montage = CurrentActionGroup->FindActionMontage(ActionName))
        {
            return Montage;
        }
    }

    const TObjectPtr<UAnimMontage>* CommonMontage = CommonMontages.Find(ActionName);
    return CommonMontage ? CommonMontage->Get() : nullptr;
}

void UROPActionGroupComponent::LinkAnimLayer(TSubclassOf<UAnimInstance> AnimLayerClass)
{
    if (!AnimLayerClass || AnimLayerClass == LinkedAnimLayerClass)
    {
        return;
    }

    const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
    USkeletalMeshComponent* Mesh = OwnerCharacter ? OwnerCharacter->GetMesh() : nullptr;
    if (!Mesh || !Mesh->GetAnimInstance())
    {
        return;
    }

    /* 같은 레이어 인터페이스를 구현한 기존 레이어는 새 레이어로 바뀐다 */
    Mesh->LinkAnimClassLayers(AnimLayerClass);
    LinkedAnimLayerClass = AnimLayerClass;
}
#pragma endregion

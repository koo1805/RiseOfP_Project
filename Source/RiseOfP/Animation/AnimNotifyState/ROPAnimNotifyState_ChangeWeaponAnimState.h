// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <GameplayTagContainer.h>
#include "ROPAnimNotifyState_ChangeWeaponAnimState.generated.h"

class UROPWeaponAnimInstance;

/* 상태 이름을 넣을 무기 부위 (원작 ELWeaponPartType) */
UENUM()
enum class EROPWeaponAnimPart : uint8
{
    All,
    HandleOnly,
    BladeOnly,
};

/*
 * 무기 애니 상태 구간 (원작 LAnimNotifyState_ChangeWeaponAnimState 자리에 놓는다)
 *
 * 구간 동안 캐릭터가 든 무기의 애니 상태 이름을 AnimStateName으로 덮어쓴다 (UROPWeaponAnimInstance).
 * 각 머신이 자기 몽타주에 맞춰 처리하므로, 서버가 붙이는 상태 태그가 늦게 도착해도 손동작과 무기 모습이 맞는다.
 *
 * 노티파이는 상태를 갖지 않는다. 요청의 저장·해제는 무기 애님 인스턴스가 (몽타주 인스턴스 ID, 이 노티파이)로 짝지어 한다.
 */
UCLASS(meta = (DisplayName = "Change Weapon Anim State (ROP)"))
class RISEOFP_API UROPAnimNotifyState_ChangeWeaponAnimState : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_ChangeWeaponAnimState();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

public:
    /* 구간 동안 쓸 상태 이름 (뜻은 무기 ABP가 정한다) */
    UPROPERTY(EditAnywhere, Category = "Weapon")
    FName AnimStateName;

    /* 대상 부위 */
    UPROPERTY(EditAnywhere, Category = "Weapon")
    EROPWeaponAnimPart WeaponPart = EROPWeaponAnimPart::All;

    /* 대상 무기의 장비 슬롯 묶음 */
    UPROPERTY(EditAnywhere, Category = "Weapon", meta = (Categories = "Item.EquipmentSlots"))
    FGameplayTag SlotTag;

private:
    /* 이 캐릭터가 든 무기에서 대상 부위의 무기 애님 인스턴스를 모은다 */
    void GatherWeaponAnimInstances(const USkeletalMeshComponent* MeshComp, TArray<UROPWeaponAnimInstance*>& OutAnimInstances) const;
};

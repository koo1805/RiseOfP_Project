// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <GameplayTagContainer.h>
#include "ROPAnimNotifyState_WeaponHide.generated.h"

/*
 * 구간 동안 장비 액터(기본 = 무기)를 숨기는 노티파이. 원작 LAnimNotifyState_WeaponHide 대응.
 * 원작 무기 전환 몽타주 MT_EquipWeapon은 0 ~ 0.234초 구간에 이 노티파이가 있어, 그 구간이 끝나는 시점에 새 무기가 보인다.
 * 몽타주는 각 머신에서 재생되므로 숨김도 각 머신에서 따로 처리한다 (복제하지 않는다).
 * 몽타주가 중간에 끊겨도 구간 끝 처리가 불려 무기는 다시 보인다.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Weapon Hide (ROP)"))
class RISEOFP_API UROPAnimNotifyState_WeaponHide : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_WeaponHide();

    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    /* 메시 소유 액터의 장비 액터 컴포넌트에 숨김 / 보이기 요청 */
    void SetHidden(USkeletalMeshComponent* MeshComp, bool bHidden) const;

public:
    /* 숨길 장비 종류 (장비 액터 컴포넌트의 키. 기본 = 무기 묶음) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponHide", meta = (Categories = "Item.EquipmentSlots"))
    FGameplayTag SlotTag;
};

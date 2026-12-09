// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelInteraction.generated.h"

/**
 * 상호작용 안내 ViewModel (HUD UIW_Alert_Interaction)
 *
 * AROPHUD가 로컬 플레이어 캐릭터의 상호작용자 캡슐(UROPInteractorComponent) 대상이 바뀔 때 채운다.
 *  - bHasTarget       : 상호작용 대상이 있는지 (UIW_HUD에서 UIW_Alert_Interaction.OnHasTargetChanged에 바인딩)
 *  - InteractionText  : 리치 텍스트 스타일을 씌운 안내 문구 (예 : <Info_M>일으키다.</>, UIW_Alert_Interaction.SetInteractionText에 바인딩)
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelInteraction : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    void SetHasTarget(bool bNewValue);
    void SetInteractionText(const FText& NewValue);

    bool GetHasTarget() const { return bHasTarget; }
    FText GetInteractionText() const { return InteractionText; }

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetHasTarget, Setter = SetHasTarget, meta = (AllowPrivateAccess = "true"))
    bool bHasTarget = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    FText InteractionText;
};

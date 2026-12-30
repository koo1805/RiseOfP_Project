// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <LevelObject/ROPLevelObject.h>
#include <Character/Interface/ROPInteractableInterface.h>
#include <UI/Defines/ROPUIStructs.h>
#include "ROPLegionArmMachine.generated.h"

class UROPInteractableComponent;

/**
 * 리전 암 공작 기계 (호텔의 베니니의 공작 기계, 원작 BP_Quest_LegionArmMachine)
 *
 * 리전 암은 이 기계에서만 바꿀 수 있다.
 * 상호작용하면 Event.Interact.LegionArmMachine을 돌려준다 → 사용 Ability(UROPGA_UseLegionArmMachine)가 발동해 메뉴를 띄운다.
 *
 * 레벨에 배치하는 액터이고 복제하지 않는다 (상태가 없다). 모양은 BP 자식이 컴포넌트로 추가한다.
 */
UCLASS()
class RISEOFP_API AROPLegionArmMachine : public AROPLevelObject, public IROPInteractableInterface
{
    GENERATED_BODY()

public:
    AROPLegionArmMachine();

#pragma region [IROPInteractableInterface]
public:
    virtual FGameplayTag GetInteractionEventTag(const AActor* Interactor) const override;
    virtual FVector GetInteractionLocation() const override;
    virtual float GetInteractionRadius() const override;
    virtual FText GetInteractionDisplayName() const override { return DisplayName; }
#pragma endregion

#pragma region [Member Functions]
public:
    /* 메뉴에 보일 내용 (메뉴를 띄우는 것은 사용 Ability가 HUD에 요청한다) */
    const FText& GetMenuDescription() const { return MenuDescription; }
    const TArray<FROPUIMenuEntry>& GetMenuEntries() const { return MenuEntries; }
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 표시 이름이자 메뉴 제목 (예 : 베니니의 공작 기계) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LegionArmMachine")
    FText DisplayName;

    /* 메뉴 아래쪽 설명 문구 (예 : 베니니의 공작 기계를 살펴본다) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LegionArmMachine|Menu")
    FText MenuDescription;

    /* 메뉴 항목 (위에서부터) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LegionArmMachine|Menu", meta = (Categories = "UI.Menu.LegionArmMachine"))
    TArray<FROPUIMenuEntry> MenuEntries;
#pragma endregion

#pragma region [Components]
protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot;

    /* 상호작용 대상 트리거. 구의 중심이 거리 판정의 기준점이다 (기계 앞면에 둔다) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UROPInteractableComponent> InteractableComponent;
#pragma endregion
};

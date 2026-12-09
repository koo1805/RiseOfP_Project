// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UObject/Interface.h>
#include <GameplayTagContainer.h>
#include "ROPInteractableInterface.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UROPInteractableInterface : public UInterface
{
    GENERATED_BODY()
};

/**
 * 상호작용 대상이 될 수 있는 액터가 구현한다. (레벨 오브젝트, 기절한 플레이어 등)
 * 대상 액터에는 대상 트리거(UROPInteractableComponent)도 있어야 상호작용자 캡슐(UROPInteractorComponent)에 감지된다.
 *
 * 같은 판정을 후보 고르기(조작 중인 클라이언트)와 서버 검증(상호작용 어빌리티)이 함께 쓴다.
 */
class RISEOFP_API IROPInteractableInterface
{
    GENERATED_BODY()

public:
    /**
     * 이 상호작용자가 지금 상호작용하면 보낼 이벤트 태그 (예 : Event.Interact.Revive).
     * 빈 태그면 지금은 상호작용할 수 없다.
     * 가능 여부가 바뀌면 대상 트리거의 NotifyInteractionStateChanged()를 불러 후보 목록을 다시 계산하게 한다.
     */
    virtual FGameplayTag GetInteractionEventTag(const AActor* Interactor) const { return FGameplayTag(); }

    /* 거리 판정과 UI 표시 기준점 (월드). 기본 = 액터 위치 */
    virtual FVector GetInteractionLocation() const;

    /**
     * 대상의 표시 이름 (예 : NPC 이름). 기본은 빈 문구.
     * 안내 문구는 HUD가 이벤트 태그로 정하고(AROPHUD::InteractionTexts), 문구의 {Name} 자리에 이 이름을 넣는다.
     */
    virtual FText GetInteractionDisplayName() const { return FText::GetEmpty(); }
};

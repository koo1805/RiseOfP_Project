// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/SphereComponent.h>
#include "ROPInteractableComponent.generated.h"

class UROPInteractableComponent;

/* 상호작용 가능 여부가 바뀌었을 때 (이 트리거) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnInteractionStateChanged, UROPInteractableComponent* /*Interactable*/);

/**
 * 상호작용 대상 트리거 (구체, 프로필 ROPInteractable)
 *
 * 상호작용자 캡슐(UROPInteractorComponent, 프로필 ROPInteractCapsule)과만 겹친다.
 * 소유 액터는 IROPInteractableInterface를 구현해야 후보가 된다.
 *
 * 트리거에 들어와 있는 동안 상호작용 가능 여부가 바뀌면(예 : 기절 태그가 붙거나 빠짐)
 * 겹침 이벤트가 따로 오지 않으므로, 소유 액터가 NotifyInteractionStateChanged()를 불러 알려야 한다.
 * (태그처럼 복제되는 값으로 판단한다면 클라이언트에서도 불러야 한다)
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPInteractableComponent : public USphereComponent
{
    GENERATED_BODY()

public:
    UROPInteractableComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

#pragma region[Member Functions]
public:
    /* 상호작용 가능 여부가 바뀌었음을 알린다 (그 머신에서 이 트리거와 겹쳐 있는 상호작용자가 대상을 다시 고른다) */
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void NotifyInteractionStateChanged();

    /* 트리거 콜리전을 켜고 끈다. 끄면 겹쳐 있던 상호작용자에게서 빠진다 */
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void SetInteractionEnabled(bool bEnabled);

public:
    /* 상호작용 가능 여부가 바뀌었을 때 */
    FROPOnInteractionStateChanged OnInteractionStateChanged;
#pragma endregion
};

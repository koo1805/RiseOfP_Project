#pragma once

#include <CoreMinimal.h>
#include <Character/ROPCharacterBase.h>
#include <Character/Interface/ROPInteractableInterface.h>
#include <UI/Defines/ROPUIStructs.h>
#include "ROPNPCBase.generated.h"

class UROPInteractableComponent;

/**
 * NPC 베이스
 *
 * InteractionEventTag를 정한 NPC만 상호작용할 수 있다 (비어 있으면 대상이 되지 않는다).
 * 태그를 트리거로 가진 상호작용 Ability가 발동해 이 NPC의 메뉴 내용을 HUD에 띄운다.
 */
UCLASS()
class RISEOFP_API AROPNPCBase : public AROPCharacterBase, public IROPInteractableInterface
{
    GENERATED_BODY()

public:
    AROPNPCBase(const FObjectInitializer& ObjectInitializer);

#pragma region [IROPInteractableInterface]
public:
    virtual FGameplayTag GetInteractionEventTag(const AActor* Interactor) const override { return InteractionEventTag; }
    virtual FVector GetInteractionLocation() const override;
    virtual float GetInteractionRadius() const override;
    virtual FText GetInteractionDisplayName() const override { return DisplayName; }
#pragma endregion

#pragma region [Member Functions]
public:
    /* 메뉴에 보일 내용 (메뉴를 띄우는 것은 상호작용 Ability가 HUD에 요청한다) */
    const FText& GetMenuDescription() const { return MenuDescription; }
    const TArray<FROPUIMenuEntry>& GetMenuEntries() const { return MenuEntries; }
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 상호작용하면 보낼 이벤트 (예 : Event.Interact.Sophia). 비어 있으면 상호작용할 수 없다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Interaction", meta = (Categories = "Event.Interact"))
    FGameplayTag InteractionEventTag;

    /* 표시 이름이자 메뉴 제목 (예 : 소피아) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Interaction")
    FText DisplayName;

    /* 메뉴 아래쪽 설명 문구 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Menu")
    FText MenuDescription;

    /* 메뉴 항목 (위에서부터) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Menu", meta = (Categories = "UI.Menu"))
    TArray<FROPUIMenuEntry> MenuEntries;
#pragma endregion

#pragma region [Components]
protected:
    /* 상호작용 대상 트리거. 구의 중심이 거리 판정의 기준점이다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UROPInteractableComponent> InteractableComponent;
#pragma endregion
};
// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ROPGameplayAbility.h"
#include "Item/Data/Property/ROPItemProperty.h"
#include "ROPGA_ItemUse.generated.h"

struct FROPItemProperty_SlotItem;
class UAnimMontage;
class UGameplayEffect;
class UROPInventoryManagerComponent;
/**
 * 아이템 사용 어빌리티 (퀵슬롯 단축키와 인벤토리 메뉴가 같이 쓴다)
 *
 *  1. 사용할 항목(EntryId)은 발동 요청에 실려 온다.
 *     - 단축키 : FillActivationEventData가 활성 퀵슬롯의 항목을 담는다
 *     - 인벤토리 메뉴 : 고른 항목을 HUD가 담는다 (퀵슬롯에 없어도 된다)
 *     묶음 안 슬롯 전환 응답을 기다리는 중이면 발동하지 않는다
 *  2. 발동 시점에 항목을 확정한다 (UsingEntryId). 사용 중에 묶음 / 슬롯을 바꿔도 이번 사용은 그 항목으로 끝난다.
 *  3. 항목의 SlotItem 속성에서 UseMode와 사용 몽타주를 찾는다.
 *     - Instant : 몽타주의 Event.Ability.Item.UseItem 노티파이 시점에 서버가 UseItem (OnUse 순간 효과 + 1개 소모)
 *                 몽타주가 없으면 발동 즉시 UseItem
 *     - Hold    : 노티파이(Event.Ability.Item.UseItem) 시점에 서버가 BeginUseItem (OnUse 지속 효과).
 *                 입력을 떼면 End 섹션으로 넘기고 어빌리티는 바로 종료 → 서버가 EndUseItem.
 *                 End 애니메이션은 어빌리티와 상관없이 끝까지 재생된다. 루프 중 취소되면 몽타주를 멈춘다
 *  4. 효과 적용 / 소모는 서버에서만 한다. 결과(수량, 슬롯)는 인벤토리 복제로 클라이언트에 전달된다.
 */
UCLASS()
class RISEOFP_API UROPGA_ItemUse : public UROPGameplayAbility
{
    GENERATED_BODY()
    
public:
    UROPGA_ItemUse();
    
public:
    virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
    
    virtual void OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger) override;
    
    /* 단축키로 발동할 때 : 활성 퀵슬롯의 항목을 발동 요청에 싣는다 */
    virtual void FillActivationEventData(const FGameplayAbilityActorInfo* ActorInfo, FGameplayEventData& EventData) const override;

    /* 요청받은 항목을 지금 쓸 수 있는지 (클라이언트와 서버가 각자 확인한다) */
    virtual bool ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const override;
private:
    /* 즉시 사용 : 몽타주 재생 후 노티파이 대기 / Hold 사용 : 효과 시작 */
    void StartInstantUse(const FROPItemProperty_SlotItem& SlotItemProperty);
    void StartHoldUse(const FROPItemProperty_SlotItem& SlotItemProperty);
    
    void BeginHoldEffect();
    
    /* 사용 몽타주 재생. 몽타주가 없으면 false */
    bool PlayUseItemMontage(const FROPItemProperty_SlotItem& SlotItemProperty, bool bEndOnMontageFinished);
    
    UAnimMontage* FindUseItemMontage(const FROPItemProperty_SlotItem& SlotItemProperty, const FName& ActionName);
    
    // 아이템 사용 후 효과 적용 Notify까지 대기
    void WaitUseItemEvent();

    /* 서버 : 1개 사용. 투척 아이템이면 사용에 성공했을 때 던진다 */
    void UseItemOnServer();

    /* 서버 : 투사체 생성 (잠금 대상 -> 앞쪽 가까운 적 -> 정면) */
    void ThrowProjectile(const FROPItemProperty_Throwable& Throwable);

    // Hold 사용 효과 종료(서버)
    void EndHoldEffect(bool bConsume);
    
    /* 발동 요청에 실린 항목 ID. 없으면 빈 ID */
    static FGuid ReadRequestedEntryId(const FGameplayEventData* EventData);

    /* 쓸 수 있는 항목이면 SlotItem 속성, 아니면 nullptr */
    static const FROPItemProperty_SlotItem* FindUsableSlotItem(const FGameplayAbilityActorInfo* ActorInfo, const FGuid& EntryId);
    
private:
    UFUNCTION()
    void OnUseItemEvent(FGameplayEventData Payload);
    
    UFUNCTION()
    void OnUseItemMontageFinished();
    
    UFUNCTION()
    void OnUseItemMontageCancelled();
    
private:
    /* 이번 발동에서 사용하는 항목. 발동 시점에 확정한다 (포인터는 목록이 바뀌면 무효가 되므로 ID만 보관) */
    FGuid UsingEntryId;

    /* 이번 발동의 사용 방식 */
    EROPItemUseMode UsingMode = EROPItemUseMode::Instant;

    /* 서버 : Hold 사용 효과를 시작했는지 (EndAbility에서 EndUseItem을 부를지) */
    bool bUseApplied = false;
    
    /* 아이템 사용 시 움직일 수 없는 상태가 추가되었는지 저장하는 플래그 */
    bool bAddedImmobileTag = false;
    
    /* 이번 발동에서 붙인 아이템 전용 상태 태그 (EndAbility에서 제거) */
    FGameplayTag AddedUseStateTag;
    
    /* 이번 발동에서 사용 노티파이(Event.Ability.Item.UseItem)를 받았는지 (서버 / 클라이언트 각자).
      Hold : 받기 전에 손을 떼면 몽타주 섹션을 End로 넘기지 않고 바로 끝낸다 */
    bool bUseEventReceived = false;

    /* 사용 몽타주 이름 (SlotItem 속성의 ActionGroup에서 찾는다) */
    UPROPERTY(EditDefaultsOnly, Category = "UseItem")
    FName UseItemMontageName = TEXT("UseItem");

    /* Hold 사용 몽타주 이름 (루프 구간이 있는 몽타주) */
    UPROPERTY(EditDefaultsOnly, Category = "UseItem")
    FName HoldUseItemMontageName = TEXT("HoldUseItem");

    /* 아이템 사용 몽타주 재생 속도 (배율) */
    UPROPERTY(EditDefaultsOnly, Category = "UseItem", meta = (ClampMin = "0.1"))
    float UseItemMontagePlayRate = 1.0f;

    /* Hold 사용을 정상 종료(입력 뗌)했을 때 1개 소모할지 */
    UPROPERTY(EditDefaultsOnly, Category = "UseItem")
    bool bConsumeOnHoldEnd = true;
    
    /* 이번 아이템 사용 중 재생하는 몽타주 (End 섹션 유무 확인) */
    UPROPERTY()
    TObjectPtr<UAnimMontage> CurrentUseMontage;
    
    /* Hold 입력 해제 후 넘어갈 섹션 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "UseItem")
    FName HoldEndSectionName = TEXT("End");

    /* 투척 아이템이 맞았을 때 적용할 데미지 GE (콤보 공격의 HitDamageEffectClass와 같은 것) */
    UPROPERTY(EditDefaultsOnly, Category = "UseItem|Throw")
    TSubclassOf<UGameplayEffect> ThrowDamageEffectClass;

    /* 투척 아이템 공격력 전체 배율 (아이템에는 원작 값을 넣고 여기서 한 번에 맞춘다) */
    UPROPERTY(EditDefaultsOnly, Category = "UseItem|Throw", meta = (ClampMin = "0.0"))
    float ThrowPowerRatio = 1.0f;

    /* 잠금 대상이 없을 때 앞쪽 이 각도(도) 안의 가장 가까운 적을 노린다 */
    UPROPERTY(EditDefaultsOnly, Category = "UseItem|Throw", meta = (ClampMin = "0.0", ClampMax = "180.0"))
    float ThrowAimHalfAngle = 30.0f;
};

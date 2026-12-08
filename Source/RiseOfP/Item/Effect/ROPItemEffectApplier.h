// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Item/Defines/ROPItemEnums.h>
#include <Item/Defines/ROPItemStructs.h>

class UROPAbilitySystemComponent;
class UROPItemData;

/*
 * 아이템 속성(GrantAbility, GameplayEffect)을 AbilitySystemComponent에 적용 / 제거하는 헬퍼 (서버 전용)
 *
 * 인벤토리 컴포넌트가 멤버로 가지고, 장착 / 해제 / 활성 슬롯 변경 시점에 부른다.
 * 부여한 Ability와 적용한 GameplayEffect의 핸들을 항목(EntryId)과 트리거별로 보관했다가 그 핸들로 제거한다.
 *
 * 트리거 사용 규칙
 *  - 지속 트리거 (Apply로 적용, 짝이 되는 시점에 Remove로 제거)
 *      OnEquip    : 슬롯에 장착되어 있는 동안
 *      OnActivate : 그 슬롯이 묶음의 활성 슬롯인 동안 (무기 공격 Ability, 무기 공격력 등)
 *  - 순간 트리거 (ApplyInstant로 한 번만 적용, 핸들을 보관하지 않는다)
 *      OnUnequip, OnDeactive, OnUse
 *      이 트리거에 넣은 Ability는 부여하지 않는다 (제거할 시점이 없어 계속 쌓이기 때문).
 */
class RISEOFP_API FROPItemEffectApplier
{
public:
    /* 지속 트리거 적용. 같은 항목 / 트리거로 이미 적용돼 있으면 먼저 제거한 뒤 다시 적용한다 */
    void Apply(UROPAbilitySystemComponent* AbilitySystemComponent, const FGuid& EntryId, const UROPItemData* ItemData, EROPItemPropertyTrigger Trigger);

    /* Apply로 적용한 것을 보관한 핸들로 제거 */
    void Remove(UROPAbilitySystemComponent* AbilitySystemComponent, const FGuid& EntryId, EROPItemPropertyTrigger Trigger);

    /* 순간 트리거 적용 (GameplayEffect 적용과 태그 기반 제거만. 핸들을 보관하지 않는다) */
    void ApplyInstant(UROPAbilitySystemComponent* AbilitySystemComponent, const UROPItemData* ItemData, EROPItemPropertyTrigger Trigger);

    /* 보관 중인 모든 핸들 제거 */
    void RemoveAll(UROPAbilitySystemComponent* AbilitySystemComponent);

    /* 해당 항목 / 트리거로 적용해 둔 것이 있는지 */
    bool HasApplied(const FGuid& EntryId, EROPItemPropertyTrigger Trigger) const;

private:
    /* 해당 트리거에 지정된 "제거할 GameplayEffect Asset Tag"를 가진 활성 GameplayEffect 제거 */
    static void RemoveEffectsByTags(UROPAbilitySystemComponent* AbilitySystemComponent, const UROPItemData* ItemData, EROPItemPropertyTrigger Trigger);

private:
    /* 항목 하나가 트리거별로 적용해 둔 핸들 */
    struct FAppliedHandles
    {
        TMap<EROPItemPropertyTrigger, FROPGrantedAbilityHandles> Abilities;
        TMap<EROPItemPropertyTrigger, FROPApplyGameplayEffectsHandles> Effects;

        bool IsEmpty() const
        {
            return Abilities.IsEmpty() && Effects.IsEmpty();
        }
    };

    /* 항목(EntryId)별 적용 핸들 */
    TMap<FGuid, FAppliedHandles> AppliedHandlesByEntry;
};

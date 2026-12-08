// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPItemEffectApplier.h"
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <GameplayEffect.h>
#include <Item/Data/ROPItemData.h>
#include <GlobalDefines/ROPLogDefines.h>

void FROPItemEffectApplier::Apply(UROPAbilitySystemComponent* AbilitySystemComponent, const FGuid& EntryId, const UROPItemData* ItemData, EROPItemPropertyTrigger Trigger)
{
    if (!AbilitySystemComponent || !ItemData || !EntryId.IsValid())
    {
        return;
    }

    /* 같은 항목 / 트리거로 이미 적용돼 있으면 중복되지 않게 먼저 제거 */
    if (HasApplied(EntryId, Trigger))
    {
        Remove(AbilitySystemComponent, EntryId, Trigger);
    }

    FROPGrantedAbilityHandles AbilityHandles;
    FROPApplyGameplayEffectsHandles EffectHandles;

    /* Ability 부여. SourceObject로 ItemData를 넘겨 Ability가 어떤 아이템에서 왔는지 알 수 있게 한다 */
    if (const FROPItemProperty_GrantAbility* GrantAbilityProperty = ItemData->GetItemProperty<FROPItemProperty_GrantAbility>())
    {
        if (const FROPItemGameplayAbilityContainer* Container = GrantAbilityProperty->GameplayAbilities.Find(Trigger))
        {
            for (const FROPAbilityGrantInfo& AbilityGrantInfo : Container->Abilities)
            {
                const FGameplayAbilitySpecHandle Handle = AbilitySystemComponent->GrantAbilityFromInfo(
                    AbilityGrantInfo, INDEX_NONE, const_cast<UROPItemData*>(ItemData));
                if (Handle.IsValid())
                {
                    AbilityHandles.Handles.Add(Handle);
                }
            }
        }
    }

    /* GameplayEffect : 지정된 태그의 효과 제거 후 적용 */
    RemoveEffectsByTags(AbilitySystemComponent, ItemData, Trigger);

    if (const FROPItemProperty_GameplayEffect* GameplayEffectProperty = ItemData->GetItemProperty<FROPItemProperty_GameplayEffect>())
    {
        if (const FROPItemGameplayEffectContainer* Container = GameplayEffectProperty->GameplayEffects.Find(Trigger))
        {
            for (const FROPApplyGameplayEffectInfo& ApplyEffectInfo : Container->ApplyEffects)
            {
                /* 즉발(Instant) 효과는 핸들이 유효하지 않으므로 보관되지 않는다 (제거할 것이 없다) */
                const FActiveGameplayEffectHandle Handle = AbilitySystemComponent->ApplyGameplayEffectFromInfo(ApplyEffectInfo);
                if (Handle.IsValid())
                {
                    EffectHandles.Handles.Add(Handle);
                }
            }
        }
    }

    if (AbilityHandles.Handles.IsEmpty() && EffectHandles.Handles.IsEmpty())
    {
        return;
    }

    FAppliedHandles& AppliedHandles = AppliedHandlesByEntry.FindOrAdd(EntryId);
    if (!AbilityHandles.Handles.IsEmpty())
    {
        AppliedHandles.Abilities.Add(Trigger, MoveTemp(AbilityHandles));
    }

    if (!EffectHandles.Handles.IsEmpty())
    {
        AppliedHandles.Effects.Add(Trigger, MoveTemp(EffectHandles));
    }
}

void FROPItemEffectApplier::Remove(UROPAbilitySystemComponent* AbilitySystemComponent, const FGuid& EntryId, EROPItemPropertyTrigger Trigger)
{
    FAppliedHandles* AppliedHandles = AppliedHandlesByEntry.Find(EntryId);
    if (!AppliedHandles)
    {
        return;
    }

    FROPGrantedAbilityHandles AbilityHandles;
    if (AppliedHandles->Abilities.RemoveAndCopyValue(Trigger, AbilityHandles) && AbilitySystemComponent)
    {
        for (const FGameplayAbilitySpecHandle& Handle : AbilityHandles.Handles)
        {
            /* 실행 중인 Ability는 끝난 뒤에 제거된다 */
            AbilitySystemComponent->ClearAbility(Handle);
        }
    }

    FROPApplyGameplayEffectsHandles EffectHandles;
    if (AppliedHandles->Effects.RemoveAndCopyValue(Trigger, EffectHandles) && AbilitySystemComponent)
    {
        for (const FActiveGameplayEffectHandle& Handle : EffectHandles.Handles)
        {
            AbilitySystemComponent->RemoveActiveGameplayEffect(Handle);
        }
    }

    if (AppliedHandles->IsEmpty())
    {
        AppliedHandlesByEntry.Remove(EntryId);
    }
}

void FROPItemEffectApplier::ApplyInstant(UROPAbilitySystemComponent* AbilitySystemComponent, const UROPItemData* ItemData, EROPItemPropertyTrigger Trigger)
{
    if (!AbilitySystemComponent || !ItemData)
    {
        return;
    }

    /* 순간 트리거에 넣은 Ability는 제거할 시점이 없으므로 부여하지 않는다 */
    if (const FROPItemProperty_GrantAbility* GrantAbilityProperty = ItemData->GetItemProperty<FROPItemProperty_GrantAbility>())
    {
        const FROPItemGameplayAbilityContainer* Container = GrantAbilityProperty->GameplayAbilities.Find(Trigger);
        if (Container && !Container->Abilities.IsEmpty())
        {
            UE_LOG(LogROPItem, Warning, TEXT("[%s] %s : Ability in instant trigger [%s] is ignored"), ANSI_TO_TCHAR(__FUNCTION__),
                *ItemData->GetPrimaryAssetId().ToString(), *UEnum::GetValueAsString(Trigger));
        }
    }

    RemoveEffectsByTags(AbilitySystemComponent, ItemData, Trigger);

    if (const FROPItemProperty_GameplayEffect* GameplayEffectProperty = ItemData->GetItemProperty<FROPItemProperty_GameplayEffect>())
    {
        if (const FROPItemGameplayEffectContainer* Container = GameplayEffectProperty->GameplayEffects.Find(Trigger))
        {
            for (const FROPApplyGameplayEffectInfo& ApplyEffectInfo : Container->ApplyEffects)
            {
                AbilitySystemComponent->ApplyGameplayEffectFromInfo(ApplyEffectInfo);
            }
        }
    }
}

void FROPItemEffectApplier::RemoveAll(UROPAbilitySystemComponent* AbilitySystemComponent)
{
    if (AbilitySystemComponent)
    {
        for (const TPair<FGuid, FAppliedHandles>& Pair : AppliedHandlesByEntry)
        {
            for (const TPair<EROPItemPropertyTrigger, FROPGrantedAbilityHandles>& AbilityPair : Pair.Value.Abilities)
            {
                for (const FGameplayAbilitySpecHandle& Handle : AbilityPair.Value.Handles)
                {
                    AbilitySystemComponent->ClearAbility(Handle);
                }
            }

            for (const TPair<EROPItemPropertyTrigger, FROPApplyGameplayEffectsHandles>& EffectPair : Pair.Value.Effects)
            {
                for (const FActiveGameplayEffectHandle& Handle : EffectPair.Value.Handles)
                {
                    AbilitySystemComponent->RemoveActiveGameplayEffect(Handle);
                }
            }
        }
    }

    AppliedHandlesByEntry.Reset();
}

bool FROPItemEffectApplier::HasApplied(const FGuid& EntryId, EROPItemPropertyTrigger Trigger) const
{
    const FAppliedHandles* AppliedHandles = AppliedHandlesByEntry.Find(EntryId);
    return AppliedHandles && (AppliedHandles->Abilities.Contains(Trigger) || AppliedHandles->Effects.Contains(Trigger));
}

void FROPItemEffectApplier::RemoveEffectsByTags(UROPAbilitySystemComponent* AbilitySystemComponent, const UROPItemData* ItemData, EROPItemPropertyTrigger Trigger)
{
    const FROPItemProperty_GameplayEffect* GameplayEffectProperty = ItemData->GetItemProperty<FROPItemProperty_GameplayEffect>();
    const FGameplayTagContainer* RemoveTags = GameplayEffectProperty ? GameplayEffectProperty->RemoveEffectTags.Find(Trigger) : nullptr;
    if (!RemoveTags || RemoveTags->IsEmpty())
    {
        return;
    }

    /* GameplayEffect의 Asset Tag 중 하나라도 일치하는 활성 효과 제거 */
    AbilitySystemComponent->RemoveActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyEffectTags(*RemoveTags));
}

// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AttributeSet.h>
#include <AbilitySystemComponent.h>
#include "ROPAttributeSetBase.generated.h"

/* Attribute 접근 함수 묶음 (Get<Name>Attribute / Get<Name> / Set<Name> / Init<Name>) */
#define ROP_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
    GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
    GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
    GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
    GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/**
 * AttributeSet 베이스 클래스.
 *
 * Attribute는 두지 않고 공통 함수만 둔다.
 * (한 AbilitySystemComponent에 부모·자식 클래스의 AttributeSet이 함께 올라가면 같은 Attribute가 두 벌 생기기 때문)
 *
 * AttributeSet은 AbilitySystemComponent의 소유 액터(Owner)에 서브오브젝트로 만든다.
 *  - 플레이어 : ROPPlayerState   (Common + Player)
 *  - 몬스터   : ROPMonsterBase   (Common + Monster)
 */
UCLASS(Abstract)
class RISEOFP_API UROPAttributeSetBase : public UAttributeSet
{
    GENERATED_BODY()

protected:
    /* 최대값이 줄어들었을 때 현재값(Base)을 최대값 이하로 맞춘다 */
    void ClampCurrentToMax(const FGameplayAttribute& CurrentAttribute, float NewMaxValue) const;
};

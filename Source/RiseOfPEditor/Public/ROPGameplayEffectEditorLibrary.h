// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Kismet/BlueprintFunctionLibrary.h>
#include <GameplayTagContainer.h>
#include <GameplayEffectTypes.h>
#include "ROPGameplayEffectEditorLibrary.generated.h"

class UBlueprint;

/**
 * GameplayEffect 블루프린트의 GE 컴포넌트를 스크립트로 설정하는 에디터 도구.
 * UE 5.3부터 태그 부여·태그 조건은 GE 컴포넌트(UTargetTagsGameplayEffectComponent 등)에 있는데,
 * 이 컴포넌트들은 파이썬에 노출되지 않는다 (unreal.TargetTagsGameplayEffectComponent 없음, 속성도 못 찾음).
 * 모두 블루프린트의 클래스 기본값(CDO)에 컴포넌트를 찾거나 추가한다 (에디터에서 Components 배열에 추가하는 것과 같음).
 * 호출 뒤 파이썬에서 블루프린트를 컴파일·저장한다.
 */
UCLASS()
class UROPGameplayEffectEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Target Tags 컴포넌트 : 효과가 대상에 부여하는 태그를 AddedTags로 정한다 (기존 Added는 덮어씀). */
	UFUNCTION(BlueprintCallable, Category = "ROP|GameplayEffect")
	static bool SetGrantedTargetTags(UBlueprint* GameplayEffectBlueprint, const FGameplayTagContainer& AddedTags);

	/** Target Tag Requirements 컴포넌트 : 적용·유지(Ongoing)·제거(Removal) 태그 조건을 정한다. */
	UFUNCTION(BlueprintCallable, Category = "ROP|GameplayEffect")
	static bool SetTargetTagRequirements(UBlueprint* GameplayEffectBlueprint, const FGameplayTagRequirements& ApplicationRequirements,
		const FGameplayTagRequirements& OngoingRequirements, const FGameplayTagRequirements& RemovalRequirements);

	/** Target Tag Requirements 컴포넌트 : 유지(Ongoing) 조건의 무시 태그에 태그 하나를 추가한다 (다른 조건은 그대로). */
	UFUNCTION(BlueprintCallable, Category = "ROP|GameplayEffect")
	static bool AddOngoingIgnoreTag(UBlueprint* GameplayEffectBlueprint, FGameplayTag Tag);

	/**
	 * 수정자(Modifiers)를 하나로 정한다 : AttributeSetClass의 AttributeName 속성에 Add, 크기는 SetByCaller(DataTag).
	 * 지속 방식은 Instant로 바꾼다 (기존 수정자는 덮어씀). 예: ROPAttributeSetPlayer, "Stamina", Data.Stat.Player.Stamina
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|GameplayEffect")
	static bool SetInstantSetByCallerModifier(UBlueprint* GameplayEffectBlueprint, UClass* AttributeSetClass, FName AttributeName, FGameplayTag DataTag);

	/** 확인용 : 지속 방식, 컴포넌트 목록, 부여 태그, 태그 조건 */
	UFUNCTION(BlueprintCallable, Category = "ROP|GameplayEffect")
	static FString DescribeGameplayEffect(UBlueprint* GameplayEffectBlueprint);
};

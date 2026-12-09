// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGameplayEffectEditorLibrary.h"
#include <Engine/Blueprint.h>
#include <GameplayEffect.h>
#include <GameplayEffectComponents/TargetTagsGameplayEffectComponent.h>
#include <GameplayEffectComponents/TargetTagRequirementsGameplayEffectComponent.h>
#include <Kismet2/BlueprintEditorUtils.h>

namespace ROPGameplayEffectEditor
{
	/* 블루프린트 클래스 기본값(CDO)의 GameplayEffect. 수정 전에 Modify */
	UGameplayEffect* GetEditableCDO(UBlueprint* Blueprint)
	{
		if (nullptr == Blueprint || nullptr == Blueprint->GeneratedClass || !Blueprint->GeneratedClass->IsChildOf(UGameplayEffect::StaticClass()))
		{
			return nullptr;
		}

		UGameplayEffect* CDO = Blueprint->GeneratedClass->GetDefaultObject<UGameplayEffect>();
		if (CDO)
		{
			CDO->Modify();
		}
		return CDO;
	}

	void MarkModified(UBlueprint* Blueprint, UGameplayEffect* CDO)
	{
		CDO->PostEditChange();
		CDO->MarkPackageDirty();
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	}

	FString DescribeRequirements(const FGameplayTagRequirements& Requirements)
	{
		return FString::Printf(TEXT("require %s / ignore %s"), *Requirements.RequireTags.ToStringSimple(), *Requirements.IgnoreTags.ToStringSimple());
	}
}

bool UROPGameplayEffectEditorLibrary::SetGrantedTargetTags(UBlueprint* GameplayEffectBlueprint, const FGameplayTagContainer& AddedTags)
{
	UGameplayEffect* CDO = ROPGameplayEffectEditor::GetEditableCDO(GameplayEffectBlueprint);
	if (nullptr == CDO)
	{
		return false;
	}

	UTargetTagsGameplayEffectComponent& Component = CDO->FindOrAddComponent<UTargetTagsGameplayEffectComponent>();
	Component.Modify();

	FInheritedTagContainer TagChanges = Component.GetConfiguredTargetTagChanges();
	TagChanges.Added = AddedTags;
	Component.SetAndApplyTargetTagChanges(TagChanges);

	ROPGameplayEffectEditor::MarkModified(GameplayEffectBlueprint, CDO);
	return true;
}

bool UROPGameplayEffectEditorLibrary::SetTargetTagRequirements(UBlueprint* GameplayEffectBlueprint, const FGameplayTagRequirements& ApplicationRequirements,
	const FGameplayTagRequirements& OngoingRequirements, const FGameplayTagRequirements& RemovalRequirements)
{
	UGameplayEffect* CDO = ROPGameplayEffectEditor::GetEditableCDO(GameplayEffectBlueprint);
	if (nullptr == CDO)
	{
		return false;
	}

	UTargetTagRequirementsGameplayEffectComponent& Component = CDO->FindOrAddComponent<UTargetTagRequirementsGameplayEffectComponent>();
	Component.Modify();
	Component.ApplicationTagRequirements = ApplicationRequirements;
	Component.OngoingTagRequirements = OngoingRequirements;
	Component.RemovalTagRequirements = RemovalRequirements;

	ROPGameplayEffectEditor::MarkModified(GameplayEffectBlueprint, CDO);
	return true;
}

FString UROPGameplayEffectEditorLibrary::DescribeGameplayEffect(UBlueprint* GameplayEffectBlueprint)
{
	if (nullptr == GameplayEffectBlueprint || nullptr == GameplayEffectBlueprint->GeneratedClass)
	{
		return TEXT("no blueprint");
	}

	const UGameplayEffect* CDO = GameplayEffectBlueprint->GeneratedClass->GetDefaultObject<UGameplayEffect>();
	if (nullptr == CDO)
	{
		return TEXT("not a GameplayEffect");
	}

	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("%s duration=%s granted(cached)=%s"), *GameplayEffectBlueprint->GetName(),
		*StaticEnum<EGameplayEffectDurationType>()->GetNameStringByValue(static_cast<int64>(CDO->DurationPolicy)),
		*CDO->GetGrantedTags().ToStringSimple()));

	if (const UTargetTagsGameplayEffectComponent* TargetTags = CDO->FindComponent<UTargetTagsGameplayEffectComponent>())
	{
		Lines.Add(FString::Printf(TEXT("  TargetTags added=%s"), *TargetTags->GetConfiguredTargetTagChanges().Added.ToStringSimple()));
	}
	if (const UTargetTagRequirementsGameplayEffectComponent* Requirements = CDO->FindComponent<UTargetTagRequirementsGameplayEffectComponent>())
	{
		Lines.Add(FString::Printf(TEXT("  Requirements application[%s] ongoing[%s] removal[%s]"),
			*ROPGameplayEffectEditor::DescribeRequirements(Requirements->ApplicationTagRequirements),
			*ROPGameplayEffectEditor::DescribeRequirements(Requirements->OngoingTagRequirements),
			*ROPGameplayEffectEditor::DescribeRequirements(Requirements->RemovalTagRequirements)));
	}
	return FString::Join(Lines, TEXT("\n"));
}

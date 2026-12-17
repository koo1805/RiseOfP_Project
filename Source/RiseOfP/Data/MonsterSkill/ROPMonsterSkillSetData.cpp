// Fill out your copyright notice in the Description page of Project Settings.


#include "Data/MonsterSkill/ROPMonsterSkillSetData.h"
#include <Data/MonsterSkill/ROPMonsterSkillData.h>
#include <GlobalDefines/ROPGameplayTags.h>

#if WITH_EDITOR
#include <Misc/DataValidation.h>
#endif

const TArray<FROPSkillCandidate>* UROPMonsterSkillSetData::FindList(const FGameplayTag& ListTag) const
{
    const FROPSkillCandidateList* List = Lists.Find(ListTag);
    return List ? &List->Candidates : nullptr;
}

void UROPMonsterSkillSetData::GetAllSkills(TArray<const UROPMonsterSkillData*>& OutSkills) const
{
    for (const TPair<FGameplayTag, FROPSkillCandidateList>& Pair : Lists)
    {
        for (const FROPSkillCandidate& Candidate : Pair.Value.Candidates)
        {
            if (Candidate.Skill)
            {
                OutSkills.AddUnique(Candidate.Skill);
            }
        }
    }

    for (const UROPMonsterSkillData* Skill : AdditionalSkills)
    {
        if (Skill)
        {
            OutSkills.AddUnique(Skill);
        }
    }
}

#if WITH_EDITOR
EDataValidationResult UROPMonsterSkillSetData::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

    for (const TPair<FGameplayTag, FROPSkillCandidateList>& Pair : Lists)
    {
        if (!Pair.Key.IsValid())
        {
            Context.AddError(FText::FromString(TEXT("Lists has an empty tag")));
            Result = EDataValidationResult::Invalid;
        }

        for (const FROPSkillCandidate& Candidate : Pair.Value.Candidates)
        {
            if (!Candidate.Skill)
            {
                Context.AddError(FText::FromString(FString::Printf(TEXT("List [%s] has an empty skill"), *Pair.Key.ToString())));
                Result = EDataValidationResult::Invalid;
            }
        }
    }

    for (const UROPMonsterSkillData* Skill : AdditionalSkills)
    {
        if (!Skill)
        {
            Context.AddError(FText::FromString(TEXT("AdditionalSkills has an empty skill")));
            Result = EDataValidationResult::Invalid;
        }
    }

    return Result;
}
#endif

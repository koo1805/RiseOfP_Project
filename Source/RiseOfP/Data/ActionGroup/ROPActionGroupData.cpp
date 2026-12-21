// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPActionGroupData.h"
#include <AbilitySystem/Defines/ROPMonsterComboStructs.h>
#include <Data/MonsterSkill/ROPMonsterSkillData.h>
#include <Animation/AnimInstance.h>
#include <Animation/AnimMontage.h>

#if WITH_EDITOR
#include <Misc/DataValidation.h>
#endif

UAnimMontage* UROPActionGroupData::FindActionMontage(const FName& ActionName) const
{
    const TObjectPtr<UAnimMontage>* Found = ActionMontages.Find(ActionName);
    return Found ? Found->Get() : nullptr;
}

USoundBase* UROPActionGroupData::FindSwingSound(EROPSkillMotionType MotionType, EROPSwingSoundWeight Weight) const
{
    const FROPSwingSoundSet* Found = SwingSounds.Find(MotionType);
    return Found ? Found->GetSound(Weight) : nullptr;
}

#if WITH_EDITOR
EDataValidationResult UROPActionGroupData::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

    /* 콤보가 가리키는 동작 이름이 ActionMontages에 없으면 오류 */
    auto CheckAction = [this, &Context, &Result](const FName& ActionName, const TCHAR* Where)
    {
        if (!ActionMontages.Contains(ActionName))
        {
            Context.AddError(FText::FromString(FString::Printf(TEXT("ComboData %s : '%s' is not in ActionMontages"), Where, *ActionName.ToString())));
            Result = EDataValidationResult::Invalid;
        }
    };

    for (const FROPComboStart& Start : ComboData.Starts)
    {
        CheckAction(Start.StartAction, TEXT("Starts"));
    }

    /* 낙하 공격 : 동작이 ActionMontages에 있고, 그 몽타주에 착지 섹션이 있어야 한다 */
    if (ComboData.FallAttack.IsSet())
    {
        const FROPComboFallAttack& FallAttack = ComboData.FallAttack;
        CheckAction(FallAttack.FallAction, TEXT("FallAttack"));

        const TObjectPtr<UAnimMontage>* FallMontage = ActionMontages.Find(FallAttack.FallAction);
        if (FallMontage && *FallMontage && (FallAttack.LandSection.IsNone() || (*FallMontage)->GetSectionIndex(FallAttack.LandSection) == INDEX_NONE))
        {
            Context.AddError(FText::FromString(FString::Printf(TEXT("ComboData FallAttack '%s' : LandSection '%s' is not in montage %s"),
                *FallAttack.FallAction.ToString(), *FallAttack.LandSection.ToString(), *GetNameSafe(*FallMontage))));
            Result = EDataValidationResult::Invalid;
        }
    }

    for (const TPair<FName, FROPComboStep>& StepPair : ComboData.Steps)
    {
        CheckAction(StepPair.Key, TEXT("Steps key"));

        const TArray<FROPComboLink>& Links = StepPair.Value.Links;
        for (int32 Index = 0; Index < Links.Num(); ++Index)
        {
            const FROPComboLink& Link = Links[Index];

            CheckAction(Link.NextAction, TEXT("Steps link"));

            /* 다음 동작 몽타주에 시작 섹션이 있는지 */
            if (!Link.StartSection.IsNone())
            {
                const TObjectPtr<UAnimMontage>* NextMontage = ActionMontages.Find(Link.NextAction);
                if (NextMontage && *NextMontage && (*NextMontage)->GetSectionIndex(Link.StartSection) == INDEX_NONE)
                {
                    Context.AddError(FText::FromString(FString::Printf(TEXT("ComboData Steps '%s' -> '%s' : StartSection '%s' is not in montage %s"),
                        *StepPair.Key.ToString(), *Link.NextAction.ToString(), *Link.StartSection.ToString(), *GetNameSafe(*NextMontage))));
                    Result = EDataValidationResult::Invalid;
                }
            }

            /*
             * 한 동작 안에서 (입력, 적용 구간)이 같은 연결이 둘이면 어느 쪽으로 넘어갈지 정할 수 없다.
             * 단, 확장 데이터가 있는 연결(몬스터 연결)은 위에서부터 조건이 맞는 첫 연결을 고르므로 같은 구간에 여럿 있어도 된다.
             */
            for (int32 Other = Index + 1; Other < Links.Num(); ++Other)
            {
                /* 꺼 둔 연결은 없는 것으로 치므로 겹쳐도 된다 */
                if (!Link.bEnabled || !Links[Other].bEnabled)
                {
                    continue;
                }

                if (Link.Extension.IsValid() || Links[Other].Extension.IsValid())
                {
                    continue;
                }

                if (Links[Other].InputTag == Link.InputTag && Links[Other].ApplyWindowTag == Link.ApplyWindowTag)
                {
                    Context.AddError(FText::FromString(FString::Printf(TEXT("ComboData Steps '%s' : duplicate link (%s, %s)"),
                        *StepPair.Key.ToString(), *Link.InputTag.ToString(), *Link.ApplyWindowTag.ToString())));
                    Result = EDataValidationResult::Invalid;
                }
            }

            /* 몬스터 연결 : 넘어갈 스킬(NextSkill)이 있어야 하고, 그 스킬의 동작 이름이 NextAction과 같아야 한다 */
            if (const FROPMonsterComboLinkExtension* MonsterExtension = Link.Extension.GetPtr<FROPMonsterComboLinkExtension>())
            {
                if (!MonsterExtension->NextSkill)
                {
                    Context.AddError(FText::FromString(FString::Printf(TEXT("ComboData Steps '%s' -> '%s' : monster link has no NextSkill"),
                        *StepPair.Key.ToString(), *Link.NextAction.ToString())));
                    Result = EDataValidationResult::Invalid;
                }
                else if (MonsterExtension->NextSkill->ActionName != Link.NextAction)
                {
                    Context.AddError(FText::FromString(FString::Printf(TEXT("ComboData Steps '%s' -> '%s' : NextSkill %s has ActionName '%s'"),
                        *StepPair.Key.ToString(), *Link.NextAction.ToString(), *GetNameSafe(MonsterExtension->NextSkill), *MonsterExtension->NextSkill->ActionName.ToString())));
                    Result = EDataValidationResult::Invalid;
                }
            }

            /* 적용 구간을 지정하지 않은 연결은 넘어가지 못한다 */
            if (!Link.ApplyWindowTag.IsValid())
            {
                Context.AddError(FText::FromString(FString::Printf(TEXT("ComboData Steps '%s' -> '%s' : ApplyWindowTag is empty"), *StepPair.Key.ToString(), *Link.NextAction.ToString())));
                Result = EDataValidationResult::Invalid;
            }
        }
    }

    return Result;
}
#endif

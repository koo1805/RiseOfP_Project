// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPActionGroupData.h"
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
             * 단, 대상 조건이 켜진 연결은 위에서부터 조건이 맞는 첫 연결을 고르므로 같은 구간에 여럿 있어도 된다 (몬스터 후보).
             */
            for (int32 Other = Index + 1; Other < Links.Num(); ++Other)
            {
                if (Link.Condition.bEnabled || Links[Other].Condition.bEnabled)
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

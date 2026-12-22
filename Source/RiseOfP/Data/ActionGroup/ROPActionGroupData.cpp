// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPActionGroupData.h"
#include <AbilitySystem/Defines/ROPMonsterComboStructs.h>
#include <Data/MonsterSkill/ROPMonsterSkillData.h>
#include <Animation/AnimInstance.h>
#include <Animation/AnimMontage.h>
#include <GlobalDefines/ROPGameplayTags.h>

#if WITH_EDITOR
#include <Misc/DataValidation.h>
#endif

const FROPComboData* UROPActionGroupData::FindComboTable(const FGameplayTag& TableTag) const
{
    return ComboTables.Find(TableTag);
}

const FROPActionDefinition* UROPActionGroupData::FindAction(const FName& ActionName) const
{
    return Actions.Find(ActionName);
}

UAnimMontage* UROPActionGroupData::FindActionMontage(const FName& ActionName) const
{
    const FROPActionDefinition* Found = Actions.Find(ActionName);
    return Found ? Found->Montage.Get() : nullptr;
}

const FROPActionProperty_FableCost* UROPActionGroupData::FindFableCost(const FName& ActionName) const
{
    const FROPActionDefinition* Found = Actions.Find(ActionName);
    return Found ? Found->GetProperty<FROPActionProperty_FableCost>() : nullptr;
}

#if WITH_EDITOR
EDataValidationResult UROPActionGroupData::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

    for (const TPair<FGameplayTag, FROPComboData>& TablePair : ComboTables)
    {
        /* 열쇠 없는 표는 어떤 어빌리티도 읽지 않는다 */
        if (!TablePair.Key.IsValid())
        {
            Context.AddError(FText::FromString(TEXT("ComboTables : table with empty tag")));
            Result = EDataValidationResult::Invalid;
            continue;
        }

        const FString Label = FString::Printf(TEXT("ComboTables[%s]"), *TablePair.Key.ToString());
        Result = CombineDataValidationResults(Result, ValidateComboData(TablePair.Value, *Label, Context));
    }

    for (const TPair<FName, FROPActionDefinition>& ActionPair : Actions)
    {
        /* 몽타주 없는 동작은 재생할 수 없다 */
        if (!ActionPair.Value.Montage)
        {
            Context.AddError(FText::FromString(FString::Printf(TEXT("Actions '%s' : Montage is empty"), *ActionPair.Key.ToString())));
            Result = EDataValidationResult::Invalid;
        }

        /* 속성 : 비어 있는 칸, 같은 타입 두 번은 오류 */
        TSet<const UScriptStruct*> PropertyTypes;
        for (const TInstancedStruct<FROPActionProperty>& Property : ActionPair.Value.Properties)
        {
            const UScriptStruct* PropertyType = Property.GetScriptStruct();
            if (!PropertyType)
            {
                Context.AddError(FText::FromString(FString::Printf(TEXT("Actions '%s' : empty property"), *ActionPair.Key.ToString())));
                Result = EDataValidationResult::Invalid;
                continue;
            }

            bool bAlreadyInSet = false;
            PropertyTypes.Add(PropertyType, &bAlreadyInSet);
            if (bAlreadyInSet)
            {
                Context.AddError(FText::FromString(FString::Printf(TEXT("Actions '%s' : duplicate property %s"), *ActionPair.Key.ToString(), *PropertyType->GetName())));
                Result = EDataValidationResult::Invalid;
            }
        }

        /* 소모 칸이 필요 칸보다 많으면 칸이 모자란 채로 빠질 수 있다 */
        if (const FROPActionProperty_FableCost* Cost = ActionPair.Value.GetProperty<FROPActionProperty_FableCost>())
        {
            if (Cost->ConsumeUnits > Cost->RequireUnits)
            {
                Context.AddWarning(FText::FromString(FString::Printf(TEXT("Actions '%s' : Fable Cost ConsumeUnits %d > RequireUnits %d"),
                    *ActionPair.Key.ToString(), Cost->ConsumeUnits, Cost->RequireUnits)));
            }
        }
    }

    /* 페이블아츠 시작 동작에 비용이 없으면 칸 없이 쓸 수 있다 -> 의도한 것인지 알리기 */
    if (const FROPComboData* FableTable = FindComboTable(ROPGameplayTags::Combo_FableArt))
    {
        for (const FROPComboStart& Start : FableTable->Starts)
        {
            const FROPActionProperty_FableCost* Cost = FindFableCost(Start.StartAction);
            if (!Cost || (Cost->RequireUnits <= 0 && Cost->ConsumeUnits <= 0))
            {
                Context.AddWarning(FText::FromString(FString::Printf(TEXT("ComboTables[Combo.FableArt] Starts '%s' has no Fable Cost (free to use)"), *Start.StartAction.ToString())));
            }
        }
    }

    return Result;
}

EDataValidationResult UROPActionGroupData::ValidateComboData(const FROPComboData& Data, const TCHAR* Label, FDataValidationContext& Context) const
{
    EDataValidationResult Result = EDataValidationResult::Valid;

    /* 콤보가 가리키는 동작 이름이 Actions에 없으면 오류 */
    auto CheckAction = [this, &Context, &Result, Label](const FName& ActionName, const TCHAR* Where)
    {
        if (!Actions.Contains(ActionName))
        {
            Context.AddError(FText::FromString(FString::Printf(TEXT("%s %s : '%s' is not in Actions"), Label, Where, *ActionName.ToString())));
            Result = EDataValidationResult::Invalid;
        }
    };

    for (const FROPComboStart& Start : Data.Starts)
    {
        CheckAction(Start.StartAction, TEXT("Starts"));
    }

    /* 낙하 공격 : 동작이 Actions에 있고, 그 몽타주에 착지 섹션이 있어야 한다 */
    if (Data.FallAttack.IsSet())
    {
        const FROPComboFallAttack& FallAttack = Data.FallAttack;
        CheckAction(FallAttack.FallAction, TEXT("FallAttack"));

        const UAnimMontage* FallMontage = FindActionMontage(FallAttack.FallAction);
        if (FallMontage && (FallAttack.LandSection.IsNone() || FallMontage->GetSectionIndex(FallAttack.LandSection) == INDEX_NONE))
        {
            Context.AddError(FText::FromString(FString::Printf(TEXT("%s FallAttack '%s' : LandSection '%s' is not in montage %s"), Label,
                *FallAttack.FallAction.ToString(), *FallAttack.LandSection.ToString(), *GetNameSafe(FallMontage))));
            Result = EDataValidationResult::Invalid;
        }
    }

    for (const TPair<FName, FROPComboStep>& StepPair : Data.Steps)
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
                const UAnimMontage* NextMontage = FindActionMontage(Link.NextAction);
                if (NextMontage && NextMontage->GetSectionIndex(Link.StartSection) == INDEX_NONE)
                {
                    Context.AddError(FText::FromString(FString::Printf(TEXT("%s Steps '%s' -> '%s' : StartSection '%s' is not in montage %s"), Label,
                        *StepPair.Key.ToString(), *Link.NextAction.ToString(), *Link.StartSection.ToString(), *GetNameSafe(NextMontage))));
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

                /* 몽타주 끝 연결은 위에서부터 넘어갈 수 있는 첫 연결을 고르므로 여럿 있어도 된다 (조건이 맞으면 A, 아니면 B) */
                if (Link.ApplyWindowTag == ROPGameplayTags::InputWindow_Apply_MontageEnd)
                {
                    continue;
                }

                if (Links[Other].InputTag == Link.InputTag && Links[Other].ApplyWindowTag == Link.ApplyWindowTag)
                {
                    Context.AddError(FText::FromString(FString::Printf(TEXT("%s Steps '%s' : duplicate link (%s, %s)"), Label,
                        *StepPair.Key.ToString(), *Link.InputTag.ToString(), *Link.ApplyWindowTag.ToString())));
                    Result = EDataValidationResult::Invalid;
                }
            }

            /* 몬스터 연결 : 넘어갈 스킬(NextSkill)이 있어야 하고, 그 스킬의 동작 이름이 NextAction과 같아야 한다 */
            if (const FROPMonsterComboLinkExtension* MonsterExtension = Link.Extension.GetPtr<FROPMonsterComboLinkExtension>())
            {
                if (!MonsterExtension->NextSkill)
                {
                    Context.AddError(FText::FromString(FString::Printf(TEXT("%s Steps '%s' -> '%s' : monster link has no NextSkill"), Label,
                        *StepPair.Key.ToString(), *Link.NextAction.ToString())));
                    Result = EDataValidationResult::Invalid;
                }
                else if (MonsterExtension->NextSkill->ActionName != Link.NextAction)
                {
                    Context.AddError(FText::FromString(FString::Printf(TEXT("%s Steps '%s' -> '%s' : NextSkill %s has ActionName '%s'"), Label,
                        *StepPair.Key.ToString(), *Link.NextAction.ToString(), *GetNameSafe(MonsterExtension->NextSkill), *MonsterExtension->NextSkill->ActionName.ToString())));
                    Result = EDataValidationResult::Invalid;
                }
            }

            /* 적용 구간을 지정하지 않은 연결은 넘어가지 못한다 */
            if (!Link.ApplyWindowTag.IsValid())
            {
                Context.AddError(FText::FromString(FString::Printf(TEXT("%s Steps '%s' -> '%s' : ApplyWindowTag is empty"), Label, *StepPair.Key.ToString(), *Link.NextAction.ToString())));
                Result = EDataValidationResult::Invalid;
            }
        }
    }

    return Result;
}
#endif

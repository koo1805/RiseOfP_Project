// Fill out your copyright notice in the Description page of Project Settings.


#include "Data/HitZone/ROPHitZoneData.h"

#include <Components/SkinnedMeshComponent.h>
#include <Animation/Skeleton.h>

#if WITH_EDITOR
#include <Misc/DataValidation.h>
#endif

#pragma region[FROPHitZone]
float FROPHitZone::GetResistance(const FGameplayTag& DamageType) const
{
    if (false == DamageType.IsValid())
    {
        return 1.0f;
    }

    // 같은 태그가 있으면 해당 태그의 수치 사용
    if (const float* TagResistance = Resistances.Find(DamageType))
    {
        return *TagResistance;
    }

    // 깊은 계층의 부모 태그
    FGameplayTag BestTag;
    float BestValue = 1.0f;

    for (const TPair<FGameplayTag, float>& Pair : Resistances)
    {
        if (false == DamageType.MatchesTag(Pair.Key))
        {
            continue;
        }

        // 지금 고른 태그보다 더 깊은 계층의 태그면 교체
        if (false == BestTag.IsValid() || Pair.Key.MatchesTag(BestTag))
        {
            BestTag = Pair.Key;
            BestValue = Pair.Value;
        }
    }

    return BestValue;
}
#pragma endregion

#pragma region[UROPHitZoneData]
const FROPHitZone& UROPHitZoneData::ResolveHitZone(const FName& BoneName, const USkinnedMeshComponent* Mesh, int32* OutHitZoneIndex) const
{
    int32 HitZoneIndex = FindHitZoneIndexByBone(BoneName);

    // 목록에 없으면 부모 Bone을 따라 탐색 -> 스켈레톤 계층 깊이 보다 많이 돌지않게 횟수 제한
    if (HitZoneIndex == INDEX_NONE && Mesh && false == BoneName.IsNone())
    {
        FName CurrentBone = Mesh->GetParentBone(BoneName);
        for (int32 Depth = 0; Depth < 256 && false == CurrentBone.IsNone(); ++Depth)
        {
            HitZoneIndex = FindHitZoneIndexByBone(CurrentBone);
            if (HitZoneIndex != INDEX_NONE)
            {
                break;
            }

            CurrentBone = Mesh->GetParentBone(CurrentBone);
        }
    }

    if (OutHitZoneIndex)
    {
        *OutHitZoneIndex = HitZoneIndex;
    }

    return GetHitZone(HitZoneIndex);
}

int32 UROPHitZoneData::FindHitZoneIndexByBone(const FName& BoneName) const
{
    if (BoneName.IsNone())
    {
        return INDEX_NONE;
    }

    for (int32 HitZoneIndex = 0; HitZoneIndex < HitZones.Num(); ++HitZoneIndex)
    {
        const bool bContains = HitZones[HitZoneIndex].Bones.ContainsByPredicate([&BoneName](const FBoneReference& BoneRef) { return BoneRef.BoneName == BoneName; });
        if (bContains)
        {
            return HitZoneIndex;
        }
    }

    return INDEX_NONE;
}

const FROPHitZone& UROPHitZoneData::GetHitZone(int32 HitZoneIndex) const
{
    return HitZones.IsValidIndex(HitZoneIndex) ? HitZones[HitZoneIndex] : DefaultHitZone;
}

USkeleton* UROPHitZoneData::GetSkeleton(bool& bInvalidSkeletonIsError, const IPropertyHandle* PropertyHandle)
{
    // 스켈레톤이 없으면 선택창에 에러로 표시 -> ValidationSkeleton을 먼저 지정하라는 신호
    bInvalidSkeletonIsError = true;

#if WITH_EDITORONLY_DATA
    return ValidationSkeleton.LoadSynchronous();
#else
    return nullptr;
#endif
}

#if WITH_EDITOR
EDataValidationResult UROPHitZoneData::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

    auto AddError = [&Context, &Result](const FString& Message)
        {
            Context.AddError(FText::FromString(Message));
            Result = EDataValidationResult::Invalid;
        };

    auto AddWarning = [&Context](const FString& Message)
        {
            Context.AddWarning(FText::FromString(Message));
        };

    // 검증용 스켈레톤 -> 지정했을 때만 검사
    const USkeleton* Skeleton = ValidationSkeleton.LoadSynchronous();

    // 처음 등장한 부위 인덱스
    TMap<FName, int32> BoneOwners;
    TSet<FGameplayTag> UsedHitZoneTags;

    for (int32 ZoneIndex = 0; ZoneIndex < HitZones.Num(); ++ZoneIndex)
    {
        const FROPHitZone& HitZone = HitZones[ZoneIndex];
        const FString ZoneLabel = FString::Printf(TEXT("HitZones[%d] '%s'"), ZoneIndex, *HitZone.HitZoneName.ToString());

        if (HitZone.Bones.IsEmpty())
        {
            AddWarning(FString::Printf(TEXT("%s : no bones (never hit)"), *ZoneLabel));
        }

        if (!HitZone.HitZoneTag.IsValid())
        {
            AddWarning(FString::Printf(TEXT("%s : HitZoneTag is empty"), *ZoneLabel));
        }
        else if (UsedHitZoneTags.Contains(HitZone.HitZoneTag))
        {
            AddWarning(FString::Printf(TEXT("%s : HitZoneTag '%s' is used by another zone"), *ZoneLabel, *HitZone.HitZoneTag.ToString()));
        }
        else
        {
            UsedHitZoneTags.Add(HitZone.HitZoneTag);
        }

        for (const FBoneReference& BoneRef : HitZone.Bones)
        {
            const FName& Bone = BoneRef.BoneName;

            if (Bone.IsNone())
            {
                AddError(FString::Printf(TEXT("%s : empty bone name"), *ZoneLabel));
                continue;
            }

            if (const int32* OwnerIndex = BoneOwners.Find(Bone))
            {
                AddError(FString::Printf(TEXT("%s : bone '%s' is already in HitZones[%d]"), *ZoneLabel, *Bone.ToString(), *OwnerIndex));
                continue;
            }

            BoneOwners.Add(Bone, ZoneIndex);

            if (Skeleton && Skeleton->GetReferenceSkeleton().FindBoneIndex(Bone) == INDEX_NONE)
            {
                AddError(FString::Printf(TEXT("%s : bone '%s' is not in skeleton %s"), *ZoneLabel, *Bone.ToString(), *GetNameSafe(Skeleton)));
            }
        }

        if (HitZone.bBreakable && HitZone.PartHealth <= 0.f)
        {
            AddError(FString::Printf(TEXT("%s : breakable but PartHealth is 0"), *ZoneLabel));
        }

        for (const TPair<FGameplayTag, float>& Pair : HitZone.Resistances)
        {
            if (!Pair.Key.IsValid())
            {
                AddError(FString::Printf(TEXT("%s : resistance with empty damage type"), *ZoneLabel));
            }
        }
    }

    // DefaultHitZone은 Bone목록을 사용하지 않음
    if (false == DefaultHitZone.Bones.IsEmpty())
    {
        AddWarning(TEXT("DefaultHitZone: Bone are ignored!!"));
    }

    if (DefaultHitZone.bBreakable)
    {
        AddWarning(TEXT("DefaultHitZone: bBreakable is ignored!!"));
    }

    return Result;
}
#endif
#pragma endregion
// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPSkillHitImportLibrary.h"
#include "ROPEditorSettings.h"
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <Engine/DataTable.h>
#include <GameplayEffect.h>
#include <Misc/FileHelper.h>
#include <Misc/Paths.h>
#include <Dom/JsonObject.h>
#include <Serialization/JsonReader.h>
#include <Serialization/JsonSerializer.h>

namespace ROPSkillHitImport
{
    namespace
    {
        /* Original ratio 1000 = 1.0x, original times are in milliseconds */
        constexpr float RatioScale = 1000.f;
        constexpr float MillisecondsToSeconds = 0.001f;

        /* Number field (Default if missing). JSON numbers are read as double, returned as float */
        float GetFloat(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, float Default = 0.f)
        {
            double Value = Default;
            return (Object.IsValid() && Object->TryGetNumberField(Field, Value)) ? static_cast<float>(Value) : Default;
        }

        bool GetBool(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
        {
            bool bValue = false;
            return Object.IsValid() && Object->TryGetBoolField(Field, bValue) && bValue;
        }

        FString GetString(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
        {
            FString Value;
            return (Object.IsValid() && Object->TryGetStringField(Field, Value)) ? Value : FString();
        }

        /* "ELPhysicalDamageType::E_SLASH" -> "E_SLASH" */
        FString EnumValueName(const FString& Full)
        {
            int32 Index = INDEX_NONE;
            return Full.FindLastChar(TEXT(':'), Index) ? Full.Mid(Index + 1) : Full;
        }

        /* Problems collected during conversion (for the report) */
        struct FImportIssues
        {
            TMap<FString, int32> UnknownValues;     // "field = original value" -> row count
            TSet<FString> MissingTags;              // tag names that are not registered
            TArray<FString> DuplicateRows;          // _code_name that appears more than once
        };

        /* Original swing power -> hit FX level. Values outside the five levels (E_NONE, 99) fall back to Medium */
        EROPHitFxLevel ToHitFxLevel(const FString& OriginalValue)
        {
            const FString Value = EnumValueName(OriginalValue);
            if (Value == TEXT("E_VERYLIGHT")) { return EROPHitFxLevel::VeryLight; }
            if (Value == TEXT("E_LIGHT")) { return EROPHitFxLevel::Light; }
            if (Value == TEXT("E_HEAVY")) { return EROPHitFxLevel::Heavy; }
            if (Value == TEXT("E_VERYHEAVY")) { return EROPHitFxLevel::VeryHeavy; }
            return EROPHitFxLevel::Medium;
        }

        /* Original "projectile attached to the target on hit" -> the GameplayEffect we apply instead.
           Only the projectiles listed here are converted (rose marks of the RoseSword fable arts). Others give no effect */
        TSubclassOf<UGameplayEffect> ToOnHitTargetEffect(const FString& ProjectileCodeName, FImportIssues& Issues)
        {
            static const TMap<FString, FString> Table =
            {
                { TEXT("Rosesword_Fable_BLD"), TEXT("/Game/Data/GameplayEffect/Player/GE_RoseMark_Blade.GE_RoseMark_Blade_C") },
                { TEXT("Rosesword_Fable_HND"), TEXT("/Game/Data/GameplayEffect/Player/GE_RoseMark_Handle.GE_RoseMark_Handle_C") },
            };

            const FString* ClassPath = Table.Find(ProjectileCodeName);
            if (!ClassPath)
            {
                return nullptr;
            }

            UClass* EffectClass = LoadClass<UGameplayEffect>(nullptr, **ClassPath);
            if (!EffectClass)
            {
                Issues.UnknownValues.FindOrAdd(FString::Printf(TEXT("on hit effect not found = %s"), **ClassPath))++;
            }

            return EffectClass;
        }

        /* Original damage type -> tag. E_NONE gives an empty tag */
        FGameplayTag ToDamageTypeTag(const FString& OriginalValue, const TMap<FString, FString>& Table, const TCHAR* FieldName, FImportIssues& Issues)
        {
            const FString Value = EnumValueName(OriginalValue);
            if (Value.IsEmpty() || Value == TEXT("E_NONE"))
            {
                return FGameplayTag();
            }

            const FString* TagName = Table.Find(Value);
            if (!TagName)
            {
                Issues.UnknownValues.FindOrAdd(FString::Printf(TEXT("%s = %s"), FieldName, *Value))++;
                return FGameplayTag();
            }

            /* Not registered -> empty tag (no error) */
            const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*TagName), false);
            if (!Tag.IsValid())
            {
                Issues.MissingTags.Add(*TagName);
            }

            return Tag;
        }

        EROPHitDirectionBasis ToDirectionBasis(const FString& OriginalValue, FImportIssues& Issues)
        {
            const FString Value = EnumValueName(OriginalValue);
            if (Value == TEXT("E_ATTACKER")) { return EROPHitDirectionBasis::Attacker; }
            if (Value == TEXT("E_HITCOLLISION")) { return EROPHitDirectionBasis::SwingDirection; }
            if (Value == TEXT("E_HITPOSITION")) { return EROPHitDirectionBasis::HitPosition; }

            Issues.UnknownValues.FindOrAdd(FString::Printf(TEXT("_hit_direction_type = %s"), *Value))++;
            return EROPHitDirectionBasis::Attacker;
        }

        EROPHitMotionType ToHitMotion(const FString& OriginalValue, FImportIssues& Issues)
        {
            static const TMap<FString, EROPHitMotionType> Map =
            {
                { TEXT("E_NONE"),             EROPHitMotionType::None },
                { TEXT("E_HIT"),              EROPHitMotionType::Hit },
                { TEXT("E_KNOCKBACK_WEAK"),   EROPHitMotionType::KnockbackWeak },
                { TEXT("E_KNOCKBACK"),        EROPHitMotionType::Knockback },
                { TEXT("E_KNOCKBACK_STRONG"), EROPHitMotionType::KnockbackStrong },
                { TEXT("E_DOWN_DRAG"),        EROPHitMotionType::DownDrag },
                { TEXT("E_DOWN_STAMP"),       EROPHitMotionType::DownStamp },
                { TEXT("E_DOWN_AWAY"),        EROPHitMotionType::DownAway },
                { TEXT("E_DOWN_UP"),          EROPHitMotionType::DownUp },
                { TEXT("E_ENDURE"),           EROPHitMotionType::Endure },
                { TEXT("E_DISABLE_MOTION"),   EROPHitMotionType::DisableMotion },
                { TEXT("E_WIRE_HIT"),         EROPHitMotionType::WireHit },
                { TEXT("E_WIRE_PULLING"),     EROPHitMotionType::WirePulling },
            };

            const FString Value = EnumValueName(OriginalValue);
            if (const EROPHitMotionType* Found = Map.Find(Value))
            {
                return *Found;
            }

            Issues.UnknownValues.FindOrAdd(FString::Printf(TEXT("_hit_motion_type = %s"), *Value))++;
            return EROPHitMotionType::Hit;
        }

        EROPHitHostileType ToHostileType(const FString& OriginalValue, FImportIssues& Issues)
        {
            static const TMap<FString, EROPHitHostileType> Map =
            {
                { TEXT("E_ENEMY"),          EROPHitHostileType::Enemy },
                { TEXT("E_ALL"),            EROPHitHostileType::All },
                { TEXT("E_ALL_AND_SELF"),   EROPHitHostileType::AllAndSelf },
                { TEXT("E_FATAL_ONLY"),     EROPHitHostileType::FatalOnly },
                { TEXT("E_FRIEND"),         EROPHitHostileType::Friend },
                { TEXT("E_SELF"),           EROPHitHostileType::Self },
            };

            const FString Value = EnumValueName(OriginalValue);
            if (const EROPHitHostileType* Found = Map.Find(Value))
            {
                return *Found;
            }

            Issues.UnknownValues.FindOrAdd(FString::Printf(TEXT("_hostile_type = %s"), *Value))++;
            return EROPHitHostileType::Enemy;
        }

        EROPGuardAttackType ToGuardAttackType(const FString& OriginalValue, FImportIssues& Issues)
        {
            const FString Value = EnumValueName(OriginalValue);
            if (Value == TEXT("E_NORMAL")) { return EROPGuardAttackType::Normal; }
            if (Value == TEXT("E_STRONG")) { return EROPGuardAttackType::Strong; }
            if (Value == TEXT("E_HEAVY")) { return EROPGuardAttackType::Heavy; }

            Issues.UnknownValues.FindOrAdd(FString::Printf(TEXT("_guard_attack_type = %s"), *Value))++;
            return EROPGuardAttackType::Normal;
        }

        EROPRepulseDirection ToRepulseDirection(const FString& OriginalValue, FImportIssues& Issues)
        {
            const FString Value = EnumValueName(OriginalValue);
            if (Value == TEXT("E_NONE")) { return EROPRepulseDirection::None; }
            if (Value == TEXT("E_LEFT")) { return EROPRepulseDirection::Left; }
            if (Value == TEXT("E_RIGHT")) { return EROPRepulseDirection::Right; }

            Issues.UnknownValues.FindOrAdd(FString::Printf(TEXT("_repulse_direction = %s"), *Value))++;
            return EROPRepulseDirection::None;
        }

        /* One original row -> FROPSkillHitRow */
        FROPSkillHitRow MakeRow(const TSharedPtr<FJsonObject>& Src, FImportIssues& Issues)
        {
            /* Original damage type -> our tag (Damage.Type.*) */
            static const TMap<FString, FString> PhysicalTags =
            {
                { TEXT("E_SLASH"),  TEXT("Damage.Type.Physical.Slash") },
                { TEXT("E_STRIKE"), TEXT("Damage.Type.Physical.Strike") },
                { TEXT("E_PIERCE"), TEXT("Damage.Type.Physical.Pierce") },
            };
            static const TMap<FString, FString> ElementTags =
            {
                { TEXT("E_FIRE"),     TEXT("Damage.Type.Element.Fire") },
                { TEXT("E_ELECTRIC"), TEXT("Damage.Type.Element.Electric") },
                { TEXT("E_ACID"),     TEXT("Damage.Type.Element.Acid") },
            };

            FROPSkillHitRow Row;

            /* Target */
            Row.HostileType = ToHostileType(GetString(Src, TEXT("_hostile_type")), Issues);

            /* Damage */
            Row.PhysicalDamageType = ToDamageTypeTag(GetString(Src, TEXT("_physical_damage_type")), PhysicalTags, TEXT("_physical_damage_type"), Issues);
            Row.PhysicalDamageRatio = GetFloat(Src, TEXT("_physical_damage_ratio"), RatioScale) / RatioScale;
            Row.ElementDamageType = ToDamageTypeTag(GetString(Src, TEXT("_element_damage_type")), ElementTags, TEXT("_element_damage_type"), Issues);
            Row.ElementDamageRatio = GetFloat(Src, TEXT("_element_damage_ratio"), RatioScale) / RatioScale;
            Row.GroggyDamageRatio = GetFloat(Src, TEXT("_groggy_damage_ratio")) / RatioScale;
            Row.ToughDamageRatio = GetFloat(Src, TEXT("_tough_damage_ratio"), RatioScale) / RatioScale;

            /* Reaction */
            Row.HitDirectionBasis = ToDirectionBasis(GetString(Src, TEXT("_hit_direction_type")), Issues);
            Row.HitMotionType = ToHitMotion(GetString(Src, TEXT("_hit_motion_type")), Issues);
            Row.HitAnimDuration = GetFloat(Src, TEXT("_hit_anim_duration")) * MillisecondsToSeconds;
            Row.KnockbackDistance = GetFloat(Src, TEXT("_knockback_distance"));
            Row.KnockbackDuration = GetFloat(Src, TEXT("_knockback_duration")) * MillisecondsToSeconds;
            Row.KnockbackScale = GetFloat(Src, TEXT("_knockback_scale"), 1.f);

            Row.AttackerHitStopDuration = GetFloat(Src, TEXT("_stiffen_duration_attacker")) * MillisecondsToSeconds;
            Row.AttackerHitStopPlayRate = GetFloat(Src, TEXT("_stiffen_playrate_attacker"));
            Row.DefenderHitStopDuration = GetFloat(Src, TEXT("_stiffen_duration_defender")) * MillisecondsToSeconds;
            Row.DefenderHitStopPlayRate = GetFloat(Src, TEXT("_stiffen_playrate_defender"));

            /* Guard */
            Row.bGuardBreakAttack = GetBool(Src, TEXT("_guard_break_attack"));
            Row.GuardPenetrationRatio = GetFloat(Src, TEXT("_guard_penetration_ratio"), RatioScale) / RatioScale;
            Row.GuardStaminaDamageRatio = GetFloat(Src, TEXT("_guard_stamina_damage_ratio"), RatioScale) / RatioScale;
            Row.GuardKnockbackDistance = GetFloat(Src, TEXT("_guard_knockback_distance"));
            Row.GuardKnockbackDuration = GetFloat(Src, TEXT("_guard_knockback_duration")) * MillisecondsToSeconds;
            Row.GuardAttackType = ToGuardAttackType(GetString(Src, TEXT("_guard_attack_type")), Issues);
            Row.GuardHitDuration = GetFloat(Src, TEXT("_guard_hit_duration")) * MillisecondsToSeconds;
            Row.bAllow360Guard = GetBool(Src, TEXT("_allow_360_guard"));
            Row.bFuryAttack = GetBool(Src, TEXT("_fury_attack"));

            /* Repulse */
            Row.RepulseDirection = ToRepulseDirection(GetString(Src, TEXT("_repulse_direction")), Issues);
            Row.bIgnoreRepulseHit = GetBool(Src, TEXT("_ignore_repulse_hit"));
            Row.bIgnoreRepulseEnv = GetBool(Src, TEXT("_ignore_repulse_env"));
            Row.bIgnoreRepulseGuard = GetBool(Src, TEXT("_ignore_repulse_guard"));

            /* Stamina */
            Row.ConsumeStaminaRatio = GetFloat(Src, TEXT("_consume_stamina_ratio")) / RatioScale;
            Row.ConsumeStaminaPoint = GetFloat(Src, TEXT("_consume_stamina_point"));

            /* Fable */
            Row.FableGainRatio = GetFloat(Src, TEXT("_attack_gain_frenzy_point_ratio")) / RatioScale;

            /* Guard Regain */
            Row.GuardRegainHealRatio = GetFloat(Src, TEXT("_guard_regain_attack_heal_ratio")) / RatioScale;

            /* Durability : the original spends the attacker's weapon durability only on direct weapon hits (E_WEAPON) */
            Row.DurabilityCostRatio = GetString(Src, TEXT("_skill_hit_type")).EndsWith(TEXT("E_WEAPON"))
                && !GetString(Src, TEXT("_skill_hit_type")).EndsWith(TEXT("E_PROJECTILE_WEAPON"))
                ? GetFloat(Src, TEXT("_sharpness_reduce_value_ratio")) / RatioScale : 0.f;
            Row.GuardDurabilityCostRatio = GetFloat(Src, TEXT("_guard_sharpness_durability_ratio")) / RatioScale;

            /* Hit FX (which hit effect to show : level, angle, off) */
            Row.HitFxLevel = ToHitFxLevel(GetString(Src, TEXT("_hit_fx_level")));
            Row.HitFxAngle = GetFloat(Src, TEXT("_hit_fx_angle"));
            Row.bIgnoreHitFx = GetBool(Src, TEXT("_ignore_hit_fx"));

            /* On hit : the original attaches a projectile to the target (_hit_generate_prj_code_name). We apply a GameplayEffect instead */
            Row.OnHitTargetEffect = ToOnHitTargetEffect(GetString(Src, TEXT("_hit_generate_prj_code_name")), Issues);

            /* Ignore */
            Row.bIgnoreDodge = GetBool(Src, TEXT("_ignore_dodge"));
            Row.bIgnoreGuard = GetBool(Src, TEXT("_ignore_guard"));
            Row.bIgnorePerfectGuard = GetBool(Src, TEXT("_ignore_perfect_guard"));
            Row.bIgnoreParry = GetBool(Src, TEXT("_ignore_parry"));
            Row.bIgnoreSuperArmor = GetBool(Src, TEXT("_ignore_super_armor"));
            Row.bIgnoreInvincible = GetBool(Src, TEXT("_ignore_invincible"));
            Row.bIgnoreGrabbed = GetBool(Src, TEXT("_ignore_grabbed"));
            Row.bIgnorePlayer = GetBool(Src, TEXT("_ignore_pc"));
            Row.bIgnoreNPC = GetBool(Src, TEXT("_ignore_npc"));

            return Row;
        }
    }
}

FString UROPSkillHitImportLibrary::ImportSkillHitTable(UDataTable* Table, bool bApply)
{
    using namespace ROPSkillHitImport;

    if (!Table || Table->GetRowStruct() != FROPSkillHitRow::StaticStruct())
    {
        return TEXT("Error : table is null or its row struct is not FROPSkillHitRow");
    }

    /* 1. Read the original JSON */
    const FString JsonPath = FPaths::Combine(UROPEditorSettings::Get()->FModelContentRoot.Path, TEXT("ContentInfo/InfoAsset/SkillHitInfo.json"));

    FString Text;
    if (!FFileHelper::LoadFileToString(Text, *JsonPath))
    {
        return FString::Printf(TEXT("Error : cannot read %s"), *JsonPath);
    }

    TArray<TSharedPtr<FJsonValue>> Root;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || Root.IsEmpty())
    {
        return FString::Printf(TEXT("Error : invalid json %s"), *JsonPath);
    }

    /* Root[0].Properties.ContentInfoDB._SkillHitInfo_array */
    const TSharedPtr<FJsonObject> Asset = Root[0]->AsObject();
    const TSharedPtr<FJsonObject>* Properties = nullptr;
    const TSharedPtr<FJsonObject>* ContentInfoDB = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;

    if (!Asset.IsValid()
        || !Asset->TryGetObjectField(TEXT("Properties"), Properties)
        || !(*Properties)->TryGetObjectField(TEXT("ContentInfoDB"), ContentInfoDB)
        || !(*ContentInfoDB)->TryGetArrayField(TEXT("_SkillHitInfo_array"), Rows))
    {
        return TEXT("Error : _SkillHitInfo_array not found");
    }

    /* 2. Convert */
    FImportIssues Issues;
    TArray<TPair<FName, FROPSkillHitRow>> NewRows;
    TSet<FName> SeenNames;
    NewRows.Reserve(Rows->Num());

    for (const TSharedPtr<FJsonValue>& Value : *Rows)
    {
        const TSharedPtr<FJsonObject> Src = Value.IsValid() ? Value->AsObject() : nullptr;
        const FString CodeName = GetString(Src, TEXT("_code_name"));
        if (CodeName.IsEmpty() || CodeName == TEXT("None"))
        {
            continue;
        }

        /* Keep the first row when the same code appears again */
        const FName RowName(*CodeName);
        if (SeenNames.Contains(RowName))
        {
            Issues.DuplicateRows.Add(CodeName);
            continue;
        }

        SeenNames.Add(RowName);
        NewRows.Emplace(RowName, MakeRow(Src, Issues));
    }

    /* 3. Apply (empty, then refill) */
    if (bApply)
    {
        Table->Modify();
        Table->EmptyTable();

        for (const TPair<FName, FROPSkillHitRow>& Pair : NewRows)
        {
            Table->AddRow(Pair.Key, Pair.Value);
        }

        Table->MarkPackageDirty();
    }

    /* 4. Report */
    FString Report = FString::Printf(TEXT("%s SkillHit rows : %d (source %d) -> %s\n"),
        bApply ? TEXT("Imported") : TEXT("Dry run"), NewRows.Num(), Rows->Num(), *GetNameSafe(Table));

    if (!Issues.MissingTags.IsEmpty())
    {
        Report += FString::Printf(TEXT("Not registered tags (left empty, re-run after registering) : %s\n"),
            *FString::Join(Issues.MissingTags.Array(), TEXT(", ")));
    }

    for (const TPair<FString, int32>& Pair : Issues.UnknownValues)
    {
        Report += FString::Printf(TEXT("Unknown value : %s (%d rows, default used)\n"), *Pair.Key, Pair.Value);
    }

    if (!Issues.DuplicateRows.IsEmpty())
    {
        Report += FString::Printf(TEXT("Duplicate code names (first kept) : %d\n"), Issues.DuplicateRows.Num());
    }

    return Report;
}
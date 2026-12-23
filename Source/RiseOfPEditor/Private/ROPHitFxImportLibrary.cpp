// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPHitFxImportLibrary.h"
#include "ROPEditorSettings.h"
#include <Data/Fx/ROPHitFxRow.h>
#include <Data/Fx/ROPHitSoundRow.h>
#include <Sound/SoundBase.h>
#include <Engine/DataTable.h>
#include <NiagaraSystem.h>
#include <Misc/FileHelper.h>
#include <Misc/PackageName.h>
#include <Misc/Paths.h>
#include <Dom/JsonObject.h>
#include <Serialization/JsonReader.h>
#include <Serialization/JsonSerializer.h>

namespace ROPHitFxImport
{
    namespace
    {
        struct FImportIssues
        {
            /* "field = value" -> row count */
            TMap<FString, int32> UnknownValues;

            /* Niagara systems referenced by the table / the ones that do not exist in the project yet */
            TSet<FString> Systems;
            TSet<FString> MissingSystems;
        };

        /* "ELHitFXType::E_BASE" -> "BASE" */
        FString GetEnumName(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
        {
            FString Value;
            if (!Object.IsValid() || !Object->TryGetStringField(Field, Value))
            {
                return FString();
            }

            int32 Index = INDEX_NONE;
            if (Value.FindLastChar(TEXT(':'), Index))
            {
                Value.RightChopInline(Index + 1);
            }

            Value.RemoveFromStart(TEXT("E_"));
            return Value;
        }

        void AddUnknown(FImportIssues& Issues, const TCHAR* Field, const FString& Value)
        {
            Issues.UnknownValues.FindOrAdd(FString::Printf(TEXT("%s = %s"), Field, *Value))++;
        }

        EROPHitFxType ToHitFxType(const FString& Name, FImportIssues& Issues)
        {
            if (Name == TEXT("BASE"))       { return EROPHitFxType::Base; }
            if (Name == TEXT("PHYSICAL"))   { return EROPHitFxType::Physical; }
            if (Name == TEXT("ELEMENTAL"))  { return EROPHitFxType::Elemental; }
            if (Name == TEXT("ADDITIONAL")) { return EROPHitFxType::Additional; }

            AddUnknown(Issues, TEXT("HitFxType"), Name);
            return EROPHitFxType::Base;
        }

        EROPHitFxEvent ToHitFxEvent(const FString& Name, FImportIssues& Issues)
        {
            if (Name == TEXT("NORMALATTACK"))    { return EROPHitFxEvent::NormalAttack; }
            if (Name == TEXT("DEFENCE"))         { return EROPHitFxEvent::Defence; }
            if (Name == TEXT("PHYSICALNORMAL"))  { return EROPHitFxEvent::PhysicalNormal; }
            if (Name == TEXT("PHYSICALDEAD"))    { return EROPHitFxEvent::PhysicalDead; }
            if (Name == TEXT("ELEMENTALNORMAL")) { return EROPHitFxEvent::ElementalNormal; }
            if (Name == TEXT("ELEMENTALDEAD"))   { return EROPHitFxEvent::ElementalDead; }
            if (Name == TEXT("SPECIAL"))         { return EROPHitFxEvent::Special; }
            if (Name == TEXT("FATAL"))           { return EROPHitFxEvent::Fatal; }

            AddUnknown(Issues, TEXT("Event"), Name);
            return EROPHitFxEvent::NormalAttack;
        }

        EROPHitFxVictim ToVictimType(const FString& Name, FImportIssues& Issues)
        {
            if (Name == TEXT("ALL")) { return EROPHitFxVictim::All; }
            if (Name == TEXT("PC"))  { return EROPHitFxVictim::Player; }
            if (Name == TEXT("NPC")) { return EROPHitFxVictim::NPC; }

            AddUnknown(Issues, TEXT("Victim_Type"), Name);
            return EROPHitFxVictim::All;
        }

        /* The project uses the original surface numbers (DefaultEngine.ini PhysicsSettings) */
        EPhysicalSurface ToSurface(const FString& Name, FImportIssues& Issues)
        {
            if (Name.IsEmpty() || Name == TEXT("NONE")) { return SurfaceType_Default; }
            if (Name == TEXT("SKIN"))        { return SurfaceType10; }
            if (Name == TEXT("PLASTIC"))     { return SurfaceType11; }
            if (Name == TEXT("CRYSTAL"))     { return SurfaceType12; }
            if (Name == TEXT("METAL"))       { return SurfaceType13; }
            if (Name == TEXT("STONE"))       { return SurfaceType14; }
            if (Name == TEXT("WOOD"))        { return SurfaceType15; }
            if (Name == TEXT("CARCASSSKIN")) { return SurfaceType17; }
            if (Name == TEXT("CARBON"))      { return SurfaceType20; }
            if (Name == TEXT("ICE"))         { return SurfaceType25; }

            AddUnknown(Issues, TEXT("Attacker_Material"), Name);
            return SurfaceType_Default;
        }

        FROPHitFxEntry MakeEntry(const TSharedPtr<FJsonObject>& Row, const TCHAR* Field, FImportIssues& Issues)
        {
            FROPHitFxEntry Entry;

            const TSharedPtr<FJsonObject>* Src = nullptr;
            if (!Row.IsValid() || !Row->TryGetObjectField(Field, Src))
            {
                return Entry;
            }

            /* Niagara.AssetPathName ("None" when the cell is empty) */
            const TSharedPtr<FJsonObject>* Niagara = nullptr;
            FString AssetPath;
            if ((*Src)->TryGetObjectField(TEXT("Niagara"), Niagara) && (*Niagara)->TryGetStringField(TEXT("AssetPathName"), AssetPath)
                && !AssetPath.IsEmpty() && AssetPath != TEXT("None"))
            {
                Issues.Systems.Add(AssetPath);

                /* 프로젝트에 아직 없는 시스템은 빈 칸으로 둔다 (없는 에셋을 가리키는 참조를 표에 남기지 않는다 : 에셋 검사·쿠킹 경고 방지). 만든 뒤 다시 임포트하면 연결된다 */
                if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(AssetPath)))
                {
                    Entry.Niagara = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(AssetPath));
                }
                else
                {
                    Issues.MissingSystems.Add(FPaths::GetBaseFilename(AssetPath));
                }
            }

            const TArray<TSharedPtr<FJsonValue>>* Scalars = nullptr;
            if ((*Src)->TryGetArrayField(TEXT("ScalarParameters"), Scalars))
            {
                for (const TSharedPtr<FJsonValue>& Value : *Scalars)
                {
                    const TSharedPtr<FJsonObject> Pair = Value.IsValid() ? Value->AsObject() : nullptr;
                    FString Key;
                    double Number = 0.0;
                    if (Pair.IsValid() && Pair->TryGetStringField(TEXT("Key"), Key) && Pair->TryGetNumberField(TEXT("Value"), Number))
                    {
                        Entry.ScalarParameters.Add(FName(*Key), static_cast<float>(Number));
                    }
                }
            }

            const TArray<TSharedPtr<FJsonValue>>* Colors = nullptr;
            if ((*Src)->TryGetArrayField(TEXT("ColorParameters"), Colors))
            {
                for (const TSharedPtr<FJsonValue>& Value : *Colors)
                {
                    const TSharedPtr<FJsonObject> Pair = Value.IsValid() ? Value->AsObject() : nullptr;
                    const TSharedPtr<FJsonObject>* Color = nullptr;
                    FString Key;
                    if (Pair.IsValid() && Pair->TryGetStringField(TEXT("Key"), Key) && Pair->TryGetObjectField(TEXT("Value"), Color))
                    {
                        double R = 0.0, G = 0.0, B = 0.0, A = 1.0;
                        (*Color)->TryGetNumberField(TEXT("R"), R);
                        (*Color)->TryGetNumberField(TEXT("G"), G);
                        (*Color)->TryGetNumberField(TEXT("B"), B);
                        (*Color)->TryGetNumberField(TEXT("A"), A);
                        Entry.ColorParameters.Add(FName(*Key), FLinearColor(R, G, B, A));
                    }
                }
            }

            FString Socket;
            if ((*Src)->TryGetStringField(TEXT("SocketToAttach"), Socket) && !Socket.IsEmpty() && Socket != TEXT("None"))
            {
                Entry.SocketToAttach = FName(*Socket);
            }

            return Entry;
        }

        FROPHitFxRow MakeRow(const TSharedPtr<FJsonObject>& Src, FImportIssues& Issues)
        {
            FROPHitFxRow Row;

            Row.HitFxType = ToHitFxType(GetEnumName(Src, TEXT("HitFxType")), Issues);
            Row.Event = ToHitFxEvent(GetEnumName(Src, TEXT("Event")), Issues);
            Row.AttackerSurface = ToSurface(GetEnumName(Src, TEXT("Attacker_Material")), Issues);
            Row.VictimType = ToVictimType(GetEnumName(Src, TEXT("Victim_Type")), Issues);

            FString Attribute;
            if (Src->TryGetStringField(TEXT("Attribute"), Attribute) && !Attribute.IsEmpty() && Attribute != TEXT("None"))
            {
                Row.Attribute = FName(*Attribute);
            }

            Row.FX_VeryLight = MakeEntry(Src, TEXT("FX_VeryLight"), Issues);
            Row.FX_Light = MakeEntry(Src, TEXT("FX_Light"), Issues);
            Row.FX_Medium = MakeEntry(Src, TEXT("FX_Medium"), Issues);
            Row.FX_Heavy = MakeEntry(Src, TEXT("FX_Heavy"), Issues);
            Row.FX_VeryHeavy = MakeEntry(Src, TEXT("FX_VeryHeavy"), Issues);

            return Row;
        }

        EROPHitSoundEvent ToHitSoundEvent(const FString& Name, FImportIssues& Issues)
        {
            if (Name == TEXT("NORMALATTACK"))         { return EROPHitSoundEvent::NormalAttack; }
            if (Name == TEXT("ELEMENTATTACK"))        { return EROPHitSoundEvent::ElementAttack; }
            if (Name == TEXT("FATAL"))                { return EROPHitSoundEvent::Fatal; }
            if (Name == TEXT("PHYSICALGUARD"))        { return EROPHitSoundEvent::PhysicalGuard; }
            if (Name == TEXT("ELEMENTGUARD"))         { return EROPHitSoundEvent::ElementGuard; }
            if (Name == TEXT("PHYSICALPERFECTGUARD")) { return EROPHitSoundEvent::PhysicalPerfectGuard; }
            if (Name == TEXT("ELEMENTPERFECTGUARD"))  { return EROPHitSoundEvent::ElementPerfectGuard; }
            if (Name == TEXT("GUARDPARRY"))           { return EROPHitSoundEvent::GuardParry; }
            if (Name == TEXT("DASHPARRY"))            { return EROPHitSoundEvent::DashParry; }
            if (Name == TEXT("GUARDBREAK"))           { return EROPHitSoundEvent::GuardBreak; }
            if (Name == TEXT("WEAPONBREAK"))          { return EROPHitSoundEvent::WeaponBreak; }
            if (Name == TEXT("PARALYZATION"))         { return EROPHitSoundEvent::Paralyzation; }
            if (Name == TEXT("DEAD"))                 { return EROPHitSoundEvent::Dead; }
            if (Name == TEXT("CRITICAL"))             { return EROPHitSoundEvent::Critical; }
            if (Name == TEXT("COUNTER"))              { return EROPHitSoundEvent::Counter; }

            AddUnknown(Issues, TEXT("Event"), Name);
            return EROPHitSoundEvent::NormalAttack;
        }

        /* SFX_*.AssetPathName ("None" when the cell is empty) */
        TSoftObjectPtr<USoundBase> MakeSound(const TSharedPtr<FJsonObject>& Row, const TCHAR* Field, FImportIssues& Issues)
        {
            const TSharedPtr<FJsonObject>* Src = nullptr;
            FString AssetPath;
            if (!Row.IsValid() || !Row->TryGetObjectField(Field, Src) || !(*Src)->TryGetStringField(TEXT("AssetPathName"), AssetPath)
                || AssetPath.IsEmpty() || AssetPath == TEXT("None"))
            {
                return TSoftObjectPtr<USoundBase>();
            }

            Issues.Systems.Add(AssetPath);
            if (!FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(AssetPath)))
            {
                Issues.MissingSystems.Add(AssetPath);

                /* 프로젝트에 아직 없는 소리는 빈 칸으로 둔다 (위 나이아가라와 같은 이유) */
                return TSoftObjectPtr<USoundBase>();
            }

            return TSoftObjectPtr<USoundBase>(FSoftObjectPath(AssetPath));
        }

        FROPHitSoundRow MakeSoundRow(const TSharedPtr<FJsonObject>& Src, FImportIssues& Issues)
        {
            FROPHitSoundRow Row;

            Row.Event = ToHitSoundEvent(GetEnumName(Src, TEXT("Event")), Issues);
            Row.AttackerSurface = ToSurface(GetEnumName(Src, TEXT("AttackerMaterial")), Issues);
            Row.Surface = ToSurface(GetEnumName(Src, TEXT("Material")), Issues);
            Row.VictimType = ToVictimType(GetEnumName(Src, TEXT("Victim_Type")), Issues);

            FString Attribute;
            if (Src->TryGetStringField(TEXT("Attribute"), Attribute) && !Attribute.IsEmpty() && Attribute != TEXT("None"))
            {
                Row.Attribute = FName(*Attribute);
            }

            Row.SFX_VeryLight = MakeSound(Src, TEXT("SFX_VeryLight"), Issues);
            Row.SFX_Light = MakeSound(Src, TEXT("SFX_Light"), Issues);
            Row.SFX_Medium = MakeSound(Src, TEXT("SFX_Medium"), Issues);
            Row.SFX_Heavy = MakeSound(Src, TEXT("SFX_Heavy"), Issues);
            Row.SFX_VeryHeavy = MakeSound(Src, TEXT("SFX_VeryHeavy"), Issues);

            return Row;
        }
    }
}

FString UROPHitFxImportLibrary::ImportHitFxTable(UDataTable* Table, bool bApply)
{
    return ImportHitFxTableFromFile(Table, FPaths::Combine(UROPEditorSettings::Get()->FModelContentRoot.Path, TEXT("DataPackage/DataTable/HitFxTable.json")), bApply);
}

FString UROPHitFxImportLibrary::ImportHitFxTableFromFile(UDataTable* Table, const FString& JsonPath, bool bApply)
{
    using namespace ROPHitFxImport;

    if (!Table || Table->GetRowStruct() != FROPHitFxRow::StaticStruct())
    {
        return TEXT("Error : table is null or its row struct is not FROPHitFxRow");
    }

    /* 1. Read the JSON (original table export, or a file in the same shape) */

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

    /* Root[0].Rows : { row name : row } */
    const TSharedPtr<FJsonObject> Asset = Root[0]->AsObject();
    const TSharedPtr<FJsonObject>* Rows = nullptr;
    if (!Asset.IsValid() || !Asset->TryGetObjectField(TEXT("Rows"), Rows))
    {
        return TEXT("Error : Rows not found");
    }

    /* 2. Convert */
    FImportIssues Issues;
    TArray<TPair<FName, FROPHitFxRow>> NewRows;
    NewRows.Reserve((*Rows)->Values.Num());

    for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*Rows)->Values)
    {
        const TSharedPtr<FJsonObject> Src = Pair.Value.IsValid() ? Pair.Value->AsObject() : nullptr;
        if (Src.IsValid())
        {
            NewRows.Emplace(FName(*Pair.Key), MakeRow(Src, Issues));
        }
    }

    /* 3. Apply (empty, then refill) */
    if (bApply)
    {
        Table->Modify();
        Table->EmptyTable();

        for (const TPair<FName, FROPHitFxRow>& Pair : NewRows)
        {
            Table->AddRow(Pair.Key, Pair.Value);
        }

        Table->MarkPackageDirty();
    }

    /* 4. Report */
    FString Report = FString::Printf(TEXT("%s HitFx rows : %d -> %s\n"), bApply ? TEXT("Imported") : TEXT("Dry run"), NewRows.Num(), *GetNameSafe(Table));
    Report += FString::Printf(TEXT("Niagara systems referenced : %d, not in the project yet : %d\n"), Issues.Systems.Num(), Issues.MissingSystems.Num());

    if (!Issues.MissingSystems.IsEmpty())
    {
        TArray<FString> Names = Issues.MissingSystems.Array();
        Names.Sort();
        Report += FString::Printf(TEXT("Missing : %s\n"), *FString::Join(Names, TEXT(", ")));
    }

    for (const TPair<FString, int32>& Pair : Issues.UnknownValues)
    {
        Report += FString::Printf(TEXT("Unknown value : %s (%d rows, default used)\n"), *Pair.Key, Pair.Value);
    }

    return Report;
}

FString UROPHitFxImportLibrary::ImportHitSoundTable(UDataTable* Table, bool bApply)
{
    return ImportHitSoundTableFromFile(Table, FPaths::Combine(UROPEditorSettings::Get()->FModelContentRoot.Path, TEXT("DataPackage/DataTable/HitSFXTable.json")), bApply);
}

FString UROPHitFxImportLibrary::ImportHitSoundTableFromFile(UDataTable* Table, const FString& JsonPath, bool bApply)
{
    using namespace ROPHitFxImport;

    if (!Table || Table->GetRowStruct() != FROPHitSoundRow::StaticStruct())
    {
        return TEXT("Error : table is null or its row struct is not FROPHitSoundRow");
    }

    /* 1. Read the JSON (original table export, or a file in the same shape) */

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

    const TSharedPtr<FJsonObject> Asset = Root[0]->AsObject();
    const TSharedPtr<FJsonObject>* Rows = nullptr;
    if (!Asset.IsValid() || !Asset->TryGetObjectField(TEXT("Rows"), Rows))
    {
        return TEXT("Error : Rows not found");
    }

    /* 2. Convert */
    FImportIssues Issues;
    TArray<TPair<FName, FROPHitSoundRow>> NewRows;
    NewRows.Reserve((*Rows)->Values.Num());

    for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*Rows)->Values)
    {
        const TSharedPtr<FJsonObject> Src = Pair.Value.IsValid() ? Pair.Value->AsObject() : nullptr;
        if (Src.IsValid())
        {
            NewRows.Emplace(FName(*Pair.Key), MakeSoundRow(Src, Issues));
        }
    }

    /* 3. Apply (empty, then refill) */
    if (bApply)
    {
        Table->Modify();
        Table->EmptyTable();

        for (const TPair<FName, FROPHitSoundRow>& Pair : NewRows)
        {
            Table->AddRow(Pair.Key, Pair.Value);
        }

        Table->MarkPackageDirty();
    }

    /* 4. Report (missing sounds as full object paths, one per line : usable as an import list) */
    FString Report = FString::Printf(TEXT("%s HitSound rows : %d -> %s\n"), bApply ? TEXT("Imported") : TEXT("Dry run"), NewRows.Num(), *GetNameSafe(Table));
    Report += FString::Printf(TEXT("Sounds referenced : %d, not in the project yet : %d\n"), Issues.Systems.Num(), Issues.MissingSystems.Num());

    TArray<FString> Missing = Issues.MissingSystems.Array();
    Missing.Sort();
    for (const FString& Path : Missing)
    {
        Report += FString::Printf(TEXT("Missing : %s\n"), *Path);
    }

    for (const TPair<FString, int32>& Pair : Issues.UnknownValues)
    {
        Report += FString::Printf(TEXT("Unknown value : %s (%d rows, default used)\n"), *Pair.Key, Pair.Value);
    }

    return Report;
}

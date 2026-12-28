// Fill out your copyright notice in the Description page of Project Settings.

#include "Data/Fx/ROPFxSubsystem.h"
#include <Data/Fx/ROPFxSettings.h>
#include <Data/MaterialVarying/ROPMaterialVaryingData.h>
#include <GlobalDefines/ROPLogDefines.h>

#include <Engine/DataTable.h>
#include <Engine/Engine.h>
#include <Engine/GameInstance.h>
#include <Engine/World.h>
#include <Misc/PackageName.h>
#include <NiagaraSystem.h>
#include <Sound/SoundBase.h>
#include <Camera/CameraShakeBase.h>

void UROPFxSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    const UROPFxSettings* Settings = GetDefault<UROPFxSettings>();
    HitFxTable = LoadTable(Settings->HitFxTable, FROPHitFxRow::StaticStruct());

    /* 무기 전용 표 : 서버도 든다 (전용 줄이 있는 타격인지 서버가 알아야 큐에 행 이름을 싣는다) */
    CustomHitFxTable = LoadTable(Settings->CustomHitFxTable, FROPHitFxRow::StaticStruct());
    CustomHitSoundTable = LoadTable(Settings->CustomHitSoundTable, FROPHitSoundRow::StaticStruct());

    /* 연출 에셋은 데디케이티드 서버에서 쓰지 않는다 */
    const UGameInstance* GameInstance = GetGameInstance();
    if (nullptr == GameInstance || GameInstance->IsDedicatedServerInstance())
    {
        return;
    }

    /* 시작할 때 한 번 (전투 중에는 불러오지 않는다) */
    FuryAttackParticle = Settings->FuryAttackParticle.LoadSynchronous();
    FuryAttackSound = Settings->FuryAttackSound.LoadSynchronous();
    FuryAttackMaterialVaryingOn = Settings->FuryAttackMaterialVaryingOn.LoadSynchronous();
    FuryAttackMaterialVaryingOff = Settings->FuryAttackMaterialVaryingOff.LoadSynchronous();

    LoadHitFxSystems(HitFxTable);

    HitSoundTable = LoadTable(Settings->HitSoundTable, FROPHitSoundRow::StaticStruct());
    LoadHitSounds(HitSoundTable);

    /* 무기 전용 표가 가리키는 에셋도 같이 불러 둔다 */
    LoadHitFxSystems(CustomHitFxTable);
    LoadHitSounds(CustomHitSoundTable);

    UE_LOG(LogROPAbility, Log, TEXT("FxSubsystem : loaded %d hit fx systems, %d hit sounds (custom rows : fx %d, sound %d)"),
        HitFxSystems.Num(), HitSounds.Num(),
        CustomHitFxTable ? CustomHitFxTable->GetRowMap().Num() : 0, CustomHitSoundTable ? CustomHitSoundTable->GetRowMap().Num() : 0);

    PerfectGuardCameraShake = Settings->PerfectGuardCameraShake.LoadSynchronous();
    PerfectGuardFuryCameraShake = Settings->PerfectGuardFuryCameraShake.LoadSynchronous();

    GuardCameraShake = Settings->GuardCameraShake.LoadSynchronous();
    GuardStrongCameraShake = Settings->GuardStrongCameraShake.LoadSynchronous();
    GuardBreakCameraShake = Settings->GuardBreakCameraShake.LoadSynchronous();
}

void UROPFxSubsystem::Deinitialize()
{
    PerfectGuardCameraShake = nullptr;
    PerfectGuardFuryCameraShake = nullptr;
    GuardCameraShake = nullptr;
    GuardStrongCameraShake = nullptr;
    GuardBreakCameraShake = nullptr;
    FuryAttackParticle = nullptr;
    FuryAttackSound = nullptr;
    FuryAttackMaterialVaryingOn = nullptr;
    FuryAttackMaterialVaryingOff = nullptr;
    HitFxSystems.Reset();
    HitFxTable = nullptr;
    HitSounds.Reset();
    HitSoundTable = nullptr;
    CustomHitFxTable = nullptr;
    CustomHitSoundTable = nullptr;

    Super::Deinitialize();
}

UROPFxSubsystem* UROPFxSubsystem::Get(const UObject* WorldContextObject)
{
    if (nullptr == GEngine)
    {
        return nullptr;
    }

    const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
    const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
    return GameInstance ? GameInstance->GetSubsystem<UROPFxSubsystem>() : nullptr;
}

void UROPFxSubsystem::GatherHitFx(const FROPHitFxQuery& Query, TArray<const FROPHitFxEntry*>& OutEntries) const
{
    if (nullptr == HitFxTable || Query.AttackName.IsNone())
    {
        return;
    }

    TArray<const FROPHitFxRow*, TInlineAllocator<2>> Rows;

    if (EROPHitFxEvent::Defence == Query.Event)
    {
        Rows.Add(FindHitFxRow(EROPHitFxType::Base, EROPHitFxEvent::Defence, Query.AttackName, Query));
    }
    else
    {
        /* 기본 층 : 공격 종류 */
        Rows.Add(FindHitFxRow(EROPHitFxType::Base, EROPHitFxEvent::NormalAttack, Query.AttackName, Query));

        /* 재질 층 : <재질>_<공격 종류> */
        if (!Query.VictimSurfaceName.IsNone())
        {
            const FName PhysicalAttribute(*FString::Printf(TEXT("%s_%s"), *Query.VictimSurfaceName.ToString(), *Query.AttackName.ToString()));
            Rows.Add(FindHitFxRow(EROPHitFxType::Physical, EROPHitFxEvent::PhysicalNormal, PhysicalAttribute, Query));
        }
    }

    for (const FROPHitFxRow* Row : Rows)
    {
        if (nullptr == Row)
        {
            continue;
        }

        const FROPHitFxEntry& Entry = Row->GetEntry(Query.Level);
        if (!Entry.Niagara.IsNull())
        {
            OutEntries.Add(&Entry);
        }
    }

    /* 사망 FX : 덧붙는 층. 원작 표는 사망 행의 Light 칸만 채워 두었으므로 세기와 무관하게 채워진 칸을 쓴다 */
    if (Query.bKilled && EROPHitFxEvent::Defence != Query.Event && !Query.VictimSurfaceName.IsNone())
    {
        const FROPHitFxRow* DeadRow = FindHitFxRow(EROPHitFxType::Additional, EROPHitFxEvent::PhysicalDead, Query.VictimSurfaceName, Query);
        if (const FROPHitFxEntry* DeadEntry = DeadRow ? DeadRow->FindNearestEntry(Query.Level) : nullptr)
        {
            OutEntries.Add(DeadEntry);
        }
    }
}

const FROPHitFxRow* UROPFxSubsystem::FindHitFxRow(EROPHitFxType Type, EROPHitFxEvent Event, FName Attribute, const FROPHitFxQuery& Query) const
{
    const EROPHitFxVictim VictimType = Query.bVictimIsPlayer ? EROPHitFxVictim::Player : EROPHitFxVictim::NPC;

    /* 점수가 가장 높은 행 : 공격자 재질 일치 +2, 맞은 쪽 종류 일치 +1. 재질·종류가 다른 행은 후보가 아니다 */
    const FROPHitFxRow* BestRow = nullptr;
    int32 BestScore = -1;

    for (const TPair<FName, uint8*>& Pair : HitFxTable->GetRowMap())
    {
        const FROPHitFxRow* Row = reinterpret_cast<const FROPHitFxRow*>(Pair.Value);
        if (nullptr == Row || Row->HitFxType != Type || Row->Event != Event || Row->Attribute != Attribute)
        {
            continue;
        }

        int32 Score = 0;

        if (Row->AttackerSurface == Query.AttackerSurface)
        {
            Score += 2;
        }
        else if (Row->AttackerSurface != SurfaceType_Default)
        {
            continue;
        }

        if (Row->VictimType == VictimType)
        {
            Score += 1;
        }
        else if (Row->VictimType != EROPHitFxVictim::All)
        {
            continue;
        }

        if (Score > BestScore)
        {
            BestScore = Score;
            BestRow = Row;
        }
    }

    return BestRow;
}

void UROPFxSubsystem::LoadHitFxSystems(const UDataTable* Table)
{
    if (nullptr == Table)
    {
        return;
    }

    /* 표 전체에서 시스템 경로를 모은다. 아직 만들지 않은 시스템(패키지 없음)은 뺀다 */
    TSet<FSoftObjectPath> Paths;
    for (const TPair<FName, uint8*>& Pair : Table->GetRowMap())
    {
        const FROPHitFxRow* Row = reinterpret_cast<const FROPHitFxRow*>(Pair.Value);
        if (nullptr == Row)
        {
            continue;
        }

        for (const FROPHitFxEntry* Entry : { &Row->FX_VeryLight, &Row->FX_Light, &Row->FX_Medium, &Row->FX_Heavy, &Row->FX_VeryHeavy })
        {
            const FSoftObjectPath& Path = Entry->Niagara.ToSoftObjectPath();
            if (Path.IsValid() && FPackageName::DoesPackageExist(Path.GetLongPackageName()))
            {
                Paths.Add(Path);
            }
        }
    }

    for (const FSoftObjectPath& Path : Paths)
    {
        if (UNiagaraSystem* System = Cast<UNiagaraSystem>(Path.TryLoad()))
        {
            HitFxSystems.AddUnique(System);
        }
    }
}

USoundBase* UROPFxSubsystem::FindHitSound(const FROPHitSoundQuery& Query) const
{
    if (nullptr == HitSoundTable)
    {
        return nullptr;
    }

    const EROPHitFxVictim VictimType = Query.bVictimIsPlayer ? EROPHitFxVictim::Player : EROPHitFxVictim::NPC;

    /* 점수가 가장 높은 행 : 맞은 재질 일치 +4, 공격자 재질 일치 +2, 맞은 쪽 종류 일치 +1. 값이 다른 행은 후보가 아니다 (Default / All 행만 대신 쓸 수 있다) */
    const FROPHitSoundRow* BestRow = nullptr;
    int32 BestScore = -1;

    for (const TPair<FName, uint8*>& Pair : HitSoundTable->GetRowMap())
    {
        const FROPHitSoundRow* Row = reinterpret_cast<const FROPHitSoundRow*>(Pair.Value);
        if (nullptr == Row || Row->Event != Query.Event || Row->Attribute != Query.Attribute)
        {
            continue;
        }

        int32 Score = 0;

        if (Row->Surface == Query.Surface)
        {
            Score += 4;
        }
        else if (Row->Surface != SurfaceType_Default)
        {
            continue;
        }

        if (Row->AttackerSurface == Query.AttackerSurface)
        {
            Score += 2;
        }
        else if (Row->AttackerSurface != SurfaceType_Default)
        {
            continue;
        }

        if (Row->VictimType == VictimType)
        {
            Score += 1;
        }
        else if (Row->VictimType != EROPHitFxVictim::All)
        {
            continue;
        }

        if (Score > BestScore)
        {
            BestScore = Score;
            BestRow = Row;
        }
    }

    /* 시작할 때 불러 둔 것만 돌려준다 (여기서 불러오지 않는다) */
    return BestRow ? BestRow->GetSound(Query.Level).Get() : nullptr;
}

void UROPFxSubsystem::LoadHitSounds(const UDataTable* Table)
{
    if (nullptr == Table)
    {
        return;
    }

    /* 표 전체에서 소리 경로를 모은다. 아직 가져오지 않은 소리(패키지 없음)는 뺀다 */
    TSet<FSoftObjectPath> Paths;
    for (const TPair<FName, uint8*>& Pair : Table->GetRowMap())
    {
        const FROPHitSoundRow* Row = reinterpret_cast<const FROPHitSoundRow*>(Pair.Value);
        if (nullptr == Row)
        {
            continue;
        }

        for (const TSoftObjectPtr<USoundBase>* Sound : { &Row->SFX_VeryLight, &Row->SFX_Light, &Row->SFX_Medium, &Row->SFX_Heavy, &Row->SFX_VeryHeavy })
        {
            const FSoftObjectPath& Path = Sound->ToSoftObjectPath();
            if (Path.IsValid() && FPackageName::DoesPackageExist(Path.GetLongPackageName()))
            {
                Paths.Add(Path);
            }
        }
    }

    for (const FSoftObjectPath& Path : Paths)
    {
        if (USoundBase* Sound = Cast<USoundBase>(Path.TryLoad()))
        {
            HitSounds.AddUnique(Sound);
        }
    }
}

bool UROPFxSubsystem::HasCustomHit(FName SkillHitRowName) const
{
    return (nullptr != FindCustomHitFxRow(SkillHitRowName)) || (nullptr != FindCustomHitSoundRow(SkillHitRowName));
}

const FROPHitFxRow* UROPFxSubsystem::FindCustomHitFxRow(FName SkillHitRowName) const
{
    if (nullptr == CustomHitFxTable || SkillHitRowName.IsNone())
    {
        return nullptr;
    }

    return CustomHitFxTable->FindRow<FROPHitFxRow>(SkillHitRowName, TEXT("ROPFxSubsystem"), false);
}

const FROPHitSoundRow* UROPFxSubsystem::FindCustomHitSoundRow(FName SkillHitRowName) const
{
    if (nullptr == CustomHitSoundTable || SkillHitRowName.IsNone())
    {
        return nullptr;
    }

    return CustomHitSoundTable->FindRow<FROPHitSoundRow>(SkillHitRowName, TEXT("ROPFxSubsystem"), false);
}

const UDataTable* UROPFxSubsystem::LoadTable(const TSoftObjectPtr<UDataTable>& TablePath, const UScriptStruct* RowStruct)
{
    const UDataTable* Table = TablePath.LoadSynchronous();

    /* 표가 아직 없는 프로젝트 상태에서도 돌아가야 해서 경고만 남긴다 (그 연출이 안 나올 뿐) */
    if (nullptr == Table)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("FxSubsystem : table load failed [%s]"), *TablePath.ToString());
        return nullptr;
    }

    /* 행 구조체가 다르면 조회가 엉뚱한 메모리를 읽는다 -> 쓰지 않는다 */
    if (Table->GetRowStruct() != RowStruct)
    {
        UE_LOG(LogROPAbility, Error, TEXT("FxSubsystem : row struct of [%s] is not %s"), *TablePath.ToString(), *GetNameSafe(RowStruct));
        return nullptr;
    }

    return Table;
}

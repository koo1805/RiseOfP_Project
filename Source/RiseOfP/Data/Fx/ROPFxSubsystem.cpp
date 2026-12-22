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

void UROPFxSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    LoadHitFxTable();

    /* 연출 에셋은 데디케이티드 서버에서 쓰지 않는다 */
    const UGameInstance* GameInstance = GetGameInstance();
    if (nullptr == GameInstance || GameInstance->IsDedicatedServerInstance())
    {
        return;
    }

    /* 시작할 때 한 번 (전투 중에는 불러오지 않는다) */
    const UROPFxSettings* Settings = GetDefault<UROPFxSettings>();
    FuryAttackParticle = Settings->FuryAttackParticle.LoadSynchronous();
    FuryAttackSound = Settings->FuryAttackSound.LoadSynchronous();
    FuryAttackMaterialVaryingOn = Settings->FuryAttackMaterialVaryingOn.LoadSynchronous();
    FuryAttackMaterialVaryingOff = Settings->FuryAttackMaterialVaryingOff.LoadSynchronous();

    LoadHitFxSystems();
}

void UROPFxSubsystem::Deinitialize()
{
    FuryAttackParticle = nullptr;
    FuryAttackSound = nullptr;
    FuryAttackMaterialVaryingOn = nullptr;
    FuryAttackMaterialVaryingOff = nullptr;
    HitFxSystems.Reset();
    HitFxTable = nullptr;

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

void UROPFxSubsystem::LoadHitFxTable()
{
    const UROPFxSettings* Settings = GetDefault<UROPFxSettings>();
    HitFxTable = Settings->HitFxTable.LoadSynchronous();

    /* 표가 아직 없는 프로젝트 상태에서도 돌아가야 해서 경고만 남긴다 (피격 FX가 안 나올 뿐) */
    if (nullptr == HitFxTable)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("FxSubsystem : hit fx table load failed [%s]"), *Settings->HitFxTable.ToString());
    }
    else if (HitFxTable->GetRowStruct() != FROPHitFxRow::StaticStruct())
    {
        /* 행 구조체가 다르면 조회가 엉뚱한 메모리를 읽는다 -> 쓰지 않는다 */
        UE_LOG(LogROPAbility, Error, TEXT("FxSubsystem : row struct of [%s] is not FROPHitFxRow"), *Settings->HitFxTable.ToString());
        HitFxTable = nullptr;
    }
}

void UROPFxSubsystem::LoadHitFxSystems()
{
    if (nullptr == HitFxTable)
    {
        return;
    }

    /* 표 전체에서 시스템 경로를 모은다. 아직 만들지 않은 시스템(패키지 없음)은 뺀다 */
    TSet<FSoftObjectPath> Paths;
    for (const TPair<FName, uint8*>& Pair : HitFxTable->GetRowMap())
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
            HitFxSystems.Add(System);
        }
    }

    UE_LOG(LogROPAbility, Log, TEXT("FxSubsystem : loaded %d hit fx systems"), HitFxSystems.Num());
}

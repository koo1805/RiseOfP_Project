// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>

class AROPPlayerState;
struct FROPGrowthStatEntry;
struct FROPPlayerSaveData;

/**
 * 플레이어 상태(인벤토리, 에르고, 강화) ↔ 저장용 데이터 변환 (서버)
 *
 * 저장 형식은 이 클래스만 안다. 형식을 바꿔 예전 데이터를 못 읽게 되면 SchemaVersion을 올리고 Apply에서 변환한다.
 *  inventory = { schema_version, entries : [{ entry_id, item_id, quantity, storage_quantity, equipped_slot }], active_slots : [{ group, slot }] }
 *  growth    = { schema_version, upgrades : { 스탯 태그 : 강화 횟수 } }  레벨과 스탯은 시작 값에 횟수를 더해 구한다
 */
class FROPPlayerSaveConverter
{
public:
    /* 지금 상태를 저장용 데이터로 꺼낸다. 인벤토리가 아직 구성되지 않았으면 false (저장하면 안 된다) */
    static bool Capture(const AROPPlayerState& PlayerState, FROPPlayerSaveData& OutSaveData);

    /* 저장용 데이터로 상태를 되돌린다. 읽을 수 없는 데이터면 아무것도 바꾸지 않고 false (이 플레이어는 저장하면 안 된다)
     * 게임에 없는 아이템은 로그를 남기고 건너뛴다. bRefill : 맵 이동처럼 소모품을 보충할지 (false면 저장된 수량 그대로) */
    static bool Apply(const FROPPlayerSaveData& SaveData, AROPPlayerState& PlayerState, bool bRefill);

private:
    /* 저장된 강화 횟수를 읽는다. Growth가 비어 있으면 빈 목록. 읽을 수 없으면 false */
    static bool ReadUpgrades(const FROPPlayerSaveData& SaveData, TArray<FROPGrowthStatEntry>& OutUpgrades);

private:
    static constexpr int32 SchemaVersion = 1;
    static constexpr int32 GrowthSchemaVersion = 1;
};

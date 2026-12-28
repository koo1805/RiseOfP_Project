// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Subsystems/GameInstanceSubsystem.h>
#include <Data/Fx/ROPHitFxRow.h>
#include <Data/Fx/ROPHitSoundRow.h>
#include "ROPFxSubsystem.generated.h"

class UDataTable;
class UNiagaraSystem;
class USoundBase;
class UROPMaterialVaryingData;
class UCameraShakeBase;

/*
 * 공용 연출 에셋 보관 창구 + 피격 FX·피격 소리 조회
 * - 무엇을 쓸지(경로)는 UROPFxSettings(Project Settings > Game > RiseOfP FX)에 있고, 불러온 에셋은 여기서 붙잡는다
 *   (DeveloperSettings는 경로만 든다. UROPSkillHitSubsystem과 같은 구조)
 * - 게임이 시작될 때 한 번 불러 둔다 -> 전투 중에 쓰는 쪽(노티파이·큐)은 불러오지 않고 받아 가기만 한다
 * - 데디케이티드 서버는 연출을 띄우지 않으므로 FX·소리는 불러오지 않는다 (피격 FX 표와 무기 전용 표만 든다)
 * - GameInstance마다 하나. 피격 FX는 각 클라이언트가 표를 보고 스스로 고른다
 */
UCLASS()
class RISEOFP_API UROPFxSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

#pragma region [Parent Functions Override]
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
#pragma endregion

#pragma region [Member Functions]
public:
    /* WorldContextObject가 속한 GameInstance의 서브시스템 (게임 월드가 아니면 nullptr, 예 : 애니메이션 에디터 미리보기) */
    static UROPFxSubsystem* Get(const UObject* WorldContextObject);
#pragma endregion

#pragma region [Fury Attack]
public:
    UNiagaraSystem* GetFuryAttackParticle() const { return FuryAttackParticle; }
    USoundBase* GetFuryAttackSound() const { return FuryAttackSound; }
    const UROPMaterialVaryingData* GetFuryAttackMaterialVaryingOn() const { return FuryAttackMaterialVaryingOn; }
    const UROPMaterialVaryingData* GetFuryAttackMaterialVaryingOff() const { return FuryAttackMaterialVaryingOff; }

private:
    UPROPERTY(Transient)
    TObjectPtr<UNiagaraSystem> FuryAttackParticle;

    UPROPERTY(Transient)
    TObjectPtr<USoundBase> FuryAttackSound;

    UPROPERTY(Transient)
    TObjectPtr<const UROPMaterialVaryingData> FuryAttackMaterialVaryingOn;

    UPROPERTY(Transient)
    TObjectPtr<const UROPMaterialVaryingData> FuryAttackMaterialVaryingOff;
#pragma endregion

#pragma region [Hit Fx]
public:
    /*
     * 조건에 맞는 피격 FX를 층마다 하나씩 모은다 (시스템이 비어 있는 칸은 넣지 않는다).
     * 그대로 맞음(NormalAttack) : 기본 층 <공격 종류> + 재질 층 <재질>_<공격 종류>
     * 막음(Defence)             : 기본 층 <Guard / PerfectGuard / FuryAttack / Parry>
     * 그대로 맞고 죽음(bKilled)  : 위에 더해 덧붙는 층의 사망 FX <재질>
     * 공격자 재질이 맞는 행을 먼저 찾고, 없으면 재질을 가리지 않는 행(Default)을 쓴다.
     * 돌려준 포인터는 이 서브시스템이 살아 있는 동안 유효하다.
     */
    void GatherHitFx(const FROPHitFxQuery& Query, TArray<const FROPHitFxEntry*>& OutEntries) const;

    const UDataTable* GetHitFxTable() const { return HitFxTable; }

private:
    /* 층·상황·세부 이름이 맞는 행 하나 (공격자 재질 일치 > Default, 맞은 쪽 종류 일치 > All) */
    const FROPHitFxRow* FindHitFxRow(EROPHitFxType Type, EROPHitFxEvent Event, FName Attribute, const FROPHitFxQuery& Query) const;

    /* 표(피격 FX 표, 무기 전용 표)가 가리키는 시스템 중 프로젝트에 있는 것을 불러 붙잡는다 */
    void LoadHitFxSystems(const UDataTable* Table);

private:
    /* 로드한 피격 FX 표 (GC가 지우지 않게 붙잡음) */
    UPROPERTY(Transient)
    TObjectPtr<const UDataTable> HitFxTable;

    /* 미리 불러 둔 피격 FX 시스템 (GC가 지우지 않게 붙잡음) */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UNiagaraSystem>> HitFxSystems;
#pragma endregion

#pragma region [Perfect Guard]
public:
    /* 퍼펙트 가드에 성공한 본인 화면의 카메라 흔들림 (bFuryAttack : 퓨리 공격을 막았을 때) */
    TSubclassOf<UCameraShakeBase> GetPerfectGuardCameraShake(bool bFuryAttack) const { return bFuryAttack ? PerfectGuardFuryCameraShake : PerfectGuardCameraShake; }

private:
    UPROPERTY(Transient)
    TSubclassOf<UCameraShakeBase> PerfectGuardCameraShake;

    UPROPERTY(Transient)
    TSubclassOf<UCameraShakeBase> PerfectGuardFuryCameraShake;
#pragma endregion

#pragma region [Guard]
public:
    /* 일반 가드로 막은 본인 화면의 카메라 흔들림 (가드 브레이크 > 강한 공격 > 기본) */
    TSubclassOf<UCameraShakeBase> GetGuardCameraShake(bool bGuardBroken, bool bStrongAttack) const
    {
        return bGuardBroken ? GuardBreakCameraShake : bStrongAttack ? GuardStrongCameraShake : GuardCameraShake;
    }

private:
    UPROPERTY(Transient)
    TSubclassOf<UCameraShakeBase> GuardCameraShake;

    UPROPERTY(Transient)
    TSubclassOf<UCameraShakeBase> GuardStrongCameraShake;

    UPROPERTY(Transient)
    TSubclassOf<UCameraShakeBase> GuardBreakCameraShake;
#pragma endregion

#pragma region [Hit Sound]
public:
    /*
     * 조건에 맞는 피격 소리 하나 (한 번 맞으면 소리는 하나). 맞는 행이 없거나 소리가 아직 프로젝트에 없으면 nullptr.
     * 맞은 재질 · 공격자 재질 · 맞은 쪽 종류가 맞는 행을 먼저 찾고, 없으면 그 조건을 가리지 않는 행(Default / All)을 쓴다.
     */
    USoundBase* FindHitSound(const FROPHitSoundQuery& Query) const;

private:
    /* 표(피격 소리 표, 무기 전용 표)가 가리키는 소리 중 프로젝트에 있는 것을 불러 붙잡는다 */
    void LoadHitSounds(const UDataTable* Table);

private:
    /* 로드한 피격 소리 표 (GC가 지우지 않게 붙잡음) */
    UPROPERTY(Transient)
    TObjectPtr<const UDataTable> HitSoundTable;

    /* 미리 불러 둔 피격 소리 (GC가 지우지 않게 붙잡음) */
    UPROPERTY(Transient)
    TArray<TObjectPtr<USoundBase>> HitSounds;
#pragma endregion

#pragma region [Custom Hit]
public:
    /*
     * 무기 전용 피격 연출 (원작 WeaponCustomHitFxData / WeaponCustomHitSFxData) : 히트 데이터 행마다 FX 한 줄 / 소리 한 줄.
     * 서버는 전용 줄이 있는 타격이면 피격 큐의 이펙트 컨텍스트(FROPGameplayEffectContext::SkillHitRowName)에 히트 데이터 행 이름을 실어 보내고,
     * 각 클라이언트가 그 이름으로 자기 표에서 찾는다. 표(에셋 경로만 든 가벼운 데이터)는 서버도 든다.
     */
    bool HasCustomHit(FName SkillHitRowName) const;

    /* 그 타격에 덧붙는 전용 FX 행. 없으면 nullptr */
    const FROPHitFxRow* FindCustomHitFxRow(FName SkillHitRowName) const;

    /* 그 타격의 피격 소리를 대신하는 전용 소리 행. 없으면 nullptr */
    const FROPHitSoundRow* FindCustomHitSoundRow(FName SkillHitRowName) const;

private:
    UPROPERTY(Transient)
    TObjectPtr<const UDataTable> CustomHitFxTable;

    UPROPERTY(Transient)
    TObjectPtr<const UDataTable> CustomHitSoundTable;
#pragma endregion

#pragma region [Table]
private:
    /* 표를 불러온다. 없으면 경고, 행 구조체가 다르면 오류를 남기고 nullptr (조회가 엉뚱한 메모리를 읽지 않게) */
    static const UDataTable* LoadTable(const TSoftObjectPtr<UDataTable>& TablePath, const UScriptStruct* RowStruct);
#pragma endregion
};

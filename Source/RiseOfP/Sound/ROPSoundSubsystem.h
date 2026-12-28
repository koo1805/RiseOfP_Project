// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Subsystems/WorldSubsystem.h>
#include <Game/Defines/ROPGameEnums.h>
#include <Sound/ROPMonologueRow.h>
#include "ROPSoundSubsystem.generated.h"

class USoundBase;
class UAudioComponent;
class UDataTable;
class AGameStateBase;
class AROPGSInGame;
class AROPMonsterBase;
struct FROPBGMRow;
struct FStreamableHandle;

/* 지금 나오는 대사가 바뀜 (bActive가 거짓이면 대사가 끝났다) */
DECLARE_MULTICAST_DELEGATE_TwoParams(FROPOnMonologueChanged, const FText& /*Text*/, bool /*bActive*/);

/**
 * 소리 담당 (월드 서브시스템) : 배경 음악(BGM) + 보스 대사
 *
 * - 맵마다 새로 생기고 맵이 바뀌면 같이 정리된다 (맵 이동 중에는 로딩 화면이 덮는다).
 * - 표의 경로는 UROPSoundSettings, 불러온 표는 이 서브시스템이 든다.
 * - 재생은 클라이언트만 한다. 데디케이티드 서버에는 보스 대사 표만 있다 (줄을 고르는 쪽이 서버라서).
 *
 * [BGM] (클라이언트 전용. 서버는 음악을 모른다)
 * - 어떤 곡을 틀지는 복제된 게임 상태만 보고 스스로 정한다 (RefreshAutoBGM) :
 *     · 보스와 싸우는 동안 (AROPGSInGame::IsBossEngaged) : 현재 보스의 클래스가 적힌 곡 (표의 BossClasses)
 *     · 그 밖 : 이 맵의 기본 곡 (AROPGameStateBase::DefaultBGMName), 없으면 끈다
 *     · 페이즈 전환 암전 중에는 바꾸지 않고, 암전이 걷힐 때 반영한다
 *   자동 선택 결과가 바뀔 때만 튼다. 그래서 직접 튼 곡(메인 메뉴 등)은 자동 선택이 바뀌기 전까지 그대로 흐른다.
 * - 곡은 한 번에 하나. 다른 곡을 틀면 이전 곡은 페이드 아웃하며 넘어간다(크로스페이드).
 * - 곡은 이름으로 튼다 (PlayBGMByName. 이름 = BGM 표의 행 이름). 곡 자체는 틀 때 비동기로 불러온다.
 *
 * [보스 대사]
 * - 서버 : UROPBossEncounterComponent가 보스 클래스·일어난 일로 행을 찾아(FindMonologueRowNames) 줄을 고르고,
 *          GameState의 멀티캐스트로 (행 이름, 줄 번호)를 보낸다
 * - 클라이언트 : GameState의 그 알림을 구독해 음성을 틀고(보스 위치), 지금 대사를 알린다 (OnMonologueChanged).
 *                자막 뷰모델(UROPViewModelMonologue)이 그 알림을 본다
 * - 대사는 한 번에 하나 : 새 대사가 오면 나오던 대사(음성·자막)를 끊고 넘어간다.
 */
UCLASS()
class RISEOFP_API UROPSoundSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    static UROPSoundSubsystem* Get(const UObject* WorldContextObject);

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

private:
    /* 표를 불러온다 (행 구조체가 다르면 쓰지 않는다) */
    void LoadBGMTable();
    void LoadMonologueTable();

#pragma region [BGM]
public:
    /* 곡 이름(BGM 표의 행 이름)으로 행을 찾는다. 없으면 nullptr */
    const FROPBGMRow* FindBGMRow(FName BGMName) const;

    /* 그 보스 클래스(부모 클래스 포함)가 적힌 행의 곡 이름. 없으면 None */
    FName FindBGMNameForBoss(const UClass* BossClass) const;

public:
    /* 곡 이름(BGM 표의 행 이름)으로 튼다. 곡이 아직 메모리에 없으면 불러온 뒤 튼다 (그 사이 틀던 곡은 그대로 흐른다).
       이미 같은 곡을 틀고 있으면 무시. 표에 없는 이름이면 경고만 남기고 아무것도 하지 않는다 */
    UFUNCTION(BlueprintCallable, Category = "BGM")
    void PlayBGMByName(FName BGMName, float FadeInTime = 0.f, float FadeOutTime = 1.f);

    /* 지금 틀고 있는(또는 불러오는 중인) 곡 이름. PlayBGMByName으로 튼 것이 아니면 None */
    UFUNCTION(BlueprintPure, Category = "BGM")
    FName GetCurrentBGMName() const { return CurrentName; }

    /* Sound를 튼다. 이미 같은 곡을 틀고 있으면 무시. 틀던 곡은 FadeOutTime 동안 사라진다 */
    UFUNCTION(BlueprintCallable, Category = "BGM")
    void PlayBGM(USoundBase* Sound, float FadeInTime = 0.f, float FadeOutTime = 1.f);

    /* 지금 곡을 FadeOutTime 동안 줄이며 끈다 */
    UFUNCTION(BlueprintCallable, Category = "BGM")
    void StopBGM(float FadeOutTime = 1.f);

    UFUNCTION(BlueprintPure, Category = "BGM")
    USoundBase* GetCurrentBGM() const { return CurrentSound; }

private:
    /* GameState가 정해짐 (클라이언트는 복제로 늦게 온다) → 그 GameState의 변화를 구독하고 곡을 다시 정한다 */
    void HandleGameStateSet(AGameStateBase* GameState);

    void BindGameState(AGameStateBase* GameState);
    void UnbindGameState();

    /* 인게임 GameState의 값이 바뀜 → 곡을 다시 정한다 */
    UFUNCTION()
    void HandleInGamePhaseChanged(EROPInGamePhase NewPhase, EROPInGamePhase OldPhase);
    void HandleCurrentBossChanged(AROPMonsterBase* NewBoss);
    void HandleBossEntryChanged();
    void HandleBossPhaseBlackoutChanged(bool bBlackout);

    /* 지금 틀 곡을 게임 상태로 다시 정하고, 지난번 자동 선택과 다르면 튼다 */
    void RefreshAutoBGM();

private:
    /* BGM 표 (행 = FROPBGMRow) */
    UPROPERTY(Transient)
    TObjectPtr<const UDataTable> BGMTable;

    UPROPERTY(Transient)
    TObjectPtr<USoundBase> CurrentSound;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> CurrentComponent;

    /* PlayBGMByName으로 요청한 곡 이름 (불러오는 중 포함) */
    FName CurrentName;

    /* 지난번 자동 선택 결과 (None = 곡 없음). 이 값이 바뀔 때만 튼다 */
    FName AutoBGMName;

    TWeakObjectPtr<AROPGSInGame> BoundInGameState;
    FDelegateHandle GameStateSetHandle;
    FDelegateHandle CurrentBossChangedHandle;
    FDelegateHandle BossEntryChangedHandle;
    FDelegateHandle BossPhaseBlackoutChangedHandle;

    /* 곡을 불러오는 중인 요청 (다른 곡을 요청하거나 끄면 버린다) */
    TSharedPtr<FStreamableHandle> LoadHandle;

private:
    /* 곡을 다 불러왔다 → 그사이 다른 곡을 요청하지 않았으면 튼다 */
    void HandleBGMLoaded(FName BGMName, TSoftObjectPtr<USoundBase> Sound, float FadeInTime, float FadeOutTime);
#pragma endregion

#pragma region [Monologue Table]
public:
    /* 행 이름으로 행을 찾는다. 없으면 nullptr */
    const FROPBossMonologueRow* FindMonologueRow(FName RowName) const;

    /* 그 보스 클래스가, 그 일이 생겼을 때 할 수 있는 대사 행 이름들 (UseSkill이면 SkillName도 맞아야 한다) */
    void FindMonologueRowNames(const UClass* BossClass, EROPBossMonologueEvent Event, FName SkillName, TArray<FName>& OutRowNames) const;

private:
    UPROPERTY(Transient)
    TObjectPtr<const UDataTable> MonologueTable;
#pragma endregion

#pragma region [Monologue Playback]
public:
    /* 지금 대사가 바뀜 (클라이언트) */
    FROPOnMonologueChanged OnMonologueChanged;

    bool IsMonologueActive() const { return bMonologueActive; }
    const FText& GetMonologueText() const { return MonologueText; }

private:
    /* GameState가 받은 보스 대사 알림 → 음성과 자막을 시작한다 */
    void HandleBossMonologue(FName RowName, int32 LineIndex);

    /* 음성을 다 불러왔다 → 그사이 다른 대사로 넘어가지 않았으면 튼다 */
    void HandleVoiceLoaded(int32 PlaySerial, TSoftObjectPtr<USoundBase> Voice);

    /* 대사 길이가 지남 → 자막을 내린다 */
    void HandleMonologueTimeUp();

    /* 나오던 대사를 끊는다 (음성 정지, 불러오던 것 취소) */
    void StopMonologue();

private:
    FDelegateHandle BossMonologueHandle;

    FText MonologueText;
    bool bMonologueActive = false;

    /* 대사마다 올라가는 번호 (늦게 끝난 음성 로드가 다음 대사를 건드리지 않게) */
    int32 MonologueSerial = 0;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> VoiceComponent;

    TSharedPtr<FStreamableHandle> VoiceLoadHandle;
    FTimerHandle MonologueTimeUpHandle;
#pragma endregion
};

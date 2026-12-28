// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPSoundSubsystem.h"
#include <Components/AudioComponent.h>
#include <Engine/World.h>
#include <Kismet/GameplayStatics.h>
#include <Sound/SoundBase.h>
#include <Engine/AssetManager.h>
#include <Engine/StreamableManager.h>
#include <Engine/DataTable.h>
#include <TimerManager.h>
#include <Sound/ROPBGMRow.h>
#include <Sound/ROPSoundSettings.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Game/State/ROPGameStateBase.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPSoundSubsystem* UROPSoundSubsystem::Get(const UObject* WorldContextObject)
{
    const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
    return World ? World->GetSubsystem<UROPSoundSubsystem>() : nullptr;
}

bool UROPSoundSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    if (!Super::ShouldCreateSubsystem(Outer))
    {
        return false;
    }

    /* 게임 월드(PIE 포함)에서만. 데디케이티드 서버에도 만든다 (보스 대사 표를 서버가 본다) */
    const UWorld* World = Cast<UWorld>(Outer);
    return World && World->IsGameWorld();
}

void UROPSoundSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    /* 표는 맵이 시작될 때 한 번 불러 둔다 (가벼운 표. 곡·음성은 틀 때 따로 불러온다) */
    LoadMonologueTable();

    /* 여기부터는 재생하는 쪽(클라이언트)만 */
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    LoadBGMTable();

    /* 곡 자동 선택·대사 알림 : GameState가 정해지면 붙는다 (이미 있으면 바로) */
    GameStateSetHandle = World->GameStateSetEvent.AddUObject(this, &ThisClass::HandleGameStateSet);
    HandleGameStateSet(World->GetGameState());
}

void UROPSoundSubsystem::Deinitialize()
{
    UnbindGameState();
    if (UWorld* World = GetWorld())
    {
        World->GameStateSetEvent.Remove(GameStateSetHandle);
    }
    GameStateSetHandle.Reset();

    /* BGM */
    if (LoadHandle.IsValid())
    {
        LoadHandle->CancelHandle();
        LoadHandle.Reset();
    }
    CurrentName = NAME_None;

    if (CurrentComponent)
    {
        CurrentComponent->Stop();
    }
    CurrentComponent = nullptr;
    CurrentSound = nullptr;

    /* 대사 */
    StopMonologue();

    Super::Deinitialize();
}

void UROPSoundSubsystem::LoadBGMTable()
{
    const TSoftObjectPtr<UDataTable>& TablePath = GetDefault<UROPSoundSettings>()->BGMTable;
    const UDataTable* Table = TablePath.LoadSynchronous();
    if (!Table)
    {
        UE_LOG(LogROPGame, Warning, TEXT("BGM : table load failed [%s]"), *TablePath.ToString());
        return;
    }

    /* 행 구조체가 다르면 조회가 엉뚱한 메모리를 읽는다 → 쓰지 않는다 */
    if (Table->GetRowStruct() != FROPBGMRow::StaticStruct())
    {
        UE_LOG(LogROPGame, Error, TEXT("BGM : row struct of [%s] is not ROPBGMRow"), *TablePath.ToString());
        return;
    }

    BGMTable = Table;
}

void UROPSoundSubsystem::LoadMonologueTable()
{
    const TSoftObjectPtr<UDataTable>& TablePath = GetDefault<UROPSoundSettings>()->BossMonologueTable;
    const UDataTable* Table = TablePath.LoadSynchronous();
    if (!Table)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Monologue : table load failed [%s]"), *TablePath.ToString());
        return;
    }

    if (Table->GetRowStruct() != FROPBossMonologueRow::StaticStruct())
    {
        UE_LOG(LogROPGame, Error, TEXT("Monologue : row struct of [%s] is not ROPBossMonologueRow"), *TablePath.ToString());
        return;
    }

    MonologueTable = Table;
}

#pragma region [BGM]
const FROPBGMRow* UROPSoundSubsystem::FindBGMRow(FName BGMName) const
{
    if (!BGMTable || BGMName.IsNone())
    {
        return nullptr;
    }

    return BGMTable->FindRow<FROPBGMRow>(BGMName, TEXT("FindBGMRow"), false);
}

FName UROPSoundSubsystem::FindBGMNameForBoss(const UClass* BossClass) const
{
    if (!BGMTable || !BossClass)
    {
        return NAME_None;
    }

    for (const TPair<FName, uint8*>& RowPair : BGMTable->GetRowMap())
    {
        const FROPBGMRow* Row = reinterpret_cast<const FROPBGMRow*>(RowPair.Value);
        if (!Row)
        {
            continue;
        }

        for (const TSoftClassPtr<AROPMonsterBase>& RowBossClass : Row->BossClasses)
        {
            /* 보스가 이미 스폰돼 있으므로 그 클래스는 로드돼 있다 (로드되지 않은 칸은 다른 보스) */
            const UClass* LoadedClass = RowBossClass.Get();
            if (LoadedClass && BossClass->IsChildOf(LoadedClass))
            {
                return RowPair.Key;
            }
        }
    }

    return NAME_None;
}

void UROPSoundSubsystem::PlayBGM(USoundBase* Sound, float FadeInTime, float FadeOutTime)
{
    if (!Sound)
    {
        StopBGM(FadeOutTime);
        return;
    }

    if (Sound == CurrentSound && CurrentComponent && CurrentComponent->IsPlaying())
    {
        return;
    }

    StopBGM(FadeOutTime);

    /* 맵이 바뀌면 월드와 함께 정리된다 (bPersistAcrossLevelTransition = false), 끝나면 스스로 정리 (bAutoDestroy) */
    CurrentComponent = UGameplayStatics::CreateSound2D(this, Sound, 1.f, 1.f, 0.f, nullptr, false, true);
    if (!CurrentComponent)
    {
        return;
    }

    CurrentSound = Sound;
    CurrentComponent->FadeIn(FadeInTime);
}

void UROPSoundSubsystem::StopBGM(float FadeOutTime)
{
    if (LoadHandle.IsValid())
    {
        LoadHandle->CancelHandle();
        LoadHandle.Reset();
    }
    CurrentName = NAME_None;

    if (CurrentComponent && CurrentComponent->IsPlaying())
    {
        if (FadeOutTime > 0.f)
        {
            /* 다 줄어들면 스스로 멈추고 정리된다 (CreateSound2D의 bAutoDestroy) */
            CurrentComponent->FadeOut(FadeOutTime, 0.f);
        }
        else
        {
            CurrentComponent->Stop();
        }
    }

    CurrentComponent = nullptr;
    CurrentSound = nullptr;
}

void UROPSoundSubsystem::PlayBGMByName(FName BGMName, float FadeInTime, float FadeOutTime)
{
    if (BGMName.IsNone())
    {
        StopBGM(FadeOutTime);
        return;
    }

    /* 이미 그 곡을 틀고 있거나 불러오는 중 */
    if (BGMName == CurrentName)
    {
        return;
    }

    const FROPBGMRow* Row = FindBGMRow(BGMName);
    if (!Row || Row->Sound.IsNull())
    {
        UE_LOG(LogROPGame, Warning, TEXT("BGM : no row or sound for [%s] in the BGM table"), *BGMName.ToString());
        return;
    }

    /* 앞서 불러오던 다른 곡은 버린다 */
    if (LoadHandle.IsValid())
    {
        LoadHandle->CancelHandle();
        LoadHandle.Reset();
    }
    CurrentName = BGMName;

    const TSoftObjectPtr<USoundBase> Sound = Row->Sound;
    if (Sound.IsValid())
    {
        HandleBGMLoaded(BGMName, Sound, FadeInTime, FadeOutTime);
        return;
    }

    /* 전투 중에 멈칫하지 않게 비동기로 불러온다. 다 오면 튼다 */
    LoadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Sound.ToSoftObjectPath(),
        FStreamableDelegate::CreateUObject(this, &ThisClass::HandleBGMLoaded, BGMName, Sound, FadeInTime, FadeOutTime));
}

void UROPSoundSubsystem::HandleBGMLoaded(FName BGMName, TSoftObjectPtr<USoundBase> Sound, float FadeInTime, float FadeOutTime)
{
    /* 불러오는 사이 다른 곡을 요청했거나 껐다 */
    if (BGMName != CurrentName)
    {
        return;
    }
    LoadHandle.Reset();

    USoundBase* LoadedSound = Sound.Get();
    if (!LoadedSound)
    {
        UE_LOG(LogROPGame, Warning, TEXT("BGM : sound load failed [%s] %s"), *BGMName.ToString(), *Sound.ToString());
        CurrentName = NAME_None;
        return;
    }

    /* PlayBGM이 틀던 곡을 끄며 이름을 지우므로 다시 넣는다 */
    PlayBGM(LoadedSound, FadeInTime, FadeOutTime);
    CurrentName = BGMName;
}

void UROPSoundSubsystem::HandleGameStateSet(AGameStateBase* GameState)
{
    if (!GameState)
    {
        return;
    }

    BindGameState(GameState);
    RefreshAutoBGM();
}

void UROPSoundSubsystem::BindGameState(AGameStateBase* GameState)
{
    UnbindGameState();

    AROPGSInGame* InGameState = Cast<AROPGSInGame>(GameState);
    if (!InGameState)
    {
        return;
    }

    BoundInGameState = InGameState;
    InGameState->OnInGamePhaseChanged.AddDynamic(this, &ThisClass::HandleInGamePhaseChanged);
    CurrentBossChangedHandle = InGameState->OnCurrentBossChanged.AddUObject(this, &ThisClass::HandleCurrentBossChanged);
    BossEntryChangedHandle = InGameState->OnBossEntryChanged.AddUObject(this, &ThisClass::HandleBossEntryChanged);
    BossPhaseBlackoutChangedHandle = InGameState->OnBossPhaseBlackoutChanged.AddUObject(this, &ThisClass::HandleBossPhaseBlackoutChanged);
    BossMonologueHandle = InGameState->OnBossMonologue.AddUObject(this, &ThisClass::HandleBossMonologue);
}

void UROPSoundSubsystem::UnbindGameState()
{
    if (AROPGSInGame* InGameState = BoundInGameState.Get())
    {
        InGameState->OnInGamePhaseChanged.RemoveDynamic(this, &ThisClass::HandleInGamePhaseChanged);
        InGameState->OnCurrentBossChanged.Remove(CurrentBossChangedHandle);
        InGameState->OnBossEntryChanged.Remove(BossEntryChangedHandle);
        InGameState->OnBossPhaseBlackoutChanged.Remove(BossPhaseBlackoutChangedHandle);
        InGameState->OnBossMonologue.Remove(BossMonologueHandle);
    }
    BoundInGameState.Reset();
    CurrentBossChangedHandle.Reset();
    BossEntryChangedHandle.Reset();
    BossPhaseBlackoutChangedHandle.Reset();
    BossMonologueHandle.Reset();
}

void UROPSoundSubsystem::HandleInGamePhaseChanged(EROPInGamePhase NewPhase, EROPInGamePhase OldPhase)
{
    RefreshAutoBGM();
}

void UROPSoundSubsystem::HandleCurrentBossChanged(AROPMonsterBase* NewBoss)
{
    RefreshAutoBGM();
}

void UROPSoundSubsystem::HandleBossEntryChanged()
{
    RefreshAutoBGM();
}

void UROPSoundSubsystem::HandleBossPhaseBlackoutChanged(bool bBlackout)
{
    /* 암전이 걷히면 그동안 미뤄 둔 곡 변경(새 페이즈 보스의 곡)을 반영한다 */
    RefreshAutoBGM();
}

void UROPSoundSubsystem::RefreshAutoBGM()
{
    const UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    /* 페이즈 전환 암전 중에는 곡을 바꾸지 않는다 (보스가 교체되는 순간이 아니라 화면이 밝아질 때 새 곡으로 넘어간다) */
    const AROPGSInGame* InGameState = BoundInGameState.Get();
    if (InGameState && InGameState->IsBossPhaseBlackout())
    {
        return;
    }

    /* 보스와 싸우는 중이면 그 보스의 곡, 아니면 이 맵의 기본 곡 */
    FName NewName = NAME_None;
    if (InGameState && InGameState->IsBossEngaged())
    {
        NewName = FindBGMNameForBoss(InGameState->GetCurrentBoss()->GetClass());
    }
    if (NewName.IsNone())
    {
        if (const AROPGameStateBase* GameStateBase = World->GetGameState<AROPGameStateBase>())
        {
            NewName = GameStateBase->GetDefaultBGMName();
        }
    }

    /* 자동 선택이 그대로면 건드리지 않는다 (직접 튼 곡을 끄지 않게) */
    if (NewName == AutoBGMName)
    {
        return;
    }

    UE_LOG(LogROPGame, Log, TEXT("BGM : %s -> %s"), *AutoBGMName.ToString(), *NewName.ToString());
    AutoBGMName = NewName;

    /* 이름이 None이면 끈다. 틀던 곡은 사라지며 넘어간다 */
    const UROPSoundSettings* Settings = GetDefault<UROPSoundSettings>();
    PlayBGMByName(NewName, Settings->AutoFadeInTime, Settings->AutoFadeOutTime);
}

#pragma endregion

#pragma region [Monologue]
const FROPBossMonologueRow* UROPSoundSubsystem::FindMonologueRow(FName RowName) const
{
    if (!MonologueTable || RowName.IsNone())
    {
        return nullptr;
    }

    return MonologueTable->FindRow<FROPBossMonologueRow>(RowName, TEXT("FindMonologueRow"), false);
}

void UROPSoundSubsystem::FindMonologueRowNames(const UClass* BossClass, EROPBossMonologueEvent Event, FName SkillName, TArray<FName>& OutRowNames) const
{
    OutRowNames.Reset();
    if (!MonologueTable || !BossClass)
    {
        return;
    }

    for (const TPair<FName, uint8*>& RowPair : MonologueTable->GetRowMap())
    {
        const FROPBossMonologueRow* Row = reinterpret_cast<const FROPBossMonologueRow*>(RowPair.Value);
        if (!Row || Row->Event != Event || Row->Lines.IsEmpty())
        {
            continue;
        }

        if (Event == EROPBossMonologueEvent::UseSkill && !Row->SkillNames.IsEmpty() && !Row->SkillNames.Contains(SkillName))
        {
            continue;
        }

        for (const TSoftClassPtr<AROPMonsterBase>& RowBossClass : Row->BossClasses)
        {
            /* 보스가 이미 스폰돼 있으므로 그 클래스는 로드돼 있다 (로드되지 않은 칸은 다른 보스) */
            const UClass* LoadedClass = RowBossClass.Get();
            if (LoadedClass && BossClass->IsChildOf(LoadedClass))
            {
                OutRowNames.Add(RowPair.Key);
                break;
            }
        }
    }
}

void UROPSoundSubsystem::HandleBossMonologue(FName RowName, int32 LineIndex)
{
    const FROPBossMonologueRow* Row = FindMonologueRow(RowName);
    UWorld* World = GetWorld();
    if (!World || !Row || !Row->Lines.IsValidIndex(LineIndex))
    {
        UE_LOG(LogROPGame, Warning, TEXT("Monologue : no line [%s : %d]"), *RowName.ToString(), LineIndex);
        return;
    }

    /* 나오던 대사는 끊고 넘어간다 */
    StopMonologue();
    ++MonologueSerial;

    const FROPBossMonologueLine& Line = Row->Lines[LineIndex];
    MonologueText = Line.Text;
    bMonologueActive = true;

    UE_LOG(LogROPGame, Log, TEXT("Monologue play : %s[%d] %.1fs"), *RowName.ToString(), LineIndex, Line.Duration);

    /* 음성 : 전투 중에 멈칫하지 않게 비동기로 불러와 튼다 */
    if (!Line.Voice.IsNull())
    {
        if (Line.Voice.IsValid())
        {
            HandleVoiceLoaded(MonologueSerial, Line.Voice);
        }
        else
        {
            VoiceLoadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Line.Voice.ToSoftObjectPath(),
                FStreamableDelegate::CreateUObject(this, &ThisClass::HandleVoiceLoaded, MonologueSerial, Line.Voice));
        }
    }

    OnMonologueChanged.Broadcast(MonologueText, true);

    World->GetTimerManager().SetTimer(MonologueTimeUpHandle, this, &ThisClass::HandleMonologueTimeUp, FMath::Max(Line.Duration, 0.1f), false);
}

void UROPSoundSubsystem::HandleVoiceLoaded(int32 PlaySerial, TSoftObjectPtr<USoundBase> Voice)
{
    /* 불러오는 사이 다른 대사로 넘어갔거나 끝났다 */
    if (PlaySerial != MonologueSerial || !bMonologueActive)
    {
        return;
    }
    VoiceLoadHandle.Reset();

    USoundBase* Sound = Voice.Get();
    if (!Sound)
    {
        return;
    }

    /* 보스 위치에서 낸다 (큐의 감쇠 설정을 따른다). 보스가 없으면 위치 없이 */
    const AROPGSInGame* InGameState = BoundInGameState.Get();
    AROPMonsterBase* Boss = InGameState ? InGameState->GetCurrentBoss() : nullptr;
    if (Boss && Boss->GetRootComponent())
    {
        VoiceComponent = UGameplayStatics::SpawnSoundAttached(Sound, Boss->GetRootComponent());
    }
    else
    {
        VoiceComponent = UGameplayStatics::CreateSound2D(this, Sound);
        if (VoiceComponent)
        {
            VoiceComponent->Play();
        }
    }
}

void UROPSoundSubsystem::HandleMonologueTimeUp()
{
    if (!bMonologueActive)
    {
        return;
    }

    /* 음성은 스스로 끝난다 (길이가 같다). 자막만 내린다 */
    bMonologueActive = false;
    OnMonologueChanged.Broadcast(MonologueText, false);
}

void UROPSoundSubsystem::StopMonologue()
{
    if (VoiceLoadHandle.IsValid())
    {
        VoiceLoadHandle->CancelHandle();
        VoiceLoadHandle.Reset();
    }

    if (VoiceComponent)
    {
        VoiceComponent->Stop();
    }
    VoiceComponent = nullptr;

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(MonologueTimeUpHandle);
    }

    bMonologueActive = false;
}

#pragma endregion

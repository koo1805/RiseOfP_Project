// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include "ROPPlayerSaveComponent.generated.h"

class AROPPlayerState;
class UROPPlayerDataSubsystem;

/**
 * 플레이어 데이터를 언제 불러오고 저장할지 정하는 컴포넌트 (게임모드에 붙인다, 서버 전용)
 *
 * 시작 인벤토리는 여기서 한 번만 구성한다.
 *  - 접속   : PreLoginAsync에서 불러오기 → InitNewPlayer에서 저장된 데이터 또는 초기 아이템
 *  - 맵 이동 : 이전 PlayerState에서 넘어온 것을 그대로 쓴다 (비어 있으면 비정상 → 초기 아이템)
 * 저장 시점 : 맵을 떠날 때(출발, 호텔 복귀), 접속 종료, 서버 종료, 로비에서 인벤토리, 재화, 강화가 바뀐 뒤
 *
 * 저장할 수 있는 플레이어만 AROPPlayerState::GetSavePlayerId()가 있다. 불러오기에 실패하면 비워 두어 기존 데이터를 덮어쓰지 않는다.
 */
UCLASS(ClassGroup = (Custom))
class RISEOFP_API UROPPlayerSaveComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPPlayerSaveComponent();

#pragma region[Member Functions]
public:
    /* 로비 : 플레이 중 인벤토리, 재화, 강화가 바뀌면 잠시 뒤 저장한다 (맵 안에서는 떠날 때만 저장) */
    void SetSaveOnChange(bool bEnable) { bSaveOnChange = bEnable; }

    /*
     * 접속 허락 전에 게임모드가 차례로 부른다. 셋 다 결과와 상관없이 끝나면 OnReady를 부른다
     *  1. VerifyAccount          : EOS 계정 확인 (EOS 없는 서버는 바로 끝난다)
     *  2. KickPreviousConnection : 같은 계정으로 남아 있는 접속(끊겼지만 아직 정리되지 않은 접속 등)을 저장하고 내보낸 뒤, 자리가 빌 때까지 기다린다
     *  3. LoadBeforeLogin        : 플레이어 데이터를 불러온다
     */
    void VerifyAccount(const FString& Options, TFunction<void()> OnReady);
    void KickPreviousConnection(const FString& Options, TFunction<void()> OnReady);
    void LoadBeforeLogin(const FString& Options, TFunction<void()> OnReady);

    /* 접속한 플레이어의 시작 인벤토리 구성 (캐릭터가 생기기 전) */
    void SetupNewPlayer(AROPPlayerState* PlayerState, const FString& Options);

    /* 맵 이동으로 넘어온 플레이어 확인 (캐릭터가 생기기 전) */
    void SetupTravelPlayer(AROPPlayerState* PlayerState);

    /* 저장. 저장할 수 없는 플레이어면 아무것도 하지 않는다. Reason은 로그용 */
    void SavePlayer(AROPPlayerState* PlayerState, const TCHAR* Reason);

    /* 접속 중인 전원 저장 */
    void SaveAllPlayers(const TCHAR* Reason);

private:
    /* 같은 계정으로 다시 접속한 플레이어의 이전 접속을 내보낸다 */
    void KickForNewConnection(AROPPlayerState* PreviousPlayer);

    /* 접속 옵션에서 저장소의 플레이어 ID를 만든다. 없으면 빈 문자열 (저장하지 않는 플레이어)
     *  - EOS 서버        : LoadBeforeLogin에서 확인된 계정 ID. 확인되지 않았으면 빈 문자열
     *  - EOS 없는 개발 서버 : temp_닉네임 (본인 확인이 안 되므로 시험용) */
    FString MakeSavePlayerId(const FString& Options) const;

    /* 같은 ID로 접속해 있는 다른 PlayerState. 없으면 nullptr */
    AROPPlayerState* FindConnectedPlayer(const FString& SavePlayerId, const AROPPlayerState* Excluding) const;

    /* 인벤토리, 재화, 강화 변경 구독 (로비) */
    void WatchChanges(AROPPlayerState* PlayerState);

    /* 바뀐 플레이어로 표시하고, 모아서 저장할 타이머를 건다 */
    void MarkChanged(TWeakObjectPtr<AROPPlayerState> PlayerState);

    /* 표시해 둔 플레이어 저장 */
    void SaveChangedPlayers();
#pragma endregion

private:
    bool bSaveOnChange = false;

    /* 접속을 허락하기 전에 확인한 계정. EOS 토큰 -> 계정 ID (토큰으로 찾으므로 접속 옵션의 다른 값을 바꿔도 남의 계정이 될 수 없다) */
    TMap<FString, FString> VerifiedAccounts;

    /* 바뀐 뒤 아직 저장하지 않은 플레이어 */
    TSet<TWeakObjectPtr<AROPPlayerState>> ChangedPlayers;

    FTimerHandle SaveChangedTimerHandle;
};

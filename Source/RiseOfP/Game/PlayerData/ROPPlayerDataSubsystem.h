// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Containers/Ticker.h>
#include <Subsystems/GameInstanceSubsystem.h>
#include <Interfaces/IHttpRequest.h>
#include "ROPPlayerDataSubsystem.generated.h"

class FJsonObject;

/* 저장소에 두는 플레이어 한 명의 데이터 */
struct FROPPlayerSaveData
{
    /* 보유 에르고 */
    int32 Ergo = 0;

    /* 인벤토리 (보유 아이템, 장착 슬롯, 활성 슬롯). 내용은 인벤토리 쪽이 만들고 읽는다 */
    TSharedPtr<FJsonObject> Inventory;

    /* 강화 (스탯별 강화 횟수). 비어 있으면 강화한 적 없는 플레이어. 저장할 때 비어 있으면 저장소의 값을 건드리지 않는다 */
    TSharedPtr<FJsonObject> Growth;
};

/* 불러오기 결과. Failed를 NewPlayer로 다루면 기존 데이터를 시작 아이템으로 덮어쓰게 된다 */
enum class EROPPlayerDataLoadResult : uint8
{
    /* 저장된 데이터가 있음 */
    Loaded,
    /* 저장소에 없는 플레이어 */
    NewPlayer,
    /* 응답 없음, 거절, 잘못된 내용. 이 플레이어는 저장하면 안 된다 */
    Failed,
};

/* 불러오기 완료 콜백. SaveData는 Loaded일 때만 값이 있다 */
DECLARE_DELEGATE_TwoParams(FROPOnPlayerDataLoaded, EROPPlayerDataLoadResult /* Result */, const FROPPlayerSaveData& /* SaveData */);

/* 저장 완료 콜백 */
DECLARE_DELEGATE_OneParam(FROPOnPlayerDataSaved, bool /* bSuccess */);

/**
 * 플레이어 데이터 저장소(Supabase) 통신 창구
 *
 * 데디케이티드 서버의 GameInstance에만 생긴다 (클라이언트는 저장소에 직접 접근하지 않는다).
 *  - LoadPlayerData : 플레이어 ID로 불러오기
 *  - SavePlayerData : 플레이어 ID로 전체 저장 (있으면 덮어쓰기)
 * 둘 다 바로 반환하고, 결과는 나중에 게임 스레드에서 콜백으로 온다.
 *
 * 저장이 일시적인 이유(응답 없음, 저장소 오류)로 실패하면 간격을 늘려 가며 몇 번 더 보낸다.
 *  - 기다리는 동안 새 저장이 들어오면 실패한 것은 버린다 (저장은 항상 전체 상태이므로 최신 것만 있으면 된다)
 *  - 기다리는 동안 불러오면 실패로 끝낸다 (저장소에는 아직 옛 값이 있어서, 불러와 저장하면 최신 값을 잃는다)
 *  - 오래 붙잡지 않는다. 그 플레이어가 다른 서버에서 저장한 뒤에 옛 값으로 덮어쓰지 않게 한다
 *
 * 주소와 비밀키는 환경 변수 ROP_SUPABASE_URL, ROP_SUPABASE_SECRET_KEY에서 읽는다. ini나 실행 인자에 적지 않는다.
 * 환경 변수가 없으면 IsAvailable()이 false이고 요청은 모두 실패로 끝난다.
 */
UCLASS()
class RISEOFP_API UROPPlayerDataSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

#pragma region[Parent Functions Override]
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
#pragma endregion

#pragma region[Member Functions]
public:
    /* WorldContextObject가 속한 GameInstance의 서브시스템 반환. 데디케이티드 서버가 아니면 nullptr */
    static UROPPlayerDataSubsystem* Get(const UObject* WorldContextObject);

    /* 저장소 주소와 비밀키가 준비되었는지 */
    bool IsAvailable() const { return !TableUrl.IsEmpty(); }

    /* 불러오기 요청. 콜백은 요청한 객체가 사라져도 안전하도록 CreateUObject / CreateWeakLambda로 만든다 */
    void LoadPlayerData(const FString& PlayerId, FROPOnPlayerDataLoaded OnLoaded);

    /* 저장 요청. 불러오기가 Loaded 또는 NewPlayer로 끝난 플레이어만 저장할 것 */
    void SavePlayerData(const FString& PlayerId, const FROPPlayerSaveData& SaveData, FROPOnPlayerDataSaved OnSaved);

    /* 접속 허락 전에 불러와 보관한다. 성공, 실패와 상관없이 끝나면 OnReady를 부른다 */
    void PrepareLogin(const FString& PlayerId, TFunction<void()> OnReady);

    /* PrepareLogin의 결과를 꺼낸다 (한 번 꺼내면 사라진다). 보관한 것이 없으면 Failed */
    EROPPlayerDataLoadResult TakePreparedLogin(const FString& PlayerId, FROPPlayerSaveData& OutSaveData);

private:
    struct FQueuedRequest
    {
        FString Verb;
        FString Url;

        /* 저장할 내용. 비어 있으면 불러오기 */
        FString Body;

        TFunction<void(const FHttpResponsePtr& /* Response */, bool /* bConnected */)> OnFinished;

        int32 RetryCount = 0;

        /* 다시 보낼 시각. 0이면 재시도를 기다리는 중이 아니다 */
        double RetryTime = 0.0;

        bool IsSave() const { return !Body.IsEmpty(); }
    };

    /* 남은 요청을 모두 보낼 때까지 잠시 기다린다 (서버 종료) */
    void FlushRequests();

    /* 환경 변수에서 주소와 비밀키를 읽는다 */
    void ReadConnectionSettings();

    /* 같은 플레이어의 요청은 앞 요청이 끝난 뒤에 보낸다 (저장 순서가 뒤바뀌거나, 저장 중에 옛 값을 불러오지 않게) */
    void EnqueueRequest(const FString& PlayerId, const TSharedRef<FQueuedRequest>& Request);

    /* 줄 맨 앞의 요청을 보낸다 (재시도할 때마다 HTTP 요청은 새로 만든다) */
    void SendFrontRequest(const FString& PlayerId);

    /* 맨 앞 요청의 응답이 옴. 다시 보낼 실패면 재시도를 예약하고, 아니면 줄에서 뺀다 */
    void HandleResponse(const FString& PlayerId, const FHttpResponsePtr& Response, bool bConnected);

    /* 맨 앞의 저장이 재시도를 기다리는 동안 뒤에 온 요청 처리. 새 저장이 있으면 그것으로 바꾸고, 불러오기는 실패로 끝낸다 */
    void ResolveWaitingRequests(const FString& PlayerId);

    /* 재시도할 때가 된 저장을 보낸다 */
    void RetryDueRequests();

    /* 응답 내용을 저장 데이터로 변환 */
    static EROPPlayerDataLoadResult ParseLoadResponse(const FHttpResponsePtr& Response, FROPPlayerSaveData& OutSaveData);

    /* 다시 보내면 될 수 있는 실패인지 (응답 없음, 저장소 오류). 거절(잘못된 키나 데이터)은 다시 보내도 같다 */
    static bool IsTemporaryFailure(const FHttpResponsePtr& Response, bool bConnected);

    /* 응답이 성공(2xx)인지. 아니면 이유를 로그로 남긴다 */
    static bool CheckResponse(const TCHAR* Action, const FString& PlayerId, const FHttpResponsePtr& Response, bool bConnected);
#pragma endregion

private:
    /* player_data 표의 주소. 비어 있으면 저장 기능 꺼짐 */
    FString TableUrl;

    /* 저장소 비밀키. 로그에 남기지 말 것 */
    FString SecretKey;

    /* 플레이어별 요청 줄. 맨 앞이 지금 보낸 요청 */
    TMap<FString, TArray<TSharedRef<FQueuedRequest>>> RequestQueues;

    /* 맵이 바뀌어도 재시도가 이어지도록 월드 타이머 대신 쓴다 */
    FTSTicker::FDelegateHandle RetryTickerHandle;

    /* 서버 종료 중. 재시도 간격을 줄인다 */
    bool bFlushing = false;

    /* 접속 허락을 받고 아직 들어오지 않은 플레이어의 불러오기 결과 */
    TMap<FString, TPair<EROPPlayerDataLoadResult, FROPPlayerSaveData>> PreparedLogins;
};

// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Subsystems/GameInstanceSubsystem.h>
#include "ROPItemSubsystem.generated.h"

class UROPItemData;

/* ItemData 로드 완료 콜백. 로드에 실패하면 ItemData는 nullptr */
DECLARE_DELEGATE_TwoParams(FROPOnItemDataLoaded, const FPrimaryAssetId& /* ItemId */, const UROPItemData* /* ItemData */);

/**
 * 아이템 정적 데이터(UROPItemData) 로드 창구
 *
 * 아이템 ID(FPrimaryAssetId)로 ItemData를 찾고, 필요할 때 로드한다.
 * 인벤토리, 장비, UI는 ItemData를 직접 로드하지 않고 이 서브시스템에 요청한다.
 *  - GetItemData       : 이미 로드된 것만 반환 (로드 전이면 nullptr)
 *  - RequestItemData   : 비동기 로드 후 콜백 (이미 로드돼 있으면 즉시 콜백)
 *  - LoadItemDataSync  : 동기 로드 (서버처럼 바로 값이 필요한 곳에서만 사용)
 *  - ReleaseAll        : 이 서브시스템이 로드한 것 전부 해제 (판 종료 시)
 *
 * GameInstance마다 하나씩 있으므로 서버와 각 클라이언트가 따로 가진다.
 * 각 머신의 로드 캐시일 뿐이며, 누가 무엇을 가졌는지 같은 게임 상태는 여기에 두지 않는다.
 */
UCLASS()
class RISEOFP_API UROPItemSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

#pragma region[Parent Functions Override]
public:
    virtual void Deinitialize() override;
#pragma endregion

#pragma region[Member Functions]
public:
    /* WorldContextObject가 속한 GameInstance의 서브시스템 반환 */
    static UROPItemSubsystem* Get(const UObject* WorldContextObject);

    /* 이미 로드된 ItemData 반환. 로드 전이거나 없는 ID면 nullptr */
    const UROPItemData* GetItemData(const FPrimaryAssetId& ItemId) const;

    /* ItemData 로드 여부 */
    bool IsItemDataLoaded(const FPrimaryAssetId& ItemId) const;

    /*
     * ItemData 비동기 로드 요청.
     * 이미 로드돼 있으면 이 함수 안에서 바로 콜백이 불린다.
     * 콜백은 요청한 객체가 사라져도 안전하도록 CreateUObject / CreateWeakLambda로 만든다.
     */
    void RequestItemData(const FPrimaryAssetId& ItemId, FROPOnItemDataLoaded OnLoaded);

    /* ItemData 동기 로드. 로드가 끝날 때까지 멈추므로 서버 쪽 초기화 같은 곳에서만 쓴다 */
    const UROPItemData* LoadItemDataSync(const FPrimaryAssetId& ItemId);

    /* 이 서브시스템이 로드한 ItemData 전부 해제. 대기 중인 콜백은 불리지 않는다 */
    void ReleaseAll();

private:
    /* 등록된 아이템 ID인지 확인 (Asset Manager가 스캔한 목록에 있는지) */
    bool IsRegisteredItemId(const FPrimaryAssetId& ItemId) const;

    /*
     * 이미 로드된 ItemData를 해제할 때까지 메모리에 남게 한다.
     * 클라이언트는 서버가 준 Ability의 SourceObject 등으로 네트워크가 먼저 로드할 수 있는데, 이때는 Asset Manager가 잡고 있지 않아 맵 이동 때 내려간다.
     */
    void KeepItemDataLoaded(const FPrimaryAssetId& ItemId) const;

    /* 비동기 로드 완료 처리 */
    void OnItemDataLoadCompleted(FPrimaryAssetId ItemId);
#pragma endregion

private:
    /* 이 서브시스템이 로드를 요청한 아이템 ID (해제할 때 사용) */
    TSet<FPrimaryAssetId> RequestedItemIds;

    /* 로드 중인 아이템별 대기 콜백 */
    TMap<FPrimaryAssetId, TArray<FROPOnItemDataLoaded>> PendingCallbacks;
};

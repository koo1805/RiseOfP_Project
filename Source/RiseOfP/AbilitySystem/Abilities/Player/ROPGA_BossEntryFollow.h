// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPGA_BossEntryBase.h"
#include "ROPGA_BossEntryFollow.generated.h"

class AROPGSInGame;

/**
 * 보스방 입장 : 막에 상호작용하지 않은 나머지 플레이어가 기다리다 안쪽에서 등장하는 Ability
 *
 * Event.Character.BossEntry.Follow로 발동한다 (공통 부분은 UROPGA_BossEntryBase). OptionalObject2 = 등장할 자리(막의 등장 지점 컴포넌트).
 *
 *  - 그 자리에서 무릎 꿇는 몽타주(KneelActionName)를 재생한다. 몽타주의 마지막 섹션이 스스로 반복된다 = 무릎 꿇고 대기
 *  - 복제되는 입장 단계(AROPGSInGame의 FROPBossEntry::Stage)를 본다. 통과하는 플레이어가 안쪽에 들어서면(WalkerInside)
 *    넘겨받은 등장 지점으로 옮기고 일어나는 몽타주(RiseActionName)를 재생한다.
 *    서버와 조작 중인 클라이언트가 같은 신호로 각자 옮긴다
 *  - 그 전에 입장이 취소되면(입장 내용이 사라짐) 제자리에서 일어난다
 *  - 일어나는 동작이 끝나면 서버가 Ability를 끝낸다
 */
UCLASS()
class RISEOFP_API UROPGA_BossEntryFollow : public UROPGA_BossEntryBase
{
    GENERATED_BODY()

public:
    UROPGA_BossEntryFollow();

#pragma region [Member Functions]
protected:
    virtual void StartEntry(const FGameplayEventData& EventData) override;
    virtual void CleanupEntry() override;

private:
    /* 입장 단계·내용이 바뀌었다 → 일어날 때인지 본다 */
    void HandleBossEntryChanged();

    /* 일어난다 (bMoveInside = 막 안쪽의 등장 지점으로 옮긴 뒤) */
    void Rise(bool bMoveInside);

    /* 등장 지점으로 옮긴다 (서버와 조작 중인 클라이언트 각자) */
    void MoveToAppearPoint();
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 무릎 꿇는 몽타주의 동작 이름 (캐릭터의 공용 몽타주 / 액션 그룹에서 찾는다). 마지막 섹션이 몽타주에서 스스로 반복돼야 한다 */
    UPROPERTY(EditDefaultsOnly, Category = "BossEntry")
    FName KneelActionName = TEXT("BossGate_Kneel");

    /* 일어나는 몽타주의 동작 이름. 이 몽타주가 끝나면 Ability가 끝난다 */
    UPROPERTY(EditDefaultsOnly, Category = "BossEntry")
    FName RiseActionName = TEXT("BossGate_Rise");

private:
    TWeakObjectPtr<AROPGSInGame> BoundGameState;
    FDelegateHandle BossEntryChangedHandle;

    /* 등장할 자리 (게임모드가 골라 이벤트에 실어 준다) */
    TWeakObjectPtr<const USceneComponent> AppearPoint;

    /* 진행 중인 입장을 한 번이라도 봤는지.
       클라이언트는 발동 통보가 입장 내용의 복제보다 먼저 올 수 있다 → 아직 못 본 것을 "취소됨"으로 읽지 않게 */
    bool bEntrySeen = false;

    /* 이미 일어나기 시작했는지 */
    bool bRisen = false;
#pragma endregion
};

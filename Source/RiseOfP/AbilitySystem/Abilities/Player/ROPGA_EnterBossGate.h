// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPGA_InteractBase.h"
#include "ROPGA_EnterBossGate.generated.h"

/**
 * 보스방 입구의 막에 상호작용했을 때의 Ability (막에 상호작용한 쪽)
 *
 * 막(AROPBossGate)이 돌려주는 Event.Interact.BossGate로 발동한다 (상호작용 입력 → 이벤트, Target = 막).
 * 대상·거리 검사는 부모(UROPGA_InteractBase)가 조작 중인 클라이언트와 서버에서 각각 한다.
 *
 * 이 Ability는 동작(몽타주·이동 정지) 없이 요청만 하고 바로 끝난다.
 * 통과 동작은 서버가 입장을 확정한 뒤에 따로 시작한다 (거절될 수 있는 요청에 동작을 붙이지 않는다).
 *
 * 서버 : 막에 알리기만 한다 (AROPBossGate::NotifyInteracted → OnInteracted). 입장시킬지는 그 이벤트를 받는 GameMode가 판단한다.
 */
UCLASS()
class RISEOFP_API UROPGA_EnterBossGate : public UROPGA_InteractBase
{
    GENERATED_BODY()

public:
    UROPGA_EnterBossGate();

protected:
    virtual void OnInteract(AActor* Target, const FGameplayEventData& EventData) override;
};

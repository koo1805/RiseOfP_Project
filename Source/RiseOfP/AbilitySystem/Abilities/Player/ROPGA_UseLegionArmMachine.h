// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPGA_InteractBase.h"
#include "ROPGA_UseLegionArmMachine.generated.h"

struct FInstancedStruct;

/* 리전 암 교체 요청 (Event.Ability.LegionArmMachine.Exchange) */
USTRUCT()
struct FROPLegionArmExchangePayload
{
    GENERATED_BODY()

    /* 장착할 리전 암의 인벤토리 항목 */
    UPROPERTY()
    FGuid EntryId;
};

/**
 * 리전 암 공작 기계 사용 Ability
 *
 * 공작 기계(AROPLegionArmMachine)가 돌려주는 Event.Interact.LegionArmMachine으로 발동한다.
 *  - 조작 중인 머신 : HUD에 메뉴를 띄워 달라고 요청한다 (AROPHUD::OpenListMenu, 내용은 기계의 이름·설명·항목)
 *  - 메뉴에서 교체를 고르면 교체 화면이 메뉴 위에 뜬다 (AROPHUD::OpenLegionArmExchange). 화면을 닫으면 메뉴로 돌아온다
 *  - 메뉴를 닫으면 Ability가 끝난다. 끝났다는 것은 Ability 종료로 서버에 전달된다 (원작에 사용 동작이 없어 몽타주가 없다)
 *  - 리전 암 교체는 이 Ability로만 요청한다 (RequestExchange). 서버에서 이 Ability가 실행 중일 때만 받으므로,
 *    기계를 사용하지 않는 플레이어의 요청은 받을 곳이 없다. 인벤토리의 일반 장착 요청은 리전 암 슬롯을 받지 않는다
 */
UCLASS()
class RISEOFP_API UROPGA_UseLegionArmMachine : public UROPGA_InteractBase
{
    GENERATED_BODY()

public:
    UROPGA_UseLegionArmMachine();

public:
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
    virtual void OnInteract(AActor* Target, const FGameplayEventData& EventData) override;

#pragma region [Menu]
private:
    /* HUD에 메뉴를 띄운다. 띄우지 못하면 false */
    bool OpenMenu();

    /* 이 Ability가 띄운 메뉴와 그 위의 교체 화면을 닫는다. 띄운 적이 없으면 아무것도 하지 않는다 */
    void CloseMenu();

    void HandleMenuCloseRequested();
    void HandleMenuEntrySelected(const FGameplayTag& ActionTag);

    /* 사용을 끝낸다 (조작 중인 머신) */
    void FinishUse();
#pragma endregion

#pragma region [Exchange]
private:
    /* 교체 화면을 메뉴 위에 띄운다. 닫으면 메뉴로 돌아온다 */
    void OpenExchangeScreen();
    void HandleExchangeCloseRequested();
    void HandleExchangeRequested(const FGuid& EntryId);

    /* 리전 암 교체를 요청한다 (조작 중인 머신). 서버면 바로 적용한다 */
    void RequestExchange(const FGuid& EntryId);

    /* 서버 : 클라이언트가 보낸 교체 요청을 받는다 */
    void HandleClientEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload);

    /* 서버 : 갖고 있는 리전 암이면 장착한다 */
    void ExchangeOnServer(const FGuid& EntryId);
#pragma endregion

private:
    /* 이 Ability가 HUD에 메뉴를 띄워 둔 상태인지 */
    bool bMenuOpen = false;
};

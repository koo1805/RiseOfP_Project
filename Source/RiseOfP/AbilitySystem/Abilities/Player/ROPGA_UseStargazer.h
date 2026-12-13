// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPGA_InteractBase.h"
#include <Data/Travel/ROPTravelStructs.h>
#include "ROPGA_UseStargazer.generated.h"

class UAbilityTask_PlayMontageAndWait;
struct FInstancedStruct;

/**
 * 별바라기 사용 Ability
 *
 * 별바라기(AROPStargazer)가 돌려주는 Event.Interact.Stargazer로 발동한다 (상호작용 입력 → 이벤트, Target = 별바라기).
 *  1. 손을 뻗는 사용 몽타주 재생 (액션 그룹 동작 UseActionName. 원작 MT_Interaction_Stargazer_Active : 뻗기 → Loop 섹션 반복)
 *  2. 조작 중인 머신 : 곧바로 HUD에 별바라기 메뉴를 띄워 달라고 요청한다 (AROPHUD::OpenListMenu, 내용은 별바라기의 이름·설명·항목)
 *     - HUD가 목록 메뉴 ViewModel을 채우고 입력 모드·커서·HUD 구역 숨김을 맡는다 (위젯은 ViewModel을 보고 스스로 나타난다)
 *     - 이 Ability는 언제 열고 닫을지와 고른 뒤의 처리만 정한다
 *     - 화면 암전과 그 뒤 메뉴가 나타나는 시점도 HUD가 맡는다 (OpenListMenu의 bWithBlackout)
 *     - 손을 뻗은 채 유지한다 (몽타주가 반복되고 Ability도 끝나지 않는다. 이동 정지)
 *  3. 메뉴에서 "다른 지역으로 이동한다"(UI.Menu.Stargazer.Travel)를 고르면 이동 화면을 띄운다 (AROPHUD::OpenTravelScreen, 지역은 별바라기의 TravelDestinations)
 *     - 이동 화면에서 닫기 → 메뉴로 돌아간다 (메뉴는 그대로 떠 있었다)
 *     - 지역을 고름 → 확인 팝업을 띄운다 (AROPHUD::OpenConfirmPopup, 문구는 별바라기의 TravelConfirmTitle / TravelConfirmMessage)
 *       취소 → 이동 화면으로 돌아간다,  확인 → 서버에 출발 준비를 요청하고(Event.Ability.Stargazer.Depart → AROPGMLobby::RequestDeparture) 모두 닫는다
 *  4. 메뉴의 닫기 요청 또는 그 밖의 항목 선택 → 메뉴를 닫고 FinishUse()
 *     - 클라이언트면 서버에 알린다 (Event.Ability.Stargazer.Close) → 서버도 같은 처리 (다른 클라이언트에는 서버 몽타주가 복제된다)
 *     - 손을 거두는 몽타주(EndActionName. 원작 MT_Interaction_Stargazer_Active_End) 재생 → 끝나면 종료
 *
 * 출발 취소 : 출발 준비 중에 시작한 플레이어가 별바라기를 다시 사용하면 Event.Interact.Stargazer.CancelDeparture로 발동한다
 *  → 메뉴·몽타주 없이 서버가 출발 준비를 취소하고(AROPGMLobby::CancelDeparture) 바로 끝난다.
 *
 * 메뉴는 조작 중인 머신에만 뜬다 (서버·다른 클라이언트는 몽타주만).
 * 별바라기에 메뉴 항목이 없거나 HUD가 메뉴를 띄우지 못하면 NoMenuAutoCloseTime 뒤에 스스로 FinishUse()를 부른다.
 */
UCLASS()
class RISEOFP_API UROPGA_UseStargazer : public UROPGA_InteractBase
{
    GENERATED_BODY()

public:
    UROPGA_UseStargazer();

public:
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

    /* 사용을 끝낸다 (조작 중인 머신에서 호출) */
    UFUNCTION(BlueprintCallable, Category = "Stargazer")
    void FinishUse();

protected:
    virtual void OnInteract(AActor* Target, const FGameplayEventData& EventData) override;

#pragma region [Menu]
private:
    /* HUD에 메뉴를 띄워 달라고 요청한다 (조작 중인 머신). 띄우지 못하면 메뉴가 없는 별바라기처럼 잠시 뒤 스스로 끝낸다 */
    void OpenMenu();

    /* 이 Ability가 띄운 메뉴를 닫는다. 띄운 적이 없으면 아무것도 하지 않는다 */
    void CloseMenu();

    void HandleMenuCloseRequested();
    void HandleMenuEntrySelected(const FGameplayTag& ActionTag);

    /* HUD에 이동 화면을 띄워 달라고 요청한다 (메뉴 위에 뜬다). 띄우지 못하면 메뉴에 그대로 남는다 */
    void OpenTravelScreen();

    /* 이 Ability가 띄운 이동 화면을 닫는다 (메뉴로 돌아간다). 띄운 적이 없으면 아무것도 하지 않는다 */
    void CloseTravelScreen();

    void HandleTravelCloseRequested();
    void HandleTravelDestinationSelected(const FROPTravelDestinationId& DestinationId);

    /* 이 Ability가 띄운 확인 팝업을 닫는다 (이동 화면으로 돌아간다). 띄운 적이 없으면 아무것도 하지 않는다 */
    void CloseConfirmPopup();

    void HandleTravelConfirmed();
    void HandleTravelConfirmCanceled();

    /* 고른 지역으로 이동을 확정한다 : 서버에 출발 준비를 요청하고 모두 닫는다 */
    void ConfirmTravel(const FROPTravelDestinationId& DestinationId);

    /* 메뉴가 없을 때 : NoMenuAutoCloseTime 뒤에 스스로 끝내도록 예약한다 */
    void ScheduleAutoClose();
#pragma endregion

#pragma region [Departure]
private:
    /* 서버 : 이 플레이어가 고른 지역으로 출발 준비를 시작한다 (호텔 로비가 아니면 아무것도 하지 않는다) */
    void RequestDepartureOnServer(const FROPTravelDestinationId& DestinationId);

    /* 서버 : 이 플레이어가 시작한 출발 준비를 취소한다 */
    void CancelDepartureOnServer();
#pragma endregion

#pragma region [Montage]
private:
    /* 손을 거두는 몽타주를 재생하고, 끝나면 Ability를 끝낸다 (한 번만) */
    void PlayEndMontage();

    /* 서버 : 클라이언트가 사용을 끝냈다고 알렸을 때 */
    void HandleClientEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload);

    UFUNCTION()
    void OnUseMontageFinished();

    UFUNCTION()
    void OnEndMontageFinished();

    UFUNCTION()
    void OnMontageInterrupted();
#pragma endregion

private:
    /* 손을 뻗는 몽타주의 액션 그룹 동작 이름 (공용 몽타주 맵의 키). 없으면 몽타주 없이 진행 */
    UPROPERTY(EditDefaultsOnly, Category = "Stargazer")
    FName UseActionName = TEXT("Stargazer");

    /* 손을 거두는 몽타주의 액션 그룹 동작 이름. 없으면 바로 종료 */
    UPROPERTY(EditDefaultsOnly, Category = "Stargazer")
    FName EndActionName = TEXT("StargazerEnd");

    /* 메뉴가 없을 때 (별바라기에 항목이 없거나 HUD가 띄우지 못함) : 이 시간(초) 뒤에 스스로 사용을 끝낸다. 0 이하면 FinishUse()를 부를 때까지 유지 */
    UPROPERTY(EditDefaultsOnly, Category = "Stargazer")
    float NoMenuAutoCloseTime = 2.f;

    UPROPERTY(Transient)
    TObjectPtr<UAbilityTask_PlayMontageAndWait> UseMontageTask;

    FTimerHandle AutoCloseTimerHandle;

    /* 이 Ability가 HUD에 메뉴를 띄워 둔 상태인지 */
    bool bMenuOpen = false;

    /* 이 Ability가 HUD에 이동 화면을 띄워 둔 상태인지 */
    bool bTravelScreenOpen = false;

    /* 이 Ability가 HUD에 확인 팝업을 띄워 둔 상태인지 */
    bool bConfirmPopupOpen = false;

    /* 확인 팝업을 띄워 둔 동안 : 고른 지역 */
    FROPTravelDestinationId PendingDestinationId;

    /* 사용을 끝내는 중인지 (손을 거두는 몽타주를 이미 시작했다) */
    bool bFinishing = false;
};

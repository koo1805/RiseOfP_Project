// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPGA_InteractBase.h"
#include "ROPGA_TalkToNPC.generated.h"

/**
 * NPC 대화 Ability (모든 NPC 공용)
 *
 * NPC(AROPNPCBase)가 돌려주는 Event.Interact.NPC로 발동한다.
 *  - 조작 중인 머신 : HUD에 메뉴를 띄워 달라고 요청한다 (내용은 NPC의 이름·설명·항목)
 *  - 동작은 NPC가 아니라 고른 항목의 태그로 정한다. MenuWindows에 있으면 창을 메뉴 위에 열고, 없으면 대화를 끝낸다
 *  - 메뉴를 닫으면 Ability가 끝나고, 종료는 서버에 전달된다
 */
UCLASS()
class RISEOFP_API UROPGA_TalkToNPC : public UROPGA_InteractBase
{
    GENERATED_BODY()

public:
    UROPGA_TalkToNPC();

public:
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
    virtual void OnInteract(AActor* Target, const FGameplayEventData& EventData) override;

#pragma region [Menu]
private:
    /* HUD에 메뉴를 띄운다. 띄우지 못하면 false */
    bool OpenMenu();

    /* 이 Ability가 띄운 메뉴와 그 위의 창을 닫는다. 띄운 적이 없으면 아무것도 하지 않는다 */
    void CloseMenu();

    void HandleMenuCloseRequested();
    void HandleMenuEntrySelected(const FGameplayTag& ActionTag);

    /* 창을 메뉴 위에 연다. 닫으면 메뉴로 돌아온다 (닫는 것은 HUD가 처리한다) */
    void OpenMenuWindow(FName WindowName);

    /* 대화를 끝낸다 (조작 중인 머신) */
    void FinishTalk();
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 메뉴 항목 → 열 창 이름 (BP_HUD WindowClasses의 이름). 예 : UI.Menu.NPC.Sophia.Upgrade → LevelUp */
    UPROPERTY(EditDefaultsOnly, Category = "NPC", meta = (Categories = "UI.Menu.NPC"))
    TMap<FGameplayTag, FName> MenuWindows;

private:
    /* 이 Ability가 HUD에 메뉴를 띄워 둔 상태인지 */
    bool bMenuOpen = false;
#pragma endregion
};
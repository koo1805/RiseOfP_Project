// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <FieldNotificationId.h>
#include <GameplayTagContainer.h>
#include "ROPGA_InteractBase.h"
#include "ROPGA_TalkToNPC.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UAnimInstance;
class UAnimMontage;
struct FInstancedStruct;
/* 메뉴 항목을 골랐을 때 플레이어가 하는 동작 (캐릭터 BP CommonMontages의 이름) */
USTRUCT(BlueprintType)
struct FROPNPCMenuAction
{
    GENERATED_BODY()

    /* 창이 뜨기 전의 동작. 첫 섹션이 끝나고 다음 섹션(반복 자세)으로 넘어갈 때 창이 뜬다 */
    UPROPERTY(EditDefaultsOnly, Category = "NPC")
    FName StartAction;

    /* 창을 닫은 뒤의 동작 */
    UPROPERTY(EditDefaultsOnly, Category = "NPC")
    FName EndAction;
};

/* 클라이언트 → 서버 : 어느 메뉴 항목의 동작인지 */
USTRUCT()
struct FROPNPCMenuActionPayload
{
    GENERATED_BODY()

    UPROPERTY()
    FGameplayTag MenuTag;
};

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

    /* 대화를 끝낸다 (조작 중인 머신). 마무리 동작을 재생하는 중이어도 끊고 바로 움직일 수 있게 한다 */
    void FinishTalk();

    /* 메뉴 배경의 어두운 막을 걷거나(true) 되돌린다(false) */
    void SetMenuDimHidden(bool bHidden);

    /* 메뉴 위의 창이 닫혀 메뉴로 돌아왔는지 본다 */
    void HandleMenuInputSuspendedChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
#pragma endregion
    
#pragma region [Interrupt]
private:
    /* 대화 중 피격·낙하 등 반응 상태가 되면 대화를 끊는다 (조작 중인 머신과 서버가 각자 감시) */
    void BindReactionTag();
    void UnbindReactionTag();
    void HandleReactionTagChanged(const FGameplayTag Tag, int32 NewCount);

    FDelegateHandle ReactionTagHandle;
#pragma endregion
    
#pragma region [Player Action]
private:
    /* 조작 중인 머신 : 메뉴를 숨기고 시작 동작을 재생한다. 끝나면 창을 연다 */
    void StartMenuAction(const FGameplayTag& MenuTag, FName WindowName);

    /* 조작 중인 머신 : 창을 닫은 뒤의 마무리 동작을 재생한다 */
    void EndMenuAction();

    /* 시작 동작이 끝나기를 기다리던 창을 연다 (한 번만) */
    void OpenPendingWindow();

    /* 지금 동작을 새 동작으로 바꾼다. 몽타주가 없으면 하던 동작을 멈추고 false */
    bool PlayAction(FName ActionName);

    /* 몽타주 태스크와 섹션 알림의 연결을 푼다 (몽타주는 멈추지 않는다) */
    void UnbindActionCallbacks();

    void ResetActionState();

    /* 서버 : 클라이언트가 동작을 시작 / 마무리한다고 알렸을 때 */
    void HandleClientEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload);

    UFUNCTION()
    void HandleActionSectionChanged(UAnimMontage* Montage, FName SectionName, bool bLooped);

    UFUNCTION()
    void HandleActionFinished();

    UFUNCTION()
    void HandleActionInterrupted();
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 메뉴 항목 → 열 창 이름 (BP_HUD WindowClasses의 이름). 예 : UI.Menu.NPC.Sophia.Upgrade → LevelUp */
    UPROPERTY(EditDefaultsOnly, Category = "NPC", meta = (Categories = "UI.Menu.NPC"))
    TMap<FGameplayTag, FName> MenuWindows;

    /* 메뉴 항목 → 창을 열기 전과 닫은 뒤의 플레이어 동작. 없는 항목은 동작 없이 창을 바로 연다 */
    UPROPERTY(EditDefaultsOnly, Category = "NPC", meta = (Categories = "UI.Menu.NPC"))
    TMap<FGameplayTag, FROPNPCMenuAction> MenuActions;

private:
    UPROPERTY(Transient)
    TObjectPtr<UAbilityTask_PlayMontageAndWait> ActionTask;

    /* 섹션 알림을 연결해 둔 AnimInstance */
    TWeakObjectPtr<UAnimInstance> ActionAnimInstance;

    /* 동작을 재생 중인 메뉴 항목 */
    FGameplayTag ActiveMenuTag;

    /* 시작 동작이 끝나면 열 창. None이면 기다리는 창이 없다 */
    FName PendingWindowName;

    /* 이 Ability가 HUD에 메뉴를 띄워 둔 상태인지 */
    bool bMenuOpen = false;

    /* 동작이 딸린 창이 떠 있는지 (닫히면 마무리 동작을 재생한다) */
    bool bActionWindowOpen = false;
#pragma endregion
};
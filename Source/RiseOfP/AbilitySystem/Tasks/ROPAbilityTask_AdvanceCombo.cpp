// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAbilityTask_AdvanceCombo.h"
#include <AbilitySystemComponent.h>
#include <GameplayPrediction.h>
#include <Abilities/GameplayAbilityTypes.h>
#include <Animation/AnimMontage.h>
#include <Engine/World.h>
#include <TimerManager.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Data/ActionGroup/ROPActionGroupData.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>

/* 임시 측정용 (2026-12-08). ROPComboNetDebug.h 참고 */
static TAutoConsoleVariable<int32> CVarROPComboNetDebug(
    TEXT("ROP.Debug.ComboNet"), 0,
    TEXT("1 = log combo montage / input window / advance request timing on server and client (temporary)"));

UROPAbilityTask_AdvanceCombo* UROPAbilityTask_AdvanceCombo::CreateAdvanceComboTask(UGameplayAbility* OwningAbility, const FName& StartAction)
{
    UROPAbilityTask_AdvanceCombo* Task = NewAbilityTask<UROPAbilityTask_AdvanceCombo>(OwningAbility);
    Task->CurrentAction = StartAction;

    return Task;
}

void UROPAbilityTask_AdvanceCombo::Activate()
{
    Super::Activate();

    /* 입력 구간 이벤트 수신. 태그 컨테이너 델리게이트는 하위 태그도 맞춰 주므로
       상위 태그(Event.InputWindow) 하나로 Open / Close를 모두 받는다.
       (GenericGameplayEventCallbacks는 보낸 태그와 정확히 같은 태그에 건 것만 호출한다) */
    if (UAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
    {
        InputWindowEventHandle = ASC->AddGameplayEventTagContainerDelegate(
            FGameplayTagContainer(ROPGameplayTags::Event_InputWindow),
            FGameplayEventTagMulticastDelegate::FDelegate::CreateUObject(this, &ThisClass::OnInputWindowEvent));
    }

    /* 서버의 원격 플레이어 어빌리티일 때만 클라이언트의 넘김 요청을 받는다 */
    UROPGameplayAbility* OwningAbility = Cast<UROPGameplayAbility>(Ability);
    const FGameplayAbilityActorInfo* ActorInfo = OwningAbility ? OwningAbility->GetCurrentActorInfo() : nullptr;
    if (ActorInfo && ActorInfo->IsNetAuthority() && !ActorInfo->IsLocallyControlled())
    {
        ClientEventHandle = OwningAbility->OnClientEventReceived.AddUObject(this, &ThisClass::OnClientEventReceived);

        /* 어빌리티가 서버에서 발동하기 전에 먼저 도착한 요청 처리 */
        OwningAbility->FlushPendingClientEvents();
    }
}

void UROPAbilityTask_AdvanceCombo::OnDestroy(bool bInOwnerFinished)
{
    ClearPendingRequest();

    if (UAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
    {
        ASC->RemoveGameplayEventTagContainerDelegate(FGameplayTagContainer(ROPGameplayTags::Event_InputWindow), InputWindowEventHandle);
    }

    if (UROPGameplayAbility* OwningAbility = Cast<UROPGameplayAbility>(Ability))
    {
        OwningAbility->OnClientEventReceived.Remove(ClientEventHandle);
    }

    InputWindowEventHandle.Reset();
    ClientEventHandle.Reset();
    OpenInputWindows.Reset();

    Super::OnDestroy(bInOwnerFinished);
}

#pragma region[Combo Advance]

bool UROPAbilityTask_AdvanceCombo::RequestAdvance(const FROPComboLink& Link)
{
    UROPGameplayAbility* OwningAbility = Cast<UROPGameplayAbility>(Ability);
    UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
    if (!OwningAbility || !ASC || !OwningAbility->IsActive())
    {
        return false;
    }

    /* 캐릭터를 직접 조종하는 머신에서만 요청할 수 있다 */
    const FGameplayAbilityActorInfo* ActorInfo = OwningAbility->GetCurrentActorInfo();
    if (!ActorInfo || !ActorInfo->IsLocallyControlled())
    {
        return false;
    }

    /* 넘겨받은 연결이 현재 동작의 연결표에 실제로 있는지 확인한다.
       (넘긴 뒤에는 현재 동작이 바뀌므로 필요한 값은 미리 복사해 둔다) */
    if (!FindLink(Link.InputTag, Link.ApplyWindowTag) || Link.NextAction.IsNone())
    {
        return false;
    }

    /* 어빌리티가 정한 조건 (스태미나 등). 통과하지 못하면 넘기지 않는다 */
    if (CanAdvance.IsBound() && !CanAdvance.Execute(Link))
    {
        return false;
    }

    const FGameplayTag InputTag = Link.InputTag;
    const FGameplayTag ApplyWindowTag = Link.ApplyWindowTag;
    const FName NextAction = Link.NextAction;
    const FName StartSection = Link.StartSection;

    /* 서버가 직접 조종하는 캐릭터(몬스터, 리슨 서버의 호스트)는 보낼 곳이 없으므로 바로 넘긴다 */
    if (ActorInfo->IsNetAuthority())
    {
        AdvanceTo(NextAction, StartSection);
        return true;
    }

    /* 조작 중인 클라이언트 : 예측 구간을 열고 그 안에서 전송과 넘김(다음 몽타주 재생 등)을 함께 한다.
       서버는 같은 키로 처리하므로 넘김에 딸린 예측 작업이 서버 결과와 짝지어진다. */
    FScopedPredictionWindow ScopedPrediction(ASC, true);

    FROPComboAdvancePayload AdvancePayload;
    AdvancePayload.InputTag = InputTag;
    AdvancePayload.ApplyWindowTag = ApplyWindowTag;
    AdvancePayload.AdvanceCount = AdvanceCount;

    ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("Client RequestAdvance %s -> %s count=%d window=%s"),
        *CurrentAction.ToString(), *NextAction.ToString(), AdvanceCount, *ApplyWindowTag.ToString());

    if (!OwningAbility->SendClientEventToServer(ROPGameplayTags::Event_Ability_Combo_Advance, FInstancedStruct::Make(AdvancePayload)))
    {
        return false;
    }

    AdvanceTo(NextAction, StartSection);
    return true;
}

const TArray<FROPComboLink>* UROPAbilityTask_AdvanceCombo::GetCurrentLinks() const
{
    const FROPComboData* ComboData = GetComboData();

    return ComboData ? ComboData->FindLinks(CurrentAction) : nullptr;
}

const FROPComboLink* UROPAbilityTask_AdvanceCombo::FindLink(const FGameplayTag& InputTag, const FGameplayTag& ApplyWindowTag) const
{
    const FROPComboData* ComboData = GetComboData();

    return ComboData ? ComboData->FindLink(CurrentAction, InputTag, ApplyWindowTag) : nullptr;
}

const FROPComboData* UROPAbilityTask_AdvanceCombo::GetComboData() const
{
    const UROPActionGroupComponent* ActionGroupComponent = GetActionGroupComponent();
    const UROPActionGroupData* ActionGroup = ActionGroupComponent ? ActionGroupComponent->GetCurrentActionGroup() : nullptr;

    return ActionGroup ? &ActionGroup->ComboData : nullptr;
}

void UROPAbilityTask_AdvanceCombo::AdvanceTo(FName NextAction, FName StartSection)
{
    CurrentAction = NextAction;
    CurrentStartSection = StartSection;
    ++AdvanceCount;

    /* 열린 구간은 이전 동작의 몽타주 것이다. 새 동작에서는 새 몽타주의 구간만 본다 */
    OpenInputWindows.Reset();

    if (ShouldBroadcastAbilityTaskDelegates())
    {
        OnAdvanced.Broadcast(NextAction);
    }
}

const UROPActionGroupComponent* UROPAbilityTask_AdvanceCombo::GetActionGroupComponent() const
{
    return UROPGameplayFunctionLibrary::GetActionGroupComponent(GetAvatarActor());
}

#pragma endregion

#pragma region[Input Window]

bool UROPAbilityTask_AdvanceCombo::IsInputWindowOpen(const FGameplayTag& WindowTag) const
{
    return WindowTag.IsValid() && OpenInputWindows.HasTagExact(WindowTag);
}

void UROPAbilityTask_AdvanceCombo::OnInputWindowEvent(FGameplayTag EventTag, const FGameplayEventData* Payload)
{
    if (!Payload)
    {
        return;
    }

    /* 현재 동작의 몽타주가 보낸 이벤트만 받는다.
       (다음 동작으로 넘어간 뒤 도착하는 이전 몽타주의 닫힘, 다른 어빌리티가 재생한 몽타주의 구간은 버린다) */
    const UAnimMontage* CurrentMontage = GetCurrentActionMontage();
    if (!CurrentMontage || Payload->OptionalObject.Get() != CurrentMontage)
    {
        return;
    }

    /* 어떤 구간인지는 InstigatorTags에 들어 있다 (UROPAnimNotifyState_InputWindow) */
    const FGameplayTag WindowTag = Payload->InstigatorTags.First();
    if (!WindowTag.IsValid())
    {
        return;
    }

    ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("Window %s %s (action=%s)"),
        EventTag == ROPGameplayTags::Event_InputWindow_Close ? TEXT("CLOSE") : TEXT("OPEN"), *WindowTag.ToString(), *CurrentAction.ToString());

    if (EventTag == ROPGameplayTags::Event_InputWindow_Close)
    {
        OpenInputWindows.RemoveTag(WindowTag);
        return;
    }

    if (EventTag != ROPGameplayTags::Event_InputWindow_Open)
    {
        return;
    }

    OpenInputWindows.AddTag(WindowTag);

    /* 서버 : 이 구간이 열리기를 기다리던 넘김 요청이 있으면 지금 넘긴다 */
    if (PendingRequest.IsSet() && PendingRequest->ApplyWindowTag == WindowTag)
    {
        ResolvePendingRequest();
        return;
    }

    if (ShouldBroadcastAbilityTaskDelegates())
    {
        OnInputWindowOpened.Broadcast(WindowTag);
    }
}

const UAnimMontage* UROPAbilityTask_AdvanceCombo::GetCurrentActionMontage() const
{
    const UROPActionGroupComponent* ActionGroupComponent = GetActionGroupComponent();

    return ActionGroupComponent ? ActionGroupComponent->GetMontage(CurrentAction) : nullptr;
}

#pragma endregion

#pragma region[Server Request]

void UROPAbilityTask_AdvanceCombo::OnClientEventReceived(const FGameplayTag& EventTag, const FInstancedStruct& Payload)
{
    if (EventTag != ROPGameplayTags::Event_Ability_Combo_Advance)
    {
        return;
    }

    /* 기대한 타입의 데이터가 아니다 */
    const FROPComboAdvancePayload* AdvancePayload = Payload.GetPtr<FROPComboAdvancePayload>();
    if (!AdvancePayload)
    {
        Reject(TEXT("invalid payload"));
        return;
    }

    ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("Server RecvAdvance action=%s clientCount=%d serverCount=%d window=%s open=%d pending=%d"),
        *CurrentAction.ToString(), AdvancePayload->AdvanceCount, AdvanceCount, *AdvancePayload->ApplyWindowTag.ToString(),
        IsInputWindowOpen(AdvancePayload->ApplyWindowTag) ? 1 : 0, PendingRequest.IsSet() ? 1 : 0);

    /* 앞 요청이 아직 구간을 기다리는 중인데 또 왔다 */
    if (PendingRequest.IsSet())
    {
        Reject(TEXT("request while another one is pending"));
        return;
    }

    /* 1. 클라이언트와 서버가 서로 다른 단계에 있다 */
    if (AdvancePayload->AdvanceCount != AdvanceCount)
    {
        Reject(TEXT("advance count mismatch"));
        return;
    }

    /* 2. 다음 동작은 클라이언트가 보낸 값이 아니라 서버가 아는 현재 동작의 연결표에서 스스로 구한다.
          클라이언트가 보낸 (입력, 구간) 조합이 서버의 연결표에 없으면 거부한다.
          적용 구간을 지정하지 않은 연결은 넘어갈 수 없다 (데이터 오류로 본다) */
    const FROPComboLink* Link = FindLink(AdvancePayload->InputTag, AdvancePayload->ApplyWindowTag);
    if (!Link || Link->NextAction.IsNone() || !Link->ApplyWindowTag.IsValid())
    {
        Reject(TEXT("no valid link"));
        return;
    }

    /* 어빌리티가 정한 조건 (스태미나 등) */
    if (CanAdvance.IsBound() && !CanAdvance.Execute(*Link))
    {
        Reject(TEXT("advance condition failed"));
        return;
    }

    /* 3. 서버에서도 그 연결의 적용 구간이 열려 있으면 바로 넘긴다 */
    if (IsInputWindowOpen(Link->ApplyWindowTag))
    {
        AdvanceTo(Link->NextAction, Link->StartSection);
        return;
    }

    /* 아직 열리지 않았다. 조금 먼저 도착한 요청일 수 있으므로 보관하고 잠시 기다린다.
       지금은 클라이언트가 보낸 예측 키로 예측 구간이 열려 있으므로 그 키도 함께 보관한다 */
    UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
    UWorld* World = GetWorld();
    if (!ASC || !World)
    {
        Reject(TEXT("outside apply window"));
        return;
    }

    PendingRequest = FPendingRequest{ AdvancePayload->InputTag, Link->ApplyWindowTag, ASC->ScopedPredictionKey };
    World->GetTimerManager().SetTimer(PendingRequestTimer, this, &ThisClass::OnPendingRequestTimeout, ServerWindowWaitTime, false);
}

void UROPAbilityTask_AdvanceCombo::ResolvePendingRequest()
{
    if (!PendingRequest.IsSet())
    {
        return;
    }

    const FPendingRequest Request = PendingRequest.GetValue();
    ClearPendingRequest();

    ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("Server ResolvePending (window opened after wait) action=%s"), *CurrentAction.ToString());

    /* 기다리는 동안 현재 동작은 바뀌지 않았으므로 요청을 받았을 때와 같은 연결이 나온다 */
    const FROPComboLink* Link = FindLink(Request.InputTag, Request.ApplyWindowTag);
    if (!Link || Link->NextAction.IsNone())
    {
        Reject(TEXT("no valid link"));
        return;
    }

    /* 어빌리티가 정한 조건 (스태미나 등) */
    if (CanAdvance.IsBound() && !CanAdvance.Execute(*Link))
    {
        Reject(TEXT("advance condition failed"));
        return;
    }

    /* 요청을 받았을 때와 같은 예측 키로 처리한다 */
    FScopedPredictionWindow ScopedPrediction(AbilitySystemComponent.Get(), Request.PredictionKey);
    AdvanceTo(Link->NextAction, Link->StartSection);
}

void UROPAbilityTask_AdvanceCombo::OnPendingRequestTimeout()
{
    if (!PendingRequest.IsSet())
    {
        return;
    }

    ClearPendingRequest();
    Reject(TEXT("outside apply window"));
}

void UROPAbilityTask_AdvanceCombo::ClearPendingRequest()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(PendingRequestTimer);
    }

    PendingRequest.Reset();
}

void UROPAbilityTask_AdvanceCombo::Reject(const TCHAR* Reason)
{
    UE_LOG(LogROPAbility, Warning, TEXT("Combo advance rejected : %s (Action : %s, Count : %d)"), Reason, *CurrentAction.ToString(), AdvanceCount);
    ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("Server Reject reason=%s"), Reason);

    if (ShouldBroadcastAbilityTaskDelegates())
    {
        OnRejected.Broadcast();
    }
}

#pragma endregion

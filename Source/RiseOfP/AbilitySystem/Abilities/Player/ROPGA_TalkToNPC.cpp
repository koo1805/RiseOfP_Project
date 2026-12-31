// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_TalkToNPC.h"
#include <Character/NPC/ROPNPCBase.h>
#include <Player/HUD/ROPHUD.h>
#include <UI/ViewModel/ROPViewModelListMenu.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Animation/AnimInstance.h>
#include <Animation/AnimMontage.h>
#include <UI/ViewModel/ROPViewModelScreenFade.h>
#include <StructUtils/InstancedStruct.h>


UROPGA_TalkToNPC::UROPGA_TalkToNPC()
{
    /* NPC가 돌려주는 상호작용 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Interact_NPC;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Interact_NPC));
}

void UROPGA_TalkToNPC::OnInteract(AActor* Target, const FGameplayEventData& EventData)
{
    bMenuOpen = false;
    ActionTask = nullptr;
    ResetActionState();

    UE_LOG(LogROPAbility, Log, TEXT("[%s] NPC talk : Player[%s] NPC[%s]"),
        HasAuthority(&CurrentActivationInfo) ? TEXT("SERVER") : TEXT("CLIENT"), *GetNameSafe(GetAvatarActorFromActorInfo()), *GetNameSafe(Target));

    BindReactionTag();

    /* 서버(원격 플레이어) : 클라이언트가 알리는 동작을 같이 재생하고, 클라이언트가 끝낼 때까지 실행 중인 채로 둔다 */
    if (HasAuthority(&CurrentActivationInfo) && !IsLocallyControlled())
    {
        OnClientEventReceived.AddUObject(this, &ThisClass::HandleClientEvent);
        FlushPendingClientEvents();
        return;
    }

    /* 메뉴는 말을 건 사람 화면에만 뜬다 */
    if (IsLocallyControlled() && !OpenMenu())
    {
        FinishTalk();
    }
}

void UROPGA_TalkToNPC::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        UnbindReactionTag();

        /* 연결만 푼다. 재생 중인 몽타주는 Super에서 태스크가 정리되며 멈춘다 */
        UnbindActionCallbacks();
        ActionTask = nullptr;

        /* 취소(끊김)로 끝나도 메뉴와 창이 남지 않게 한다 */
        CloseMenu();
        ResetActionState();

        UE_LOG(LogROPAbility, Log, TEXT("[%s] NPC talk end : Player[%s] Cancelled[%d]"),
            HasAuthority(&ActivationInfo) ? TEXT("SERVER") : TEXT("CLIENT"), *GetNameSafe(GetAvatarActorFromActorInfo()), bWasCancelled);
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

#pragma region [Menu]
bool UROPGA_TalkToNPC::OpenMenu()
{
    const AROPNPCBase* NPC = Cast<AROPNPCBase>(GetInteractTarget());
    AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo());
    if (!NPC || !HUD)
    {
        return false;
    }

    /* 항목이 없거나 메뉴를 보여 줄 위젯이 없으면 HUD가 false를 돌려준다 */
    const bool bWithBlackout = true;
    if (!HUD->OpenListMenu(NPC->GetInteractionDisplayName(), NPC->GetMenuDescription(), NPC->GetMenuEntries(), bWithBlackout))
    {
        UE_LOG(LogROPAbility, Warning, TEXT("NPC menu could not open : NPC[%s] Entries[%d]"), *GetNameSafe(NPC), NPC->GetMenuEntries().Num());
        return false;
    }

    bMenuOpen = true;

    /* 띄울 때 이전 연결이 비워지므로 띄운 뒤에 연결한다 (닫을 때도 비워진다) */
    if (UROPViewModelListMenu* MenuViewModel = HUD->GetListMenuViewModel())
    {
        MenuViewModel->OnCloseRequested.AddUObject(this, &ThisClass::HandleMenuCloseRequested);
        MenuViewModel->OnEntrySelected.AddUObject(this, &ThisClass::HandleMenuEntrySelected);

        /* 메뉴 위의 창이 닫히면 HUD가 메뉴의 입력 멈춤을 푼다 (이 연결은 CloseMenu에서 직접 푼다) */
        MenuViewModel->AddFieldValueChangedDelegate(UROPViewModelListMenu::FFieldNotificationClassDescriptor::bInputSuspended,
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleMenuInputSuspendedChanged));
    }

    return true;
}

void UROPGA_TalkToNPC::CloseMenu()
{
    if (!bMenuOpen)
    {
        return;
    }

    bMenuOpen = false;
    bActionWindowOpen = false;
    PendingWindowName = NAME_None;
    
    /* 동작 중에 끊겨도 막을 걷은 상태가 다음 메뉴까지 남지 않게 한다 */
    SetMenuDimHidden(false);

    if (AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo()))
    {
        /* 닫으면서 풀리는 입력 멈춤을 창이 닫힌 것으로 받지 않게 먼저 연결을 푼다 */
        if (UROPViewModelListMenu* MenuViewModel = HUD->GetListMenuViewModel())
        {
            MenuViewModel->RemoveAllFieldValueChangedDelegates(this);
        }

        /* 메뉴 위에 떠 있는 창도 HUD가 함께 닫는다 */
        HUD->CloseListMenu();
    }
}

void UROPGA_TalkToNPC::HandleMenuCloseRequested()
{
    FinishTalk();
}

void UROPGA_TalkToNPC::HandleMenuEntrySelected(const FGameplayTag& ActionTag)
{
    UE_LOG(LogROPAbility, Log, TEXT("NPC menu : %s"), *ActionTag.ToString());

    if (const FName* WindowName = MenuWindows.Find(ActionTag))
    {
        /* 동작이 딸린 항목은 동작을 보여 준 뒤에 창을 연다 */
        if (MenuActions.Contains(ActionTag))
        {
            StartMenuAction(ActionTag, *WindowName);
        }
        else
        {
            OpenMenuWindow(*WindowName);
        }
        return;
    }

    /* 나간다가 아닌데 표에 없으면 설정이 빠진 것이다 */
    if (ActionTag != ROPGameplayTags::UI_Menu_NPC_Leave)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("No window for NPC menu entry %s (MenuWindows)"), *ActionTag.ToString());
    }

    FinishTalk();
}

void UROPGA_TalkToNPC::OpenMenuWindow(FName WindowName)
{
    AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo());
    if (!bMenuOpen || !HUD)
    {
        return;
    }

    /* 열지 못하면 HUD가 경고를 남기고, 메뉴는 그대로 떠 있다 */
    HUD->OpenWindow(WindowName);
}

void UROPGA_TalkToNPC::FinishTalk()
{
    if (!IsActive())
    {
        return;
    }

    /* 마무리 동작을 재생하는 중이면 Ability가 끝나며 함께 멈춘다 */
    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UROPGA_TalkToNPC::SetMenuDimHidden(bool bHidden)
{
    const AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo());
    if (UROPViewModelScreenFade* FadeViewModel = HUD ? HUD->GetScreenFadeViewModel() : nullptr)
    {
        FadeViewModel->SetMenuDimHidden(bHidden);
    }
}

void UROPGA_TalkToNPC::HandleMenuInputSuspendedChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    const UROPViewModelListMenu* MenuViewModel = Cast<UROPViewModelListMenu>(Object);
    if (!MenuViewModel || MenuViewModel->GetInputSuspended() || !bActionWindowOpen)
    {
        return;
    }

    /* 창이 닫혀 메뉴로 돌아왔다 */
    bActionWindowOpen = false;
    EndMenuAction();
}
#pragma endregion

#pragma region [Interrupt]
void UROPGA_TalkToNPC::BindReactionTag()
{
    UnbindReactionTag();

    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        /* 부모 태그라서 State.Reaction.* 중 무엇이 붙어도 불린다 */
        ReactionTagHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Reaction, EGameplayTagEventType::NewOrRemoved)
            .AddUObject(this, &ThisClass::HandleReactionTagChanged);
    }
}

void UROPGA_TalkToNPC::UnbindReactionTag()
{
    if (!ReactionTagHandle.IsValid())
    {
        return;
    }

    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Reaction, EGameplayTagEventType::NewOrRemoved).Remove(ReactionTagHandle);
    }
    ReactionTagHandle.Reset();
}

void UROPGA_TalkToNPC::HandleReactionTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    if (NewCount > 0 && IsActive())
    {
        CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
    }
}
#pragma endregion

#pragma region [Player Action]
void UROPGA_TalkToNPC::StartMenuAction(const FGameplayTag& MenuTag, FName WindowName)
{
    const FROPNPCMenuAction* Action = MenuActions.Find(MenuTag);
    AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo());
    UROPViewModelListMenu* MenuViewModel = HUD ? HUD->GetListMenuViewModel() : nullptr;
    if (!IsActive() || !bMenuOpen || !Action || !MenuViewModel)
    {
        return;
    }

    ActiveMenuTag = MenuTag;
    PendingWindowName = WindowName;

    /* 동작이 보이도록 메뉴를 숨긴다 (닫지는 않는다). 창이 닫히면 HUD가 다시 풀어 준다 */
    MenuViewModel->SetInputSuspended(true);
    
    /* 동작은 밝은 화면에서 보여 준다. 창을 열 때 되돌린다 */
    SetMenuDimHidden(true);

    if (!HasAuthority(&CurrentActivationInfo))
    {
        FROPNPCMenuActionPayload Payload;
        Payload.MenuTag = MenuTag;
        SendClientEventToServer(ROPGameplayTags::Event_Ability_NPC_StartAction, FInstancedStruct::Make(Payload));
    }

    if (!PlayAction(Action->StartAction))
    {
        UE_LOG(LogROPAbility, Warning, TEXT("No montage for NPC menu action [%s] (CommonMontages)"), *Action->StartAction.ToString());
        OpenPendingWindow();
        return;
    }

    /* 재생에 실패해 창을 이미 열었으면 기다릴 것이 없다 */
    if (PendingWindowName.IsNone())
    {
        return;
    }

    /* 시작 동작은 반복 섹션이 이어져 스스로 끝나지 않으므로, 섹션이 넘어가는 순간을 끝으로 본다 */
    if (UAnimInstance* AnimInstance = CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr)
    {
        AnimInstance->OnMontageSectionChanged.AddUniqueDynamic(this, &ThisClass::HandleActionSectionChanged);
        ActionAnimInstance = AnimInstance;
    }
}

void UROPGA_TalkToNPC::EndMenuAction()
{
    const FROPNPCMenuAction* Action = MenuActions.Find(ActiveMenuTag);
    if (!IsActive() || !Action)
    {
        return;
    }

    if (!HasAuthority(&CurrentActivationInfo))
    {
        FROPNPCMenuActionPayload Payload;
        Payload.MenuTag = ActiveMenuTag;
        SendClientEventToServer(ROPGameplayTags::Event_Ability_NPC_EndAction, FInstancedStruct::Make(Payload));
    }

    /* 몽타주가 없으면 반복 자세를 멈추고 기본 자세로 돌아간다 */
    PlayAction(Action->EndAction);
}

void UROPGA_TalkToNPC::OpenPendingWindow()
{
    if (PendingWindowName.IsNone())
    {
        return;
    }

    const FName WindowName = PendingWindowName;
    PendingWindowName = NAME_None;

    AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo());
    if (!bMenuOpen || !HUD)
    {
        return;
    }

    /* 창을 열기 전에 되돌린다. 캐릭터 방을 쓰는 창이면 HUD가 창을 열면서 다시 걷으므로 순서를 바꾸지 않는다 */
    SetMenuDimHidden(false);
    
    bActionWindowOpen = true;
    if (!HUD->OpenWindow(WindowName))
    {
        /* 열지 못하면 숨겨 둔 메뉴를 되돌린다 → 창이 닫혔을 때와 같이 마무리 동작으로 이어진다 */
        if (UROPViewModelListMenu* MenuViewModel = HUD->GetListMenuViewModel())
        {
            MenuViewModel->SetInputSuspended(false);
        }
    }
}

bool UROPGA_TalkToNPC::PlayAction(FName ActionName)
{
    /* 이전 동작이 새 동작에 밀려 끊기는 것을 중단으로 받지 않게 먼저 연결을 푼다 */
    UnbindActionCallbacks();
    if (ActionTask)
    {
        ActionTask->EndTask();
        ActionTask = nullptr;
    }

    UAnimMontage* Montage = ActionName.IsNone() ? nullptr : FindActionMontage(ActionName);
    if (!Montage)
    {
        /* 이어질 동작이 없으면 반복 자세로 남지 않게 멈춘다 */
        MontageStop();
        return false;
    }

    ActionTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage);
    ActionTask->OnBlendOut.AddDynamic(this, &ThisClass::HandleActionFinished);
    ActionTask->OnCompleted.AddDynamic(this, &ThisClass::HandleActionFinished);
    ActionTask->OnInterrupted.AddDynamic(this, &ThisClass::HandleActionInterrupted);
    /* 재생하지 못했을 때 : 대화가 멈추지 않게 끝난 것으로 본다 */
    ActionTask->OnCancelled.AddDynamic(this, &ThisClass::HandleActionFinished);
    ActionTask->ReadyForActivation();
    
    /* 다른 클라이언트가 볼 몽타주 정보는 ASC의 소유 액터(PlayerState)로 복제된다. 다음 복제 시각을 기다리지 않고 바로 보낸다 */
    if (HasAuthority(&CurrentActivationInfo))
    {
        if (AActor* OwnerActor = GetOwningActorFromActorInfo())
        {
            OwnerActor->ForceNetUpdate();
        }
    }
    
    return true;
}

void UROPGA_TalkToNPC::UnbindActionCallbacks()
{
    if (UAnimInstance* AnimInstance = ActionAnimInstance.Get())
    {
        AnimInstance->OnMontageSectionChanged.RemoveDynamic(this, &ThisClass::HandleActionSectionChanged);
    }
    ActionAnimInstance.Reset();

    if (ActionTask)
    {
        ActionTask->OnBlendOut.RemoveAll(this);
        ActionTask->OnCompleted.RemoveAll(this);
        ActionTask->OnInterrupted.RemoveAll(this);
        ActionTask->OnCancelled.RemoveAll(this);
    }
}

void UROPGA_TalkToNPC::ResetActionState()
{
    ActiveMenuTag = FGameplayTag();
    PendingWindowName = NAME_None;
    bActionWindowOpen = false;
}

void UROPGA_TalkToNPC::HandleClientEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload)
{
    const FROPNPCMenuActionPayload* ActionPayload = Payload.GetPtr<FROPNPCMenuActionPayload>();
    const FROPNPCMenuAction* Action = ActionPayload ? MenuActions.Find(ActionPayload->MenuTag) : nullptr;
    if (!IsActive() || !Action)
    {
        return;
    }

    /* 서버가 재생한 몽타주가 다른 클라이언트에 복제된다 */
    if (EventTag == ROPGameplayTags::Event_Ability_NPC_StartAction)
    {
        PlayAction(Action->StartAction);
    }
    else if (EventTag == ROPGameplayTags::Event_Ability_NPC_EndAction)
    {
        PlayAction(Action->EndAction);
    }
}

void UROPGA_TalkToNPC::HandleActionSectionChanged(UAnimMontage* Montage, FName SectionName, bool bLooped)
{
    if (!Montage || !IsActive() || Montage != GetCurrentMontage())
    {
        return;
    }

    /* 첫 섹션(시작 동작)이 끝나고 다음 섹션으로 넘어갔다 */
    if (Montage->GetSectionIndex(SectionName) > 0)
    {
        OpenPendingWindow();
    }
}

void UROPGA_TalkToNPC::HandleActionFinished()
{
    /* 서버(원격 플레이어)는 스스로 끝내지 않고 클라이언트의 종료를 기다린다 */
    if (!IsActive() || !IsLocallyControlled())
    {
        return;
    }

    /* 반복 섹션이 없는 시작 몽타주는 여기로 온다 */
    OpenPendingWindow();
}

void UROPGA_TalkToNPC::HandleActionInterrupted()
{
    /* 다른 몽타주에 밀려 끊겼다 */
    if (IsActive())
    {
        CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
    }
}
#pragma endregion
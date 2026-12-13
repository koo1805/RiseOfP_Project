// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_UseStargazer.h"
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <StructUtils/InstancedStruct.h>
#include <TimerManager.h>
#include <Engine/World.h>
#include <LevelObject/Stargazer/ROPStargazer.h>
#include <Player/HUD/ROPHUD.h>
#include <UI/ViewModel/ROPViewModelListMenu.h>
#include <UI/ViewModel/ROPViewModelTravel.h>
#include <UI/ViewModel/ROPViewModelConfirmPopup.h>
#include <Data/Travel/ROPTravelDestinationData.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Game/Mode/Lobby/ROPGMLobby.h>

UROPGA_UseStargazer::UROPGA_UseStargazer()
{
    /* 별바라기가 돌려주는 상호작용 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Interact_Stargazer;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Interact_Stargazer));
}

void UROPGA_UseStargazer::OnInteract(AActor* Target, const FGameplayEventData& EventData)
{
    bFinishing = false;
    bMenuOpen = false;
    bTravelScreenOpen = false;
    bConfirmPopupOpen = false;
    UseMontageTask = nullptr;

    /* 출발 취소 : 출발을 시작한 플레이어가 별바라기를 다시 사용했다 → 메뉴·몽타주 없이 서버가 취소하고 바로 끝난다
       (클라이언트와 서버가 각자 끝낸다. 누가 취소할 수 있는지는 서버가 다시 확인한다) */
    if (EventData.EventTag == ROPGameplayTags::Event_Interact_Stargazer_CancelDeparture)
    {
        if (HasAuthority(&CurrentActivationInfo))
        {
            CancelDepartureOnServer();
        }

        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, false);
        return;
    }

    const bool bLocallyControlled = IsLocallyControlled();

    /* 서버(원격 플레이어) : 클라이언트가 사용을 끝냈다는 알림을 받는다 */
    if (HasAuthority(&CurrentActivationInfo) && !bLocallyControlled)
    {
        OnClientEventReceived.AddUObject(this, &ThisClass::HandleClientEvent);
        FlushPendingClientEvents();

        /* 알림이 먼저 와 있었으면 이미 끝내는 중이다 */
        if (bFinishing || !IsActive())
        {
            return;
        }
    }

    /* 손을 뻗는 몽타주 (Loop 섹션이 반복되므로 스스로 끝나지 않는다) */
    if (UAnimMontage* UseMontage = FindActionMontage(UseActionName))
    {
        UseMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, UseMontage);
        if (UseMontageTask)
        {
            UseMontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnUseMontageFinished);
            UseMontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnUseMontageFinished);
            UseMontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageInterrupted);
            UseMontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageInterrupted);
            UseMontageTask->ReadyForActivation();
        }
    }

    if (!bLocallyControlled || !IsActive())
    {
        return;
    }

    /* 여기부터 조작 중인 머신 : 메뉴는 사용한 사람 화면에만 뜬다 */
    AROPStargazer* Stargazer = Cast<AROPStargazer>(Target);
    if (Stargazer)
    {
        Stargazer->NotifyUsedLocally(GetAvatarActorFromActorInfo());
    }

    const bool bHasMenu = Stargazer && Stargazer->GetMenuEntries().Num() > 0;
    if (!bHasMenu)
    {
        ScheduleAutoClose();
        return;
    }

    /* 곧바로 HUD에 요청한다. 원작은 상호작용하는 순간 HUD가 사라지고 화면이 어두워졌다가 메뉴가 나타난다
       → 암전과 메뉴가 나타나는 시점은 HUD가 맡는다 (AROPHUD::OpenListMenu의 bWithBlackout) */
    OpenMenu();
}

void UROPGA_UseStargazer::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        if (const UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(AutoCloseTimerHandle);
        }

        /* 취소(끊김)로 끝나도 메뉴가 남지 않게 한다 */
        CloseMenu();

        UseMontageTask = nullptr;
        bFinishing = false;
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_UseStargazer::FinishUse()
{
    if (!IsActive() || bFinishing || !IsLocallyControlled())
    {
        return;
    }

    /* 클라이언트 : 서버도 손을 거두게 알린다 (서버가 조작 중인 머신이면 보낼 필요가 없다) */
    if (!HasAuthority(&CurrentActivationInfo))
    {
        SendClientEventToServer(ROPGameplayTags::Event_Ability_Stargazer_Close);
    }

    PlayEndMontage();
}

#pragma region [Menu]

void UROPGA_UseStargazer::OpenMenu()
{
    if (!IsActive() || bFinishing || bMenuOpen)
    {
        return;
    }

    const AROPStargazer* Stargazer = Cast<AROPStargazer>(GetInteractTarget());
    AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo());

    /* 대상이나 HUD가 없으면 띄울 수 없다 → 손을 뻗은 채 갇히지 않게 잠시 뒤 끝낸다 */
    if (!Stargazer || !HUD)
    {
        ScheduleAutoClose();
        return;
    }

    const FText MenuName = Stargazer->GetInteractionDisplayName();
    const FText& MenuDescription = Stargazer->GetMenuDescription();
    const TArray<FROPUIMenuEntry>& MenuEntries = Stargazer->GetMenuEntries();

    /* 원작처럼 화면 암전 뒤에 메뉴가 나타나게 연다. HUD에 메뉴를 보여 줄 위젯이 없으면 실패한다 */
    const bool bWithBlackout = true;
    if (!HUD->OpenListMenu(MenuName, MenuDescription, MenuEntries, bWithBlackout))
    {
        ScheduleAutoClose();
        return;
    }

    bMenuOpen = true;

    /* 고르기·닫기 요청은 목록 메뉴 ViewModel이 알린다 (띄울 때 이전 연결이 비워지므로 띄운 뒤에 연결한다. 닫을 때도 비워진다) */
    if (UROPViewModelListMenu* MenuViewModel = HUD->GetListMenuViewModel())
    {
        MenuViewModel->OnCloseRequested.AddUObject(this, &ThisClass::HandleMenuCloseRequested);
        MenuViewModel->OnEntrySelected.AddUObject(this, &ThisClass::HandleMenuEntrySelected);
    }
}

void UROPGA_UseStargazer::CloseMenu()
{
    if (!bMenuOpen)
    {
        return;
    }

    /* 메뉴 위에 이동 화면이 떠 있으면 함께 닫는다 */
    CloseTravelScreen();

    bMenuOpen = false;

    /* 닫으면서 ViewModel에 걸어 둔 이 Ability의 연결도 함께 비워진다 */
    if (AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo()))
    {
        HUD->CloseListMenu();
    }
}

void UROPGA_UseStargazer::HandleMenuCloseRequested()
{
    CloseMenu();
    FinishUse();
}

void UROPGA_UseStargazer::HandleMenuEntrySelected(const FGameplayTag& ActionTag)
{
    if (AROPStargazer* Stargazer = Cast<AROPStargazer>(GetInteractTarget()))
    {
        Stargazer->NotifyMenuEntryChosenLocally(GetAvatarActorFromActorInfo(), ActionTag);
    }

    /* 다른 지역으로 이동한다 → 메뉴는 둔 채 이동 화면을 띄운다 */
    if (ActionTag == ROPGameplayTags::UI_Menu_Stargazer_Travel)
    {
        OpenTravelScreen();
        return;
    }

    /* 화면이 따로 없는 항목은 고르면 메뉴를 닫는다 */
    CloseMenu();
    FinishUse();
}

void UROPGA_UseStargazer::OpenTravelScreen()
{
    if (!IsActive() || bFinishing || bTravelScreenOpen)
    {
        return;
    }

    const AROPStargazer* Stargazer = Cast<AROPStargazer>(GetInteractTarget());
    AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo());
    if (!Stargazer || !HUD)
    {
        return;
    }

    /* 지역 목록 에셋이 없거나 비었거나, HUD에 이동 화면 위젯이 없으면 실패한다 → 메뉴에 그대로 남는다 */
    const UROPTravelDestinationData* DestinationData = Stargazer->GetTravelDestinations();
    if (!DestinationData || !HUD->OpenTravelScreen(DestinationData->Chapters))
    {
        UE_LOG(LogROPGame, Warning, TEXT("Stargazer[%s] : travel screen could not be opened (no destinations or no view)."), *GetNameSafe(Stargazer));
        return;
    }

    bTravelScreenOpen = true;

    if (UROPViewModelTravel* TravelViewModel = HUD->GetTravelViewModel())
    {
        TravelViewModel->OnCloseRequested.AddUObject(this, &ThisClass::HandleTravelCloseRequested);
        TravelViewModel->OnDestinationSelected.AddUObject(this, &ThisClass::HandleTravelDestinationSelected);
    }
}

void UROPGA_UseStargazer::CloseTravelScreen()
{
    if (!bTravelScreenOpen)
    {
        return;
    }

    /* 이동 화면 위에 띄운 확인 팝업부터 닫는다 */
    CloseConfirmPopup();

    bTravelScreenOpen = false;

    /* 닫으면서 ViewModel에 걸어 둔 이 Ability의 연결도 함께 비워진다 */
    if (AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo()))
    {
        HUD->CloseTravelScreen();
    }
}

void UROPGA_UseStargazer::HandleTravelCloseRequested()
{
    /* 메뉴로 돌아간다 */
    CloseTravelScreen();
}

void UROPGA_UseStargazer::HandleTravelDestinationSelected(const FROPTravelDestinationId& DestinationId)
{
    if (!IsActive() || bFinishing || bConfirmPopupOpen)
    {
        return;
    }

    const AROPStargazer* Stargazer = Cast<AROPStargazer>(GetInteractTarget());
    const UROPTravelDestinationData* DestinationData = Stargazer ? Stargazer->GetTravelDestinations() : nullptr;
    const FROPTravelDestination* Destination = DestinationData ? DestinationData->FindDestination(DestinationId) : nullptr;
    if (!Destination)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Stargazer[%s] : travel destination [%s] not found."), *GetNameSafe(Stargazer), *DestinationId.ToString());
        return;
    }

    /* 원작처럼 이동하기 전에 한 번 묻는다. 팝업을 띄우지 못하면 묻지 않고 확정한다 */
    FFormatNamedArguments Args;
    Args.Add(TEXT("Name"), Destination->DisplayName);
    const FText Message = FText::Format(Stargazer->GetTravelConfirmMessage(), Args);

    AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo());
    if (!HUD || !HUD->OpenConfirmPopup(Stargazer->GetTravelConfirmTitle(), Message))
    {
        ConfirmTravel(DestinationId);
        return;
    }

    bConfirmPopupOpen = true;
    PendingDestinationId = DestinationId;

    if (UROPViewModelConfirmPopup* PopupViewModel = HUD->GetConfirmPopupViewModel())
    {
        PopupViewModel->OnConfirmed.AddUObject(this, &ThisClass::HandleTravelConfirmed);
        PopupViewModel->OnCanceled.AddUObject(this, &ThisClass::HandleTravelConfirmCanceled);
    }
}

void UROPGA_UseStargazer::CloseConfirmPopup()
{
    if (!bConfirmPopupOpen)
    {
        return;
    }

    bConfirmPopupOpen = false;
    PendingDestinationId = FROPTravelDestinationId();

    /* 닫으면서 ViewModel에 걸어 둔 이 Ability의 연결도 함께 비워진다 */
    if (AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo()))
    {
        HUD->CloseConfirmPopup();
    }
}

void UROPGA_UseStargazer::HandleTravelConfirmed()
{
    /* 닫으면서 비워지므로 먼저 복사해 둔다 */
    const FROPTravelDestinationId DestinationId = PendingDestinationId;
    ConfirmTravel(DestinationId);
}

void UROPGA_UseStargazer::HandleTravelConfirmCanceled()
{
    /* 이동 화면으로 돌아간다 */
    CloseConfirmPopup();
}

void UROPGA_UseStargazer::ConfirmTravel(const FROPTravelDestinationId& DestinationId)
{
    UE_LOG(LogROPGame, Log, TEXT("Stargazer travel destination selected : %s"), *DestinationId.ToString());

    /* 서버에 출발 준비를 요청한다 (고리·카운트다운·이동은 서버가 맡는다). 손을 거두라는 알림보다 먼저 보낸다 */
    if (HasAuthority(&CurrentActivationInfo))
    {
        RequestDepartureOnServer(DestinationId);
    }
    else
    {
        SendClientEventToServer(ROPGameplayTags::Event_Ability_Stargazer_Depart, FInstancedStruct::Make(DestinationId));
    }

    CloseMenu();
    FinishUse();
}

void UROPGA_UseStargazer::ScheduleAutoClose()
{
    const UWorld* World = GetWorld();
    if (World && NoMenuAutoCloseTime > 0.f)
    {
        World->GetTimerManager().SetTimer(AutoCloseTimerHandle, this, &ThisClass::FinishUse, NoMenuAutoCloseTime, false);
    }
}

#pragma endregion

#pragma region [Departure]

void UROPGA_UseStargazer::RequestDepartureOnServer(const FROPTravelDestinationId& DestinationId)
{
    const UWorld* World = GetWorld();
    AROPGMLobby* LobbyGM = World ? World->GetAuthGameMode<AROPGMLobby>() : nullptr;
    AController* Controller = CurrentActorInfo ? CurrentActorInfo->PlayerController.Get() : nullptr;
    AROPStargazer* Stargazer = Cast<AROPStargazer>(GetInteractTarget());
    if (!LobbyGM || !Controller || !Stargazer)
    {
        UE_LOG(LogROPGame, Log, TEXT("Stargazer departure ignored : not in the lobby or no controller. Destination[%s]"), *DestinationId.ToString());
        return;
    }

    const bool bStarted = LobbyGM->RequestDeparture(Controller, Stargazer, DestinationId);
    UE_LOG(LogROPGame, Log, TEXT("Stargazer departure request : Destination[%s] %s"), *DestinationId.ToString(), bStarted ? TEXT("started") : TEXT("rejected"));
}

void UROPGA_UseStargazer::CancelDepartureOnServer()
{
    const UWorld* World = GetWorld();
    AROPGMLobby* LobbyGM = World ? World->GetAuthGameMode<AROPGMLobby>() : nullptr;
    AController* Controller = CurrentActorInfo ? CurrentActorInfo->PlayerController.Get() : nullptr;
    if (LobbyGM && Controller)
    {
        LobbyGM->CancelDeparture(Controller);
    }
}

#pragma endregion

#pragma region [Montage]

void UROPGA_UseStargazer::PlayEndMontage()
{
    if (bFinishing)
    {
        return;
    }
    bFinishing = true;

    if (const UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(AutoCloseTimerHandle);
    }

    /* 손을 뻗는 몽타주가 끊기는 것을 중단으로 받지 않게 연결을 풀고 끝낸다 */
    if (UseMontageTask)
    {
        UseMontageTask->OnBlendOut.RemoveAll(this);
        UseMontageTask->OnCompleted.RemoveAll(this);
        UseMontageTask->OnInterrupted.RemoveAll(this);
        UseMontageTask->OnCancelled.RemoveAll(this);
        UseMontageTask->EndTask();
        UseMontageTask = nullptr;
    }

    UAnimMontage* EndMontage = FindActionMontage(EndActionName);
    UAbilityTask_PlayMontageAndWait* EndMontageTask = EndMontage
        ? UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, EndMontage)
        : nullptr;

    if (!EndMontageTask)
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
        return;
    }

    EndMontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnEndMontageFinished);
    EndMontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnEndMontageFinished);
    EndMontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageInterrupted);
    EndMontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageInterrupted);
    EndMontageTask->ReadyForActivation();
}

void UROPGA_UseStargazer::HandleClientEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload)
{
    if (!IsActive())
    {
        return;
    }

    if (EventTag == ROPGameplayTags::Event_Ability_Stargazer_Depart)
    {
        /* 클라이언트가 지역을 확정했다. 값은 게임모드가 다시 검증한다 */
        if (const FROPTravelDestinationId* DestinationId = Payload.GetPtr<FROPTravelDestinationId>())
        {
            RequestDepartureOnServer(*DestinationId);
        }
    }
    else if (EventTag == ROPGameplayTags::Event_Ability_Stargazer_Close)
    {
        PlayEndMontage();
    }
}

void UROPGA_UseStargazer::OnUseMontageFinished()
{
    /* 사용 몽타주는 Loop 섹션이 반복돼 스스로 끝나지 않는다 (끝내는 것은 FinishUse).
     * 반복 섹션이 없는 몽타주가 지정돼 여기로 오면, 이동 정지 상태로 남지 않게 Ability를 끝낸다 */
    if (IsActive() && !bFinishing)
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

void UROPGA_UseStargazer::OnEndMontageFinished()
{
    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

void UROPGA_UseStargazer::OnMontageInterrupted()
{
    if (IsActive())
    {
        CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
    }
}

#pragma endregion

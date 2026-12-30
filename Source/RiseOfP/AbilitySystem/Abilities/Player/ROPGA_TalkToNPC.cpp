// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_TalkToNPC.h"
#include <Character/NPC/ROPNPCBase.h>
#include <Player/HUD/ROPHUD.h>
#include <UI/ViewModel/ROPViewModelListMenu.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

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

    UE_LOG(LogROPAbility, Log, TEXT("[%s] NPC talk : Player[%s] NPC[%s]"),
        HasAuthority(&CurrentActivationInfo) ? TEXT("SERVER") : TEXT("CLIENT"), *GetNameSafe(GetAvatarActorFromActorInfo()), *GetNameSafe(Target));

    /* 메뉴는 말을 건 사람 화면에만 뜬다. 서버(원격 플레이어)는 클라이언트가 끝낼 때까지 실행 중인 채로 둔다 */
    if (IsLocallyControlled() && !OpenMenu())
    {
        FinishTalk();
    }
}

void UROPGA_TalkToNPC::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* 취소(끊김)로 끝나도 메뉴와 창이 남지 않게 한다 */
        CloseMenu();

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

    /* 메뉴 위에 떠 있는 창도 HUD가 함께 닫는다 */
    if (AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo()))
    {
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
        OpenMenuWindow(*WindowName);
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
    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}
#pragma endregion
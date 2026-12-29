// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_UseLegionArmMachine.h"
#include <LevelObject/LegionArmMachine/ROPLegionArmMachine.h>
#include <Player/HUD/ROPHUD.h>
#include <UI/ViewModel/ROPViewModelListMenu.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPGA_UseLegionArmMachine::UROPGA_UseLegionArmMachine()
{
    /* 공작 기계가 돌려주는 상호작용 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Interact_LegionArmMachine;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Interact_LegionArmMachine));
}

void UROPGA_UseLegionArmMachine::OnInteract(AActor* Target, const FGameplayEventData& EventData)
{
    bMenuOpen = false;

    UE_LOG(LogROPAbility, Log, TEXT("[%s] Legion arm machine use : Player[%s] Machine[%s]"),
        HasAuthority(&CurrentActivationInfo) ? TEXT("SERVER") : TEXT("CLIENT"), *GetNameSafe(GetAvatarActorFromActorInfo()), *GetNameSafe(Target));

    /* 메뉴는 사용한 사람 화면에만 뜬다. 서버(원격 플레이어)는 클라이언트가 끝낼 때까지 실행 중인 채로 둔다 */
    if (IsLocallyControlled() && !OpenMenu())
    {
        FinishUse();
    }
}

void UROPGA_UseLegionArmMachine::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* 취소(끊김)로 끝나도 메뉴가 남지 않게 한다 */
        CloseMenu();

        UE_LOG(LogROPAbility, Log, TEXT("[%s] Legion arm machine end : Player[%s] Cancelled[%d]"),
            HasAuthority(&ActivationInfo) ? TEXT("SERVER") : TEXT("CLIENT"), *GetNameSafe(GetAvatarActorFromActorInfo()), bWasCancelled);
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

#pragma region [Menu]
bool UROPGA_UseLegionArmMachine::OpenMenu()
{
    const AROPLegionArmMachine* Machine = Cast<AROPLegionArmMachine>(GetInteractTarget());
    AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo());
    if (!Machine || !HUD || Machine->GetMenuEntries().IsEmpty())
    {
        return false;
    }

    /* 원작처럼 화면이 어두워진 뒤 메뉴가 나타난다. HUD에 메뉴를 보여 줄 위젯이 없으면 실패한다 */
    const bool bWithBlackout = true;
    if (!HUD->OpenListMenu(Machine->GetInteractionDisplayName(), Machine->GetMenuDescription(), Machine->GetMenuEntries(), bWithBlackout))
    {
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

void UROPGA_UseLegionArmMachine::CloseMenu()
{
    if (!bMenuOpen)
    {
        return;
    }

    bMenuOpen = false;

    if (AROPHUD* HUD = UROPGameplayFunctionLibrary::GetROPHUD(GetAvatarActorFromActorInfo()))
    {
        HUD->CloseListMenu();
    }
}

void UROPGA_UseLegionArmMachine::HandleMenuCloseRequested()
{
    FinishUse();
}

void UROPGA_UseLegionArmMachine::HandleMenuEntrySelected(const FGameplayTag& ActionTag)
{
    UE_LOG(LogROPAbility, Log, TEXT("Legion arm machine menu : %s"), *ActionTag.ToString());

    /* 교체 화면(UI.Menu.LegionArmMachine.Exchange)은 아직 없다 → 지금은 고르면 메뉴를 닫는다 */
    FinishUse();
}

void UROPGA_UseLegionArmMachine::FinishUse()
{
    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}
#pragma endregion

#include "ROPViewModelCurrency.h"
#include <Player/Currency/ROPCurrencyManagerComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>

void UROPViewModelCurrency::BindCurrency(UROPCurrencyManagerComponent* InCurrencyManager)
{
    if (InCurrencyManager && BoundCurrencyManager.Get() == InCurrencyManager)
    {
        return;
    }

    UnbindCurrency();

    if (!InCurrencyManager)
    {
        return;
    }

    BoundCurrencyManager = InCurrencyManager;
    CurrencyChangedHandle = InCurrencyManager->OnCurrencyChanged.AddUObject(this, &ThisClass::HandleCurrencyChanged);

    /* 이벤트는 바뀔 때만 오므로 현재 값은 직접 채운다 */
    SetErgo(InCurrencyManager->GetCurrency(ROPGameplayTags::Currency_Ergo));
}

void UROPViewModelCurrency::UnbindCurrency()
{
    if (UROPCurrencyManagerComponent* CurrencyManager = BoundCurrencyManager.Get())
    {
        CurrencyManager->OnCurrencyChanged.Remove(CurrencyChangedHandle);
    }
    BoundCurrencyManager.Reset();
    CurrencyChangedHandle.Reset();

    SetErgo(0);
}

void UROPViewModelCurrency::SetErgo(int32 NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(Ergo, NewValue);
}

void UROPViewModelCurrency::HandleCurrencyChanged(const FGameplayTag& CurrencyTag, int32 NewAmount, int32 OldAmount)
{
    if (CurrencyTag == ROPGameplayTags::Currency_Ergo)
    {
        SetErgo(NewAmount);
        OnErgoDelta.Broadcast(NewAmount - OldAmount);
    }
}
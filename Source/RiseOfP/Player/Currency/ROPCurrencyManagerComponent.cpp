// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPCurrencyManagerComponent.h"
#include <Net/UnrealNetwork.h>
#include <GameFramework/Actor.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPCurrencyManagerComponent::UROPCurrencyManagerComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UROPCurrencyManagerComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME_CONDITION(ThisClass, Currencies, COND_OwnerOnly);
}

int32 UROPCurrencyManagerComponent::AddCurrency(const FGameplayTag& CurrencyTag, int32 Amount)
{
    if (!HasServerAuthority() || Amount <= 0 || !CurrencyTag.MatchesTag(ROPGameplayTags::Currency))
    {
        return 0;
    }

    /* 오버플로 방지 */
    const int32 OldAmount = GetCurrency(CurrencyTag);
    const int32 AddedAmount = FMath::Min(Amount, MAX_int32 - OldAmount);
    SetCurrency(CurrencyTag, OldAmount + AddedAmount);
    return AddedAmount;
}

bool UROPCurrencyManagerComponent::TrySpendCurrency(const FGameplayTag& CurrencyTag, int32 Amount)
{
    if (!HasServerAuthority() || Amount < 0)
    {
        return false;
    }

    const int32 OldAmount = GetCurrency(CurrencyTag);
    if (OldAmount < Amount)
    {
        return false;
    }

    SetCurrency(CurrencyTag, OldAmount - Amount);
    return true;
}

void UROPCurrencyManagerComponent::CopyFrom(const UROPCurrencyManagerComponent* Other)
{
    if (!HasServerAuthority() || !Other)
    {
        return;
    }

    for (const FROPCurrencyEntry& Entry : Other->Currencies)
    {
        SetCurrency(Entry.CurrencyTag, Entry.Amount);
    }
}

void UROPCurrencyManagerComponent::RestoreCurrency(const FGameplayTag& CurrencyTag, int32 Amount)
{
    if (!HasServerAuthority() || !CurrencyTag.MatchesTag(ROPGameplayTags::Currency))
    {
        return;
    }

    SetCurrency(CurrencyTag, FMath::Max(0, Amount));
}

int32 UROPCurrencyManagerComponent::GetCurrency(FGameplayTag CurrencyTag) const
{
    return FindAmount(Currencies, CurrencyTag);
}

bool UROPCurrencyManagerComponent::HasServerAuthority() const
{
    return GetOwner() && GetOwner()->HasAuthority();
}

void UROPCurrencyManagerComponent::SetCurrency(const FGameplayTag& CurrencyTag, int32 NewAmount)
{
    const int32 OldAmount = GetCurrency(CurrencyTag);
    if (OldAmount == NewAmount)
    {
        return;
    }

    FROPCurrencyEntry* Entry = Currencies.FindByPredicate([&CurrencyTag](const FROPCurrencyEntry& Each)
    {
        return Each.CurrencyTag == CurrencyTag;
    });

    if (!Entry)
    {
        Entry = &Currencies.AddDefaulted_GetRef();
        Entry->CurrencyTag = CurrencyTag;
    }
    Entry->Amount = NewAmount;

    /* 서버는 OnRep이 오지 않으므로 직접 알린다 */
    NotifyCurrencyChanged(CurrencyTag, NewAmount, OldAmount);
}

void UROPCurrencyManagerComponent::NotifyCurrencyChanged(const FGameplayTag& CurrencyTag, int32 NewAmount, int32 OldAmount)
{
    ROP_SUBLOG(LogROPPlayer, Log, TEXT("Currency [%s] : %d -> %d"), *CurrencyTag.ToString(), OldAmount, NewAmount);

    OnCurrencyChanged.Broadcast(CurrencyTag, NewAmount, OldAmount);
}

int32 UROPCurrencyManagerComponent::FindAmount(const TArray<FROPCurrencyEntry>& Entries, const FGameplayTag& CurrencyTag)
{
    const FROPCurrencyEntry* Entry = Entries.FindByPredicate([&CurrencyTag](const FROPCurrencyEntry& Each)
    {
        return Each.CurrencyTag == CurrencyTag;
    });
    return Entry ? Entry->Amount : 0;
}

void UROPCurrencyManagerComponent::OnRep_Currencies(const TArray<FROPCurrencyEntry>& OldCurrencies)
{
    for (const FROPCurrencyEntry& Entry : Currencies)
    {
        const int32 OldAmount = FindAmount(OldCurrencies, Entry.CurrencyTag);
        if (OldAmount != Entry.Amount)
        {
            NotifyCurrencyChanged(Entry.CurrencyTag, Entry.Amount, OldAmount);
        }
    }
}
// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGrowthManagerComponent.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GameplayEffect.h>
#include <Net/UnrealNetwork.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Player/Currency/ROPCurrencyManagerComponent.h>
#include <Player/State/ROPPlayerState.h>

UROPGrowthManagerComponent::UROPGrowthManagerComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    bWantsInitializeComponent = true;
    SetIsReplicatedByDefault(true);
}

void UROPGrowthManagerComponent::InitializeComponent()
{
    Super::InitializeComponent();

    /* 맵 이동 시 BeginPlay와 CopyProperties의 순서는 일정하지 않다.
       InitializeComponent는 액터 생성 중에 끝나 항상 CopyFrom보다 먼저이므로, 가져온 값을 시작 값으로 덮어쓰지 않는다 */
    if (HasServerAuthority() && GrowthData)
    {
        GrowthState.Level = GrowthData->InitialLevel;
        GrowthState.Stats = GrowthData->InitialStats;
    }
}

void UROPGrowthManagerComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME_CONDITION(ThisClass, GrowthState, COND_OwnerOnly);
}

void UROPGrowthManagerComponent::ServerRequestUpgrade_Implementation(const TArray<FROPGrowthStatEntry>& Increases, int32 ExpectedLevel)
{
    const bool bAccepted = TryUpgrade(Increases, ExpectedLevel);
    ClientNotifyUpgradeResult(bAccepted);
}

void UROPGrowthManagerComponent::ClientNotifyUpgradeResult_Implementation(bool bAccepted)
{
    OnUpgradeResult.Broadcast(bAccepted);
}

bool UROPGrowthManagerComponent::TryUpgrade(const TArray<FROPGrowthStatEntry>& Increases, int32 ExpectedLevel)
{
    const AROPPlayerState* PlayerState = GetOwner<AROPPlayerState>();
    UROPCurrencyManagerComponent* CurrencyManager = PlayerState ? PlayerState->GetCurrencyManagerComponent() : nullptr;
    if (!GrowthData || !CurrencyManager)
    {
        ROP_SUBLOG(LogROPPlayer, Warning, TEXT("Upgrade rejected : GrowthData or currency component is missing"));
        return false;
    }

    /* 쓰러진 상태에서 최대치 증가분으로 체력이 차는 것을 막는다 */
    if (PlayerState->GetLifeState() != EROPPlayerLifeState::Alive)
    {
        ROP_SUBLOG(LogROPPlayer, Log, TEXT("Upgrade rejected : not alive"));
        return false;
    }

    /* 같은 화면에서 두 번 보낸 요청은 첫 번째가 처리된 뒤 레벨이 달라져 여기서 걸러진다 */
    if (ExpectedLevel != GrowthState.Level)
    {
        ROP_SUBLOG(LogROPPlayer, Log, TEXT("Upgrade rejected : expected level %d, current %d"), ExpectedLevel, GrowthState.Level);
        return false;
    }

    /* 사본에 하나씩 더하며 검사한다. 같은 스탯이 여러 번 와도 누적된 값으로 상한을 본다 */
    TArray<FROPGrowthStatEntry> NewStats = GrowthState.Stats;
    int32 LevelCount = 0;
    for (const FROPGrowthStatEntry& Increase : Increases)
    {
        FROPGrowthStatEntry* Stat = NewStats.FindByPredicate([&Increase](const FROPGrowthStatEntry& Each)
        {
            return Each.StatTag == Increase.StatTag;
        });

        /* 남은 양과 비교하므로 큰 값이 와도 넘치지 않는다 */
        if (!Increase.StatTag.IsValid() || !Stat || Increase.Value <= 0 || Increase.Value > GrowthData->MaxStatValue - Stat->Value)
        {
            ROP_SUBLOG(LogROPPlayer, Warning, TEXT("Upgrade rejected : invalid increase [%s] +%d"), *Increase.StatTag.ToString(), Increase.Value);
            return false;
        }

        Stat->Value += Increase.Value;
        LevelCount += Increase.Value;
    }

    if (LevelCount <= 0)
    {
        return false;
    }

    /* 비용은 서버가 다시 계산한다 */
    const int64 Cost = GetUpgradeCost(GrowthState.Level, LevelCount);
    if (Cost <= 0 || Cost > MAX_int32)
    {
        ROP_SUBLOG(LogROPPlayer, Warning, TEXT("Upgrade rejected : invalid cost %lld (level %d, +%d)"), Cost, GrowthState.Level, LevelCount);
        return false;
    }

    if (!CurrencyManager->TrySpendCurrency(ROPGameplayTags::Currency_Ergo, static_cast<int32>(Cost)))
    {
        ROP_SUBLOG(LogROPPlayer, Log, TEXT("Upgrade rejected : not enough ergo (cost %lld)"), Cost);
        return false;
    }

    GrowthState.Level += LevelCount;
    GrowthState.Stats = MoveTemp(NewStats);

    RefreshGrowthEffect();
    NotifyGrowthChanged();
    return true;
}

void UROPGrowthManagerComponent::RefreshGrowthEffect()
{
    if (!HasServerAuthority())
    {
        return;
    }

    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    if (!ASC || !GrowthData || !GrowthData->GrowthEffectClass)
    {
        ROP_SUBLOG(LogROPPlayer, Warning, TEXT("Growth effect skipped : ASC, GrowthData or GrowthEffectClass is missing"));
        return;
    }

    /* Instant면 갱신할 때마다 기본값에 계속 더해진다 */
    if (GrowthData->GrowthEffectClass.GetDefaultObject()->DurationPolicy != EGameplayEffectDurationType::Infinite)
    {
        ROP_SUBLOG(LogROPPlayer, Error, TEXT("Growth effect skipped : [%s] must be Infinite"), *GetNameSafe(GrowthData->GrowthEffectClass));
        return;
    }

    struct FMaxAttribute
    {
        FGameplayAttribute Max;
        FGameplayAttribute Current;
        float OldMax = 0.f;
    };
    FMaxAttribute MaxAttributes[] =
    {
        { UROPAttributeSetCommon::GetMaxHealthAttribute(), UROPAttributeSetCommon::GetHealthAttribute() },
        { UROPAttributeSetPlayer::GetMaxStaminaAttribute(), UROPAttributeSetPlayer::GetStaminaAttribute() },
        { UROPAttributeSetPlayer::GetMaxLegionGaugeAttribute(), UROPAttributeSetPlayer::GetLegionGaugeAttribute() },
    };
    for (FMaxAttribute& Attribute : MaxAttributes)
    {
        Attribute.OldMax = ASC->GetNumericAttribute(Attribute.Max);
    }

    TMap<FGameplayTag, float> Magnitudes;
    GrowthData->BuildBonusMagnitudes(GrowthState.Stats, Magnitudes);

    if (ASC->GetActiveGameplayEffect(GrowthEffectHandle))
    {
        /* 지웠다 다시 걸면 최대 체력이 잠깐 줄어 현재 체력이 깎이므로 값만 바꾼다 */
        ASC->UpdateActiveGameplayEffectSetByCallerMagnitudes(GrowthEffectHandle, Magnitudes);
    }
    else
    {
        FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
        Context.AddSourceObject(this);

        const FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(GrowthData->GrowthEffectClass, 1.f, Context);
        if (!SpecHandle.IsValid())
        {
            return;
        }

        for (const TPair<FGameplayTag, float>& Magnitude : Magnitudes)
        {
            SpecHandle.Data->SetSetByCallerMagnitude(Magnitude.Key, Magnitude.Value);
        }
        GrowthEffectHandle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data);
    }

    /* 최대치가 늘어난 만큼 현재치도 올린다 */
    for (const FMaxAttribute& Attribute : MaxAttributes)
    {
        const float NewMax = ASC->GetNumericAttribute(Attribute.Max);
        const float AddedMax = NewMax - Attribute.OldMax;
        if (AddedMax > 0.f)
        {
            ASC->SetNumericAttributeBase(Attribute.Current, FMath::Min(ASC->GetNumericAttributeBase(Attribute.Current) + AddedMax, NewMax));
        }
    }
}

void UROPGrowthManagerComponent::CopyFrom(const UROPGrowthManagerComponent* Other)
{
    if (!HasServerAuthority() || !Other || Other->GrowthState.Level <= 0)
    {
        return;
    }

    GrowthState = Other->GrowthState;

    /* 초기 스탯 GE가 이미 적용된 뒤면 강화 GE도 걸려 있으므로 가져온 값으로 갱신한다.
       아직이면 ApplyInitialAbilitySet에서 RefreshGrowthEffect를 부를 때 적용된다 */
    if (GrowthEffectHandle.IsValid())
    {
        RefreshGrowthEffect();
    }

    NotifyGrowthChanged();
}

void UROPGrowthManagerComponent::RestoreUpgrades(const TArray<FROPGrowthStatEntry>& Upgrades)
{
    if (!HasServerAuthority() || !GrowthData)
    {
        ROP_SUBLOG(LogROPPlayer, Error, TEXT("Growth not restored : GrowthData is missing"));
        return;
    }

    FROPGrowthState NewState;
    NewState.Level = GrowthData->InitialLevel;
    NewState.Stats = GrowthData->InitialStats;
    for (FROPGrowthStatEntry& Stat : NewState.Stats)
    {
        const int32 MaxCount = FMath::Max(0, GrowthData->MaxStatValue - Stat.Value);
        const int32 Count = FMath::Clamp(UROPGrowthData::FindStatValue(Upgrades, Stat.StatTag), 0, MaxCount);
        Stat.Value += Count;
        NewState.Level += Count;
    }
    GrowthState = MoveTemp(NewState);

    /* CopyFrom과 같다 : 접속할 때는 아직 강화 GE가 없고, ApplyInitialAbilitySet에서 적용된다 */
    if (GrowthEffectHandle.IsValid())
    {
        RefreshGrowthEffect();
    }

    NotifyGrowthChanged();
}

int32 UROPGrowthManagerComponent::GetStat(FGameplayTag StatTag) const
{
    return UROPGrowthData::FindStatValue(GrowthState.Stats, StatTag);
}

int32 UROPGrowthManagerComponent::GetInitialStat(FGameplayTag StatTag) const
{
    return GrowthData ? GrowthData->GetInitialStat(StatTag) : 0;
}

int64 UROPGrowthManagerComponent::GetUpgradeCost(int32 FromLevel, int32 LevelCount) const
{
    return GrowthData ? GrowthData->GetUpgradeCost(FromLevel, LevelCount) : INDEX_NONE;
}

bool UROPGrowthManagerComponent::HasServerAuthority() const
{
    return GetOwner() && GetOwner()->HasAuthority();
}

void UROPGrowthManagerComponent::NotifyGrowthChanged()
{
    ROP_SUBLOG(LogROPPlayer, Log, TEXT("Growth level %d"), GrowthState.Level);

    OnGrowthChanged.Broadcast();
}

void UROPGrowthManagerComponent::OnRep_GrowthState()
{
    NotifyGrowthChanged();
}
// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetHeadTag.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <AbilitySystem/Attributes/ROPAttributeSetMonster.h>
#include <UI/Widget/HUD/ROPWidgetGauge.h>
#include <Components/CanvasPanelSlot.h>
#include <Components/Image.h>
#include <Components/SizeBox.h>
#include <Components/TextBlock.h>
#include <Animation/WidgetAnimation.h>

void UROPWidgetHeadTag::SetHeadTagOwner(AActor* InOwner)
{
    HeadTagOwner = InOwner;
    RefreshOwnerInfo();
}

void UROPWidgetHeadTag::SetAbilitySystem(UAbilitySystemComponent* InAbilitySystem)
{
    if (AbilitySystem.Get() == InAbilitySystem)
    {
        RefreshGauge();
        RefreshOwnerInfo();
        return;
    }

    UnbindAttributeDelegates();

    AbilitySystem = InAbilitySystem;
    BindAttributeDelegates();

    RefreshGauge();
    RefreshOwnerInfo();
}

void UROPWidgetHeadTag::SetHeadTagShown(bool bInShown)
{
    if (bShown == bInShown)
    {
        return;
    }
    bShown = bInShown;

    /* 보일 때는 바로 켜고 Ani_Show. 숨길 때는 켜 둔 채 Ani_Hide를 재생하고 끝나면 Collapsed */
    if (bShown)
    {
        SetVisibility(ESlateVisibility::HitTestInvisible);
        RefreshGauge();
        RefreshOwnerInfo();

        /* 숨어 있던 동안 지난 피해 숫자가 한 프레임 보이지 않게 */
        ExpireDamageText();
    }

    UWidgetAnimation* PlayAnim = bShown ? Ani_Show.Get() : Ani_Hide.Get();
    UWidgetAnimation* StopAnim = bShown ? Ani_Hide.Get() : Ani_Show.Get();

    /* 반대 애니메이션이 도중이면 남은 비율만큼 이어서 시작한다 (두 애니메이션은 서로 거꾸로 된 모양) */
    float StartAt = 0.f;
    if (StopAnim && IsAnimationPlaying(StopAnim))
    {
        const float StopLength = StopAnim->GetEndTime() - StopAnim->GetStartTime();
        const float Progress = StopLength > 0.f ? FMath::Clamp((GetAnimationCurrentTime(StopAnim) - StopAnim->GetStartTime()) / StopLength, 0.f, 1.f) : 1.f;
        StopAnimation(StopAnim);
        if (PlayAnim)
        {
            StartAt = PlayAnim->GetStartTime() + (1.f - Progress) * (PlayAnim->GetEndTime() - PlayAnim->GetStartTime());
        }
    }

    if (PlayAnim)
    {
        PlayAnimation(PlayAnim, StartAt);
    }
    else if (!bShown)
    {
        SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UROPWidgetHeadTag::AddDealtDamage(float Damage)
{
    const UWorld* World = GetWorld();
    if (nullptr == World || Damage <= 0.f)
    {
        return;
    }

    /* 숫자가 떠 있는 동안이면 더하고, 이미 사라졌으면 새로 시작 (원작 PrevDamage) */
    const double Now = World->GetTimeSeconds();
    if (Now >= DamageShowUntil)
    {
        AccumulatedDamage = 0.f;
    }
    AccumulatedDamage += Damage;
    DamageShowUntil = Now + DamageShowTime;

    if (Text_Damage)
    {
        Text_Damage->SetText(FText::AsNumber(FMath::RoundToInt(AccumulatedDamage)));
        Text_Damage->SetVisibility(ESlateVisibility::HitTestInvisible);
    }

    if (Ani_Damage)
    {
        PlayAnimation(Ani_Damage);
    }
}

void UROPWidgetHeadTag::ExpireDamageText()
{
    const UWorld* World = GetWorld();
    if (World && World->GetTimeSeconds() < DamageShowUntil)
    {
        return;
    }

    AccumulatedDamage = 0.f;
    if (Text_Damage && Text_Damage->GetVisibility() != ESlateVisibility::Collapsed)
    {
        Text_Damage->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UROPWidgetHeadTag::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    /* 잠금 중처럼 바는 계속 보이는데 숫자만 3초가 지난 경우 */
    ExpireDamageText();
}

void UROPWidgetHeadTag::OnAnimationFinished_Implementation(const UWidgetAnimation* Animation)
{
    Super::OnAnimationFinished_Implementation(Animation);

    /* 사라지는 연출이 끝까지 갔을 때만 (도중에 다시 보이게 되어 멈춘 경우는 bShown이 true) */
    if (Animation == Ani_Hide && !bShown)
    {
        SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UROPWidgetHeadTag::NativeConstruct()
{
    Super::NativeConstruct();

    SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

    /* 원작은 이 위젯을 HUD 캔버스에 옮겨 투영 위치에 놓았으므로 상자가 좌상단(0,0) 기준이다.
       위젯 컴포넌트(가운데 피벗)로 그리므로 상자를 캔버스 가운데로 옮긴다 */
    if (SizeBox)
    {
        if (UCanvasPanelSlot* BoxSlot = Cast<UCanvasPanelSlot>(SizeBox->Slot))
        {
            BoxSlot->SetAnchors(FAnchors(0.5f, 0.5f));
            BoxSlot->SetAlignment(FVector2D(0.5f, 0.5f));
            BoxSlot->SetPosition(FVector2D::ZeroVector);
        }
    }

    /* 피해 숫자는 로컬 플레이어가 준 피해가 들어올 때만 보인다 (Slate가 새로 만들어진 경우 남은 시간이면 그대로) */
    if (Text_Damage)
    {
        const UWorld* World = GetWorld();
        const bool bDamageVisible = World && World->GetTimeSeconds() < DamageShowUntil;
        Text_Damage->SetVisibility(bDamageVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    if (Gauge)
    {
        if (UImage* Fill = Cast<UImage>(Gauge->GetWidgetFromName(TEXT("HP"))))
        {
            Fill->SetColorAndOpacity(FillColor);
        }
    }

    /* 평소 보이고 숨기기는 Visibility만 바꾸므로 Construct가 다시 불리지 않지만,
       컴포넌트가 화면 레이어에서 빠졌다 들어오면(주인 액터 숨김, 컴포넌트 재등록 등) Slate가 새로 만들어져
       Destruct → Construct가 다시 불린다. ASC는 그대로 기억하고 있으므로 구독만 다시 건다 */
    BindAttributeDelegates();
    RefreshGauge();
}

void UROPWidgetHeadTag::NativeDestruct()
{
    /* 구독만 풀고 ASC는 기억한다 (다시 Construct될 때 이어서 쓴다) */
    UnbindAttributeDelegates();

    Super::NativeDestruct();
}

void UROPWidgetHeadTag::BindAttributeDelegates()
{
    UAbilitySystemComponent* ASC = AbilitySystem.Get();
    if (nullptr == ASC || HealthChangedHandle.IsValid())
    {
        return;
    }

    HealthChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetHealthAttribute())
        .AddUObject(this, &ThisClass::HandleHealthChanged);
    MaxHealthChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetMaxHealthAttribute())
        .AddUObject(this, &ThisClass::HandleHealthChanged);
    HealthRegainChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetMonster::GetHealthRegainAttribute())
        .AddUObject(this, &ThisClass::HandleHealthChanged);
}

void UROPWidgetHeadTag::UnbindAttributeDelegates()
{
    if (UAbilitySystemComponent* ASC = AbilitySystem.Get())
    {
        ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetHealthAttribute()).Remove(HealthChangedHandle);
        ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetMaxHealthAttribute()).Remove(MaxHealthChangedHandle);
        ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetMonster::GetHealthRegainAttribute()).Remove(HealthRegainChangedHandle);
    }

    HealthChangedHandle.Reset();
    MaxHealthChangedHandle.Reset();
    HealthRegainChangedHandle.Reset();
}

void UROPWidgetHeadTag::HandleHealthChanged(const FOnAttributeChangeData& Data)
{
    RefreshGauge();
}

void UROPWidgetHeadTag::RefreshGauge()
{
    if (nullptr == Gauge)
    {
        return;
    }

    float Ratio = 0.f;
    float RegainEnd = 0.f;
    if (UAbilitySystemComponent* ASC = AbilitySystem.Get())
    {
        bool bFoundHealth = false;
        bool bFoundMax = false;
        const float Health = ASC->GetGameplayAttributeValue(UROPAttributeSetCommon::GetHealthAttribute(), bFoundHealth);
        const float MaxHealth = ASC->GetGameplayAttributeValue(UROPAttributeSetCommon::GetMaxHealthAttribute(), bFoundMax);
        if (bFoundHealth && bFoundMax && MaxHealth > 0.f)
        {
            Ratio = FMath::Clamp(Health / MaxHealth, 0.f, 1.f);

            /* 리게인은 몬스터만 갖는다 (다른 플레이어 이름표도 이 위젯을 쓴다) */
            bool bFoundRegain = false;
            const float Regain = ASC->GetGameplayAttributeValue(UROPAttributeSetMonster::GetHealthRegainAttribute(), bFoundRegain);
            RegainEnd = bFoundRegain && Regain > 0.f ? (Health + Regain) / MaxHealth : 0.f;
        }
    }

    /* 게이지 채움 = 게이지 안 "HP" 이미지의 폭 (원작 UIW_HUD_Gauge와 같은 방식) */
    if (UImage* Fill = Cast<UImage>(Gauge->GetWidgetFromName(TEXT("HP"))))
    {
        if (UCanvasPanelSlot* FillSlot = Cast<UCanvasPanelSlot>(Fill->Slot))
        {
            FVector2D Size = FillSlot->GetSize();
            Size.X = GaugeWidth * Ratio;
            FillSlot->SetSize(Size);
        }
    }

    if (UROPWidgetGauge* RegainGauge = Cast<UROPWidgetGauge>(Gauge))
    {
        RegainGauge->DrawRegain(RegainEnd);
    }
}

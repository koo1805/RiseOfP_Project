// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPHeadTagComponent.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <UI/Widget/HUD/ROPWidgetHeadTag.h>
#include <GameFramework/Character.h>
#include <Components/CapsuleComponent.h>
#include <Components/SkeletalMeshComponent.h>
#include <GameFramework/PlayerController.h>
#include <Camera/PlayerCameraManager.h>
#include <Player/HUD/ROPHUD.h>

static TAutoConsoleVariable<int32> CVarROPHeadTagAlwaysShow(
    TEXT("ROP.Debug.HeadTagAlwaysShow"),
    0,
    TEXT("1 = 머리 위 체력바를 항상 표시 (시험용)"),
    ECVF_Default);

UROPHeadTagComponent::UROPHeadTagComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;

    SetWidgetSpace(EWidgetSpace::Screen);
    SetDrawSize(FVector2D(128.f, 128.f));
    SetPivot(FVector2D(0.5f, 0.5f));
    SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    SetGenerateOverlapEvents(false);
    SetCanEverAffectNavigation(false);

    /* 기본(Automatic)은 위젯이 Collapsed면 컴포넌트 틱을 꺼 버려 표시 타이머·ASC 재시도가 멈춘다 */
    TickMode = ETickMode::Enabled;

    /* 쓰지 않는 경우(BeginPlay에서 판단)를 빼면 컴포넌트는 늘 화면에 두고, 보이고 숨기는 것은 위젯 Visibility로 한다.
       컴포넌트를 숨기면 화면 레이어에서 빠지며 Slate 트리가 버려지고(NativeDestruct) 다시 보일 때 새로 만들어져,
       사라지는 연출을 재생할 수 없다 */
    SetHiddenInGame(true);
}

void UROPHeadTagComponent::BeginPlay()
{
    Super::BeginPlay();

    if (!bHeadTagEnabled || GetNetMode() == NM_DedicatedServer)
    {
        SetHiddenInGame(true);
        SetComponentTickEnabled(false);
        return;
    }

    SetHiddenInGame(false);
    TryBindAbilitySystem();
}

void UROPHeadTagComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    UnbindAbilitySystem();

    Super::EndPlay(EndPlayReason);
}

void UROPHeadTagComponent::InitWidget()
{
    Super::InitWidget();

    PassAbilitySystemToWidget();

    if (UROPWidgetHeadTag* HeadTagWidget = Cast<UROPWidgetHeadTag>(GetUserWidgetObject()))
    {
        HeadTagWidget->SetHeadTagShown(EnumHasAnyFlags(Flags, EROPHeadTagFlags::Shown));
    }
}

void UROPHeadTagComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    /* 플레이어는 PlayerState(ASC)가 늦게 복제될 수 있으므로 붙을 때까지 다시 시도 */
    if (!AbilitySystem.IsValid())
    {
        TryBindAbilitySystem();
    }

    RefreshVisibility();

    /* 사라지는 페이드 중에도 위젯은 보이므로 계속 따라간다 */
    const UUserWidget* HeadTagWidget = GetUserWidgetObject();
    if (EnumHasAnyFlags(Flags, EROPHeadTagFlags::Shown) || (HeadTagWidget && HeadTagWidget->IsVisible()))
    {
        SetWorldLocation(ComputeHeadTagLocation());
    }

    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

bool UROPHeadTagComponent::TryBindAbilitySystem()
{
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    if (nullptr == ASC)
    {
        return false;
    }

    AbilitySystem = ASC;
    HealthChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetHealthAttribute())
        .AddUObject(this, &ThisClass::HandleHealthChanged);
    DeadTagHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::HandleDeadTagChanged);

    SetFlag(EROPHeadTagFlags::Unbound, false);
    SetFlag(EROPHeadTagFlags::OwnerDead, ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead));

    PassAbilitySystemToWidget();
    return true;
}

void UROPHeadTagComponent::UnbindAbilitySystem()
{
    if (UAbilitySystemComponent* ASC = AbilitySystem.Get())
    {
        ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetHealthAttribute()).Remove(HealthChangedHandle);
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved).Remove(DeadTagHandle);
    }

    HealthChangedHandle.Reset();
    DeadTagHandle.Reset();
    AbilitySystem.Reset();
    SetFlag(EROPHeadTagFlags::Unbound, true);
}

void UROPHeadTagComponent::PassAbilitySystemToWidget()
{
    if (UROPWidgetHeadTag* HeadTagWidget = Cast<UROPWidgetHeadTag>(GetUserWidgetObject()))
    {
        HeadTagWidget->SetHeadTagOwner(GetOwner());
        HeadTagWidget->SetAbilitySystem(AbilitySystem.Get());
    }
}

void UROPHeadTagComponent::HandleHealthChanged(const FOnAttributeChangeData& Data)
{
    /* 누가 때렸든 체력이 줄면 표시 시간을 다시 채운다 */
    if (Data.NewValue < Data.OldValue)
    {
        if (const UWorld* World = GetWorld())
        {
            ShowUntilTime = World->GetTimeSeconds() + ShowTimeAfterDamage;
        }
        RefreshVisibility();
    }
}

void UROPHeadTagComponent::HandleDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    SetFlag(EROPHeadTagFlags::OwnerDead, NewCount > 0);
    RefreshVisibility();
}

void UROPHeadTagComponent::SetLockedOn(bool bInLockedOn)
{
    SetFlag(EROPHeadTagFlags::LockedOn, bInLockedOn);
    RefreshVisibility();
}

void UROPHeadTagComponent::AddDealtDamage(float Damage)
{
    /* 바는 체력 감소(Damaged)로 켜진다. 서버 알림이 체력 복제보다 먼저 와도 숫자는 위젯에 쌓여 있다가 같이 보인다 */
    if (UROPWidgetHeadTag* HeadTagWidget = Cast<UROPWidgetHeadTag>(GetUserWidgetObject()))
    {
        HeadTagWidget->AddDealtDamage(Damage);
    }
}

void UROPHeadTagComponent::SetDisplayRules(bool bInAlwaysShow, bool bInHideWhenLocallyControlled, float InMaxShowDistance)
{
    bAlwaysShow = bInAlwaysShow;
    bHideWhenLocallyControlled = bInHideWhenLocallyControlled;
    MaxShowDistance = InMaxShowDistance;
}

bool UROPHeadTagComponent::IsOwnerLocallyControlled() const
{
    const APawn* OwnerPawn = Cast<APawn>(GetOwner());
    return OwnerPawn && OwnerPawn->IsLocallyControlled();
}

bool UROPHeadTagComponent::IsTooFarFromLocalView() const
{
    if (MaxShowDistance <= 0.f)
    {
        return false;
    }

    const UWorld* World = GetWorld();
    const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
    if (nullptr == PlayerController || nullptr == PlayerController->PlayerCameraManager || nullptr == GetOwner())
    {
        return false;
    }

    const FVector ViewLocation = PlayerController->PlayerCameraManager->GetCameraLocation();
    return FVector::DistSquared(ViewLocation, GetOwner()->GetActorLocation()) > FMath::Square(MaxShowDistance);
}

bool UROPHeadTagComponent::IsLocalHUDHidden()
{
    if (!LocalHUD.IsValid())
    {
        /* HUD는 로컬 컨트롤러가 생길 때 만들어지므로, 먼저 배치된 캐릭터는 찾을 때까지 매번 다시 찾는다 */
        if (const UWorld* World = GetWorld())
        {
            if (const APlayerController* PlayerController = World->GetFirstPlayerController())
            {
                LocalHUD = Cast<AROPHUD>(PlayerController->GetHUD());
            }
        }
    }

    const AROPHUD* HUD = LocalHUD.Get();
    return HUD && HUD->IsHUDHidden();
}

void UROPHeadTagComponent::SetFlag(EROPHeadTagFlags Flag, bool bEnable)
{
    if (bEnable)
    {
        EnumAddFlags(Flags, Flag);
    }
    else
    {
        EnumRemoveFlags(Flags, Flag);
    }
}

void UROPHeadTagComponent::RefreshVisibility()
{
    constexpr EROPHeadTagFlags ShowReasons = EROPHeadTagFlags::Damaged | EROPHeadTagFlags::LockedOn | EROPHeadTagFlags::DebugAlwaysShow | EROPHeadTagFlags::AlwaysShow;
    constexpr EROPHeadTagFlags HideReasons = EROPHeadTagFlags::OwnerDead | EROPHeadTagFlags::HUDHidden | EROPHeadTagFlags::Unbound
        | EROPHeadTagFlags::LocallyControlled | EROPHeadTagFlags::TooFar;

    /* 이벤트로 오지 않는 이유(시간·HUD·콘솔·조종·거리)는 판단할 때마다 다시 채운다 */
    const UWorld* World = GetWorld();
    SetFlag(EROPHeadTagFlags::Damaged, World && World->GetTimeSeconds() < ShowUntilTime);
    SetFlag(EROPHeadTagFlags::HUDHidden, IsLocalHUDHidden());
    SetFlag(EROPHeadTagFlags::DebugAlwaysShow, CVarROPHeadTagAlwaysShow.GetValueOnGameThread() != 0);
    SetFlag(EROPHeadTagFlags::AlwaysShow, bAlwaysShow);
    SetFlag(EROPHeadTagFlags::LocallyControlled, bHideWhenLocallyControlled && IsOwnerLocallyControlled());
    SetFlag(EROPHeadTagFlags::TooFar, IsTooFarFromLocalView());

    /* 보일 이유가 하나라도 있고 숨길 이유가 하나도 없으면 보인다 */
    const bool bShow = EnumHasAnyFlags(Flags, ShowReasons) && !EnumHasAnyFlags(Flags, HideReasons);
    if (bShow == EnumHasAnyFlags(Flags, EROPHeadTagFlags::Shown))
    {
        return;
    }

    SetFlag(EROPHeadTagFlags::Shown, bShow);

    /* 이벤트로 바로 보이게 될 때 이전 자리에서 한 프레임 그려지지 않게 위치부터 맞춘다 */
    if (bShow)
    {
        SetWorldLocation(ComputeHeadTagLocation());
    }

    if (UROPWidgetHeadTag* HeadTagWidget = Cast<UROPWidgetHeadTag>(GetUserWidgetObject()))
    {
        HeadTagWidget->SetHeadTagShown(bShow);
    }
}

FVector UROPHeadTagComponent::ComputeHeadTagLocation() const
{
    const FVector Up(0.f, 0.f, OffsetHeight);

    if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
    {
        const USkeletalMeshComponent* MeshComp = Character->GetMesh();
        if (MeshComp && !TargetSocketName.IsNone() && MeshComp->DoesSocketExist(TargetSocketName))
        {
            return MeshComp->GetSocketLocation(TargetSocketName) + Up;
        }

        /* 소켓이 없으면 잠금 위치와 같은 높이(캡슐 중심 + 절반 높이 × 0.4)를 LockOn_Base 대신 쓴다 */
        if (const UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
        {
            return Capsule->GetComponentLocation() + FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() * 0.4f) + Up;
        }
    }

    if (const AActor* Owner = GetOwner())
    {
        return Owner->GetActorLocation() + Up;
    }

    return GetComponentLocation();
}

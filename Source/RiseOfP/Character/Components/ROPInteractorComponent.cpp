// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPInteractorComponent.h"
#include "ROPInteractableComponent.h"
#include <Character/Interface/ROPInteractableInterface.h>
#include <GlobalDefines/ROPCollisionDefines.h>
#include <GameFramework/Pawn.h>
#include <GameFramework/Controller.h>

UROPInteractorComponent::UROPInteractorComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;

    InitCapsuleSize(55.f, 75.f);
    SetRelativeLocation(FVector(85.f, 0.f, 0.f));
    /* 주의 : 생성자에서 SetCollisionProfileName 뒤에 SetCollisionEnabled를 부르면
       프로필이 Custom으로 바뀌어 적용되지 않는다 (오브젝트 타입 WorldStatic, 응답 전부 Block).
       콜리전은 BeginPlay에서 끄고 조작 중인 머신에서만 켠다 (UpdateDetectionEnabled) */
    SetCollisionProfileName(ROPCollision::Profile::InteractCapsule);
    SetGenerateOverlapEvents(true);
    SetCanEverAffectNavigation(false);
    SetHiddenInGame(true);
    bReturnMaterialOnMove = false;
}

#pragma region[Parent Functions Override]
void UROPInteractorComponent::BeginPlay()
{
    Super::BeginPlay();

    OnComponentBeginOverlap.AddDynamic(this, &ThisClass::HandleBeginOverlap);
    OnComponentEndOverlap.AddDynamic(this, &ThisClass::HandleEndOverlap);

    if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
    {
        OwnerPawn->ReceiveControllerChangedDelegate.AddDynamic(this, &ThisClass::HandleControllerChanged);
    }

    /* 일단 끄고(bDetectionEnabled = false와 맞춤), 조작 중인 머신이면 다시 켠다 */
    /* (BeginPlay 전에 SetDetectionBlocked 등으로 먼저 켜졌어도 여기서 다시 판단) */
    bDetectionEnabled = false;
    ClearCandidates();
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    UpdateDetectionEnabled();
}

void UROPInteractorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
    {
        OwnerPawn->ReceiveControllerChangedDelegate.RemoveDynamic(this, &ThisClass::HandleControllerChanged);
    }

    ClearCandidates();
    CurrentTarget.Reset();

    Super::EndPlay(EndPlayReason);
}

void UROPInteractorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    RefreshTarget();
}
#pragma endregion

#pragma region[Member Functions]
void UROPInteractorComponent::RefreshTarget()
{
    // 사라진 후보 정리
    Candidates.RemoveAll([](const FCandidate& Candidate)
    {
        return !Candidate.Interactable.IsValid();
    });

    AActor* BestTarget = nullptr;
    float BestScore = TNumericLimits<float>::Max();
    int32 AvailableCount = 0;
    bool bNeedsContinuousCheck = false;

    for (const FCandidate& Candidate : Candidates)
    {
        AActor* CandidateActor = Candidate.Interactable->GetOwner();
        const IROPInteractableInterface* Interactable = Cast<IROPInteractableInterface>(CandidateActor);
        
        /* 추가 : 지금 불가능한 대상도 확인해야 하므로 아래 continue보다 먼저 본다 */
        bNeedsContinuousCheck |= Interactable && Interactable->NeedsContinuousCheck();
        
        if (!Interactable || !Interactable->GetInteractionEventTag(GetOwner()).IsValid())
        {
            continue;
        }

        ++AvailableCount;

        const float Score = ScoreCandidate(CandidateActor);
        if (Score < BestScore)
        {
            BestScore = Score;
            BestTarget = CandidateActor;
        }
    }

    // 가능한 후보가 둘 이상이거나, 위치에 따라 가능 여부가 바뀌는 후보가 있을 때만 틱
    SetComponentTickEnabled(bDetectionEnabled && (AvailableCount >= 2 || bNeedsContinuousCheck));

    SetCurrentTarget(BestTarget);
}

FGameplayTag UROPInteractorComponent::GetCurrentEventTag() const
{
    const IROPInteractableInterface* Interactable = Cast<IROPInteractableInterface>(CurrentTarget.Get());
    return Interactable ? Interactable->GetInteractionEventTag(GetOwner()) : FGameplayTag::EmptyTag;
}

FText UROPInteractorComponent::GetCurrentDisplayName() const
{
    const IROPInteractableInterface* Interactable = Cast<IROPInteractableInterface>(CurrentTarget.Get());
    return Interactable ? Interactable->GetInteractionDisplayName() : FText::GetEmpty();
}

bool UROPInteractorComponent::ValidateInteraction(const AActor* Interactor, const AActor* Target, float MaxDistance, FGameplayTag& OutEventTag)
{
    OutEventTag = FGameplayTag();

    if (!IsValid(Interactor) || !IsValid(Target) || Interactor == Target)
    {
        return false;
    }

    const IROPInteractableInterface* Interactable = Cast<IROPInteractableInterface>(Target);
    if (!Interactable)
    {
        return false;
    }

    const FGameplayTag EventTag = Interactable->GetInteractionEventTag(Interactor);
    if (!EventTag.IsValid())
    {
        return false;
    }

    /* 큰 대상은 기준점 가까이 갈 수 없으므로 대상 크기만큼 더 허용한다 */
    const float AllowedDistance = MaxDistance + FMath::Max(0.f, Interactable->GetInteractionRadius());
    if (FVector::DistSquared(Interactor->GetActorLocation(), Interactable->GetInteractionLocation()) > FMath::Square(AllowedDistance))
    {
        return false;
    }

    OutEventTag = EventTag;
    return true;
}

void UROPInteractorComponent::SetDetectionBlocked(bool bBlocked)
{
    if (bDetectionBlocked == bBlocked)
    {
        return;
    }

    bDetectionBlocked = bBlocked;
    UpdateDetectionEnabled();
}

void UROPInteractorComponent::UpdateDetectionEnabled()
{
    const APawn* OwnerPawn = Cast<APawn>(GetOwner());
    const bool bShouldEnable = !bDetectionBlocked && OwnerPawn && OwnerPawn->IsLocallyControlled();

    if (bShouldEnable == bDetectionEnabled)
    {
        return;
    }

    bDetectionEnabled = bShouldEnable;

    if (bDetectionEnabled)
    {
        SetCollisionEnabled(ECollisionEnabled::QueryOnly);

        // 이미 겹쳐 있던 트리거도 후보로 (AddCandidate가 중복을 거른다)
        UpdateOverlaps();
        TArray<UPrimitiveComponent*> OverlappedInteractables;
        GetOverlappingComponents(OverlappedInteractables);
        for (UPrimitiveComponent* OverlappingComponent : OverlappedInteractables)
        {
            UROPInteractableComponent* Interactable = Cast<UROPInteractableComponent>(OverlappingComponent);
            if (Interactable && Interactable->GetOwner() != GetOwner()
                && Interactable->GetOwner()->Implements<UROPInteractableInterface>())
            {
                AddCandidate(Interactable);
            }
        }

        RefreshTarget();
    }
    else
    {
        SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ClearCandidates();
        SetComponentTickEnabled(false);
        SetCurrentTarget(nullptr);
    }
}

void UROPInteractorComponent::HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
    UpdateDetectionEnabled();
}

void UROPInteractorComponent::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    if (!bDetectionEnabled)
    {
        return;
    }

    UROPInteractableComponent* Interactable = Cast<UROPInteractableComponent>(OtherComp);
    if (!Interactable || !IsValid(OtherActor) || OtherActor == GetOwner()
        || !OtherActor->Implements<UROPInteractableInterface>())
    {
        return;
    }

    AddCandidate(Interactable);
    RefreshTarget();
}

void UROPInteractorComponent::HandleEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
    UROPInteractableComponent* Interactable = Cast<UROPInteractableComponent>(OtherComp);
    if (!Interactable)
    {
        return;
    }

    RemoveCandidate(Interactable);
    RefreshTarget();
}

void UROPInteractorComponent::AddCandidate(UROPInteractableComponent* Interactable)
{
    const bool bAlreadyAdded = Candidates.ContainsByPredicate([Interactable](const FCandidate& Candidate)
    {
        return Candidate.Interactable.Get() == Interactable;
    });
    if (bAlreadyAdded)
    {
        return;
    }

    FCandidate& NewCandidate = Candidates.AddDefaulted_GetRef();
    NewCandidate.Interactable = Interactable;
    NewCandidate.StateChangedHandle = Interactable->OnInteractionStateChanged.AddUObject(this, &ThisClass::HandleCandidateStateChanged);
}

void UROPInteractorComponent::RemoveCandidate(UROPInteractableComponent* Interactable)
{
    for (int32 Index = Candidates.Num() - 1; Index >= 0; --Index)
    {
        if (Candidates[Index].Interactable.Get() == Interactable)
        {
            Interactable->OnInteractionStateChanged.Remove(Candidates[Index].StateChangedHandle);
            Candidates.RemoveAtSwap(Index);
        }
    }
}

void UROPInteractorComponent::ClearCandidates()
{
    for (const FCandidate& Candidate : Candidates)
    {
        if (UROPInteractableComponent* Interactable = Candidate.Interactable.Get())
        {
            Interactable->OnInteractionStateChanged.Remove(Candidate.StateChangedHandle);
        }
    }
    Candidates.Reset();
}

void UROPInteractorComponent::HandleCandidateStateChanged(UROPInteractableComponent* Interactable)
{
    AActor* TargetBefore = CurrentTarget.Get();

    RefreshTarget();

    /* 대상은 그대로인데 그 대상의 상태만 바뀐 경우 (돌려주는 이벤트·표시 이름이 달라졌을 수 있다. 예 : 별바라기 사용 ↔ 출발 취소)
       → 대상 변경 알림이 가지 않으므로 여기서 알린다 (안내 문구를 다시 만들게) */
    AActor* TargetAfter = CurrentTarget.Get();
    if (TargetAfter && TargetAfter == TargetBefore && Interactable && Interactable->GetOwner() == TargetAfter)
    {
        OnInteractionTargetChanged.Broadcast(TargetAfter, TargetAfter);
    }
}

float UROPInteractorComponent::ScoreCandidate(const AActor* Candidate) const
{
    const AActor* OwnerActor = GetOwner();
    const IROPInteractableInterface* Interactable = Cast<IROPInteractableInterface>(Candidate);
    if (!OwnerActor || !Interactable)
    {
        return TNumericLimits<float>::Max();
    }

    const FVector ToTarget = Interactable->GetInteractionLocation() - OwnerActor->GetActorLocation();
    const FVector ToTarget2D = FVector(ToTarget.X, ToTarget.Y, 0.f);
    const float Distance = ToTarget2D.Size();

    const FVector Forward2D = OwnerActor->GetActorForwardVector().GetSafeNormal2D();
    const float FacingDot = Distance > KINDA_SMALL_NUMBER ? FVector::DotProduct(Forward2D, ToTarget2D / Distance) : 1.f;

    return Distance / DistanceScoreScale + (1.f - FacingDot) * 0.5f * FacingScoreWeight;
}

void UROPInteractorComponent::SetCurrentTarget(AActor* NewTarget)
{
    AActor* OldTarget = CurrentTarget.Get();
    if (OldTarget == NewTarget)
    {
        return;
    }

    CurrentTarget = NewTarget;
    OnInteractionTargetChanged.Broadcast(OldTarget, NewTarget);
}
#pragma endregion

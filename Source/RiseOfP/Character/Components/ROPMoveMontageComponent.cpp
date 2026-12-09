// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPMoveMontageComponent.h"
#include <Animation/AnimInstance.h>
#include <Animation/AnimMontage.h>
#include <GameFramework/Character.h>
#include <MotionWarpingComponent.h>
#include <Net/UnrealNetwork.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPMoveMontageComponent::UROPMoveMontageComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

#pragma region[Parent Functions Override]
void UROPMoveMontageComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(UROPMoveMontageComponent, MoveMontageInfo);
}
#pragma endregion

#pragma region[Member Functions]
bool UROPMoveMontageComponent::PlayMoveMontage(UAnimMontage* Montage, 
                                                float PlayRate, 
                                                float StopBlendOutTime, 
                                                FSimpleDelegate OnInterrupted)
{
    /* 이동 몽타주는 회전 속도를 건드리지 않는다 (재생 중이던 턴이 있으면 턴이 끝나는 것이므로 그쪽에서 정리) */
    return PlayLocomotionMontage(Montage, PlayRate, StopBlendOutTime, OnInterrupted, EROPLocomotionMontageType::Move);
}

void UROPMoveMontageComponent::StopMoveMontage(const UAnimMontage* Montage)
{
    /* 서버, 지금 재생 중인 "이동" 몽타주에 대해서만 멈춘다 (턴 몽타주는 건드리지 않음) */
    if (!HasAuthority() || CurrentType != EROPLocomotionMontageType::Move || (Montage && Montage != MoveMontageInfo.Montage))
    {
        return;
    }

    StopCurrentLocomotionMontage();
}

bool UROPMoveMontageComponent::PlayTurnMontage(UAnimMontage* Montage, 
                                                FName WarpTargetName, 
                                                const AActor* TargetActor, 
                                                const FVector& TargetLocation,
                                                float PlayRate, 
                                                float StopBlendOutTime, 
                                                FSimpleDelegate OnInterrupted)
{
    UMotionWarpingComponent* MotionWarpingComp = GetMotionWarpingComponent();
    if (!HasAuthority() || !MotionWarpingComp || WarpTargetName.IsNone())
    {
        return false;
    }

    /* 이전 턴이 재생 중이면 여기서 정리된다(워핑 대상 제거) -> 대상은 재생 뒤에 넣는다 */
    if (!PlayLocomotionMontage(Montage, PlayRate, StopBlendOutTime, OnInterrupted, EROPLocomotionMontageType::Turn))
    {
        return false;
    }

    /*
     * 워핑 대상: 노티파이 구간은 다음 애님 갱신 때 시작되므로 재생 직후에 넣어도 된다.
     * 액터가 있으면 그 액터를 따라가는 대상 -> 턴 도중 대상이 움직여도 그쪽을 본다.
     */
    if (TargetActor && TargetActor->GetRootComponent())
    {
        MotionWarpingComp->AddOrUpdateWarpTargetFromComponent(WarpTargetName, TargetActor->GetRootComponent(), NAME_None, true,
            EWarpTargetLocationOffsetDirection::TargetsForwardVector, FVector::ZeroVector, FRotator::ZeroRotator);
    }
    else
    {
        MotionWarpingComp->AddOrUpdateWarpTargetFromLocation(WarpTargetName, TargetLocation);
    }

    TurnWarpTargetName = WarpTargetName;
    return true;
}

void UROPMoveMontageComponent::StopTurnMontage(const UAnimMontage* Montage)
{
    /* 서버, 지금 재생 중인 "턴" 몽타주에 대해서만 멈춘다 (워핑 대상은 StopCurrentLocomotionMontage가 지움) */
    if (!HasAuthority() || CurrentType != EROPLocomotionMontageType::Turn || (Montage && Montage != MoveMontageInfo.Montage))
    {
        return;
    }

    StopCurrentLocomotionMontage();
}

bool UROPMoveMontageComponent::IsMoveMontagePlaying(const UAnimMontage* Montage) const
{
    return IsLocomotionMontagePlaying(Montage, EROPLocomotionMontageType::Move);
}

bool UROPMoveMontageComponent::IsTurnMontagePlaying(const UAnimMontage* Montage) const
{
    return IsLocomotionMontagePlaying(Montage, EROPLocomotionMontageType::Turn);
}

bool UROPMoveMontageComponent::PlayLocomotionMontage(UAnimMontage* Montage, 
                                                    float PlayRate, 
                                                    float StopBlendOutTime, 
                                                    FSimpleDelegate OnInterrupted,
                                                    EROPLocomotionMontageType Type)
{
    if (!HasAuthority() || !Montage)
    {
        return false;
    }

    FROPMoveMontageRepInfo NewInfo;
    NewInfo.Montage = Montage;
    NewInfo.PlayRate = PlayRate;
    NewInfo.StopBlendOutTime = StopBlendOutTime;

    /* 다른 몽타주나 다른 종류가 재생 중이면 먼저 멈춘다 (끊김 콜백 없이, 턴이었으면 워핑 대상 제거) */
    if (MoveMontageInfo.Montage && (MoveMontageInfo.Montage != Montage || CurrentType != Type))
    {
        StopCurrentLocomotionMontage();
    }

    if (!ApplyMoveMontage(NewInfo))
    {
        return false;
    }

    MoveMontageInfo = NewInfo;
    CurrentType = Type;
    InterruptedDelegate = OnInterrupted;
    if (AActor* Owner = GetOwner())
    {
        Owner->ForceNetUpdate();
    }
    return true;
}

void UROPMoveMontageComponent::StopCurrentLocomotionMontage()
{
    if (!MoveMontageInfo.Montage)
    {
        return;
    }

    const FROPMoveMontageRepInfo OldInfo = MoveMontageInfo;
    const EROPLocomotionMontageType OldType = CurrentType;
    MoveMontageInfo.Reset();
    CurrentType = EROPLocomotionMontageType::None;
    InterruptedDelegate.Unbind();
    if (OldType == EROPLocomotionMontageType::Turn)
    {
        OnTurnEnded();
    }

    StopMoveMontageLocal(OldInfo.Montage, OldInfo.StopBlendOutTime);
    if (AActor* Owner = GetOwner())
    {
        Owner->ForceNetUpdate();
    }
}

bool UROPMoveMontageComponent::IsLocomotionMontagePlaying(const UAnimMontage* Montage, EROPLocomotionMontageType Type) const
{
    if (CurrentType != Type || !MoveMontageInfo.Montage || (Montage && Montage != MoveMontageInfo.Montage))
    {
        return false;
    }

    const UAnimInstance* AnimInstance = GetAnimInstance();
    return AnimInstance && AnimInstance->Montage_IsPlaying(MoveMontageInfo.Montage);
}

void UROPMoveMontageComponent::OnTurnEnded()
{
    if (UMotionWarpingComponent* MotionWarpingComp = GetMotionWarpingComponent(); MotionWarpingComp && !TurnWarpTargetName.IsNone())
    {
        MotionWarpingComp->RemoveWarpTarget(TurnWarpTargetName);
    }
    TurnWarpTargetName = NAME_None;

    if (const UWorld* World = GetWorld())
    {
        LastTurnEndTime = World->GetTimeSeconds();
    }
}

float UROPMoveMontageComponent::GetTimeSinceLastTurn() const
{
    if (CurrentType == EROPLocomotionMontageType::Turn)
    {
        return 0.f;
    }

    const UWorld* World = GetWorld();
    if (!World || LastTurnEndTime < 0.0)
    {
        return TNumericLimits<float>::Max();
    }
    return static_cast<float>(World->GetTimeSeconds() - LastTurnEndTime);
}

bool UROPMoveMontageComponent::JumpMoveMontageToSection(FName SectionKey)
{
    if (!HasAuthority() || !IsMoveMontagePlaying() || SectionKey.IsNone())
    {
        return false;
    }

    UAnimInstance* AnimInstance = GetAnimInstance();
    UAnimMontage* Montage = MoveMontageInfo.Montage;

    /* 섹션 키 없으면 실패 */
    if (!AnimInstance || Montage->GetSectionIndex(SectionKey) == INDEX_NONE)
    {
        return false;
    }

    /* 서버에서 섹션 점프 */
    AnimInstance->Montage_JumpToSection(SectionKey, Montage);
    MoveMontageInfo.OpeningSection = SectionKey;

    if (AActor* Owner = GetOwner())
    {
        Owner->ForceNetUpdate();
    }

    return true;
}

void UROPMoveMontageComponent::OnRep_MoveMontageInfo(const FROPMoveMontageRepInfo& OldInfo)
{
    /* 이전 몽타주가 바뀌었거나 없어졌으면 멈추고, 새 몽타주가 있으면 재생 */
    if (OldInfo.Montage && OldInfo.Montage != MoveMontageInfo.Montage)
    {
        StopMoveMontageLocal(OldInfo.Montage, OldInfo.StopBlendOutTime);
    }
    if (MoveMontageInfo.Montage)
    {
        if (!ApplyMoveMontage(MoveMontageInfo))
        {
            return;
        }
        // 섹션 점프. (섹션이름이 비지 않았을 때와 섹션 이름이 같은데 몽타주 변경됏을때, 섹션 이름이 다를 떄)
        if (!MoveMontageInfo.OpeningSection.IsNone()
            && (OldInfo.Montage != MoveMontageInfo.Montage
            || OldInfo.OpeningSection != MoveMontageInfo.OpeningSection))
        {
            if (UAnimInstance* AnimInstance = GetAnimInstance())
            {
                AnimInstance->Montage_JumpToSection(MoveMontageInfo.OpeningSection, MoveMontageInfo.Montage);
            }
        }
    }

}

bool UROPMoveMontageComponent::ApplyMoveMontage(const FROPMoveMontageRepInfo& Info)
{
    UAnimInstance* AnimInstance = GetAnimInstance();
    if (!AnimInstance || !Info.Montage)
    {
        return false;
    }

    /* 이미 재생 중이면 처음부터 다시 틀지 않고 속도만 맞춘다 */
    if (AnimInstance->Montage_IsPlaying(Info.Montage))
    {
        AnimInstance->Montage_SetPlayRate(Info.Montage, Info.PlayRate);
        return true;
    }

    if (AnimInstance->Montage_Play(Info.Montage, Info.PlayRate) <= 0.f)
    {
        return false;
    }
    

    /* 끊김은 서버만 감지한다 (클라이언트는 서버가 정보를 비우면 따라서 멈춤) */
    if (HasAuthority())
    {
        FOnMontageBlendingOutStarted BlendingOut = FOnMontageBlendingOutStarted::CreateUObject(this, &UROPMoveMontageComponent::OnMoveMontageBlendingOut);
        AnimInstance->Montage_SetBlendingOutDelegate(BlendingOut, Info.Montage);
    }
    return true;
}

void UROPMoveMontageComponent::StopMoveMontageLocal(const UAnimMontage* Montage, float BlendOutTime)
{
    UAnimInstance* AnimInstance = GetAnimInstance();
    if (!AnimInstance || !Montage || !AnimInstance->Montage_IsPlaying(Montage))
    {
        return;
    }

    /* 스스로 멈추는 것이므로 끊김 델리게이트가 불리지 않게 먼저 푼다 (PlayMontageAndWait::StopPlayingMontage와 같음) */
    if (FAnimMontageInstance* MontageInstance = AnimInstance->GetActiveInstanceForMontage(Montage))
    {
        MontageInstance->OnMontageBlendingOutStarted.Unbind();
    }

    if (BlendOutTime >= 0.f)
    {
        AnimInstance->Montage_Stop(BlendOutTime, Montage);
    }
    else
    {
        AnimInstance->Montage_StopWithBlendOut(Montage->GetBlendOutArgs(), Montage);
    }
}

void UROPMoveMontageComponent::OnMoveMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted)
{
    if (!HasAuthority() || Montage != MoveMontageInfo.Montage)
    {
        return;
    }

    /* 끊겼든 끝났든 몽타주는 더 이상 없다 -> 클라이언트에도 비운 값을 보낸다 (턴이었으면 워핑 대상 제거) */
    const EROPLocomotionMontageType OldType = CurrentType;
    MoveMontageInfo.Reset();
    CurrentType = EROPLocomotionMontageType::None;
    if (OldType == EROPLocomotionMontageType::Turn)
    {
        OnTurnEnded();
    }
    if (AActor* Owner = GetOwner())
    {
        Owner->ForceNetUpdate();
    }

    FSimpleDelegate Callback = InterruptedDelegate;
    InterruptedDelegate.Unbind();
    if (bInterrupted)
    {
        Callback.ExecuteIfBound();
    }
}

UAnimInstance* UROPMoveMontageComponent::GetAnimInstance() const
{
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    USkeletalMeshComponent* CharacterMeshComp = Character ? Character->GetMesh() : nullptr;
    return CharacterMeshComp ? CharacterMeshComp->GetAnimInstance() : nullptr;
}

UMotionWarpingComponent* UROPMoveMontageComponent::GetMotionWarpingComponent() const
{
    return UROPGameplayFunctionLibrary::GetMotionWarpingComponent(GetOwner());
}

bool UROPMoveMontageComponent::HasAuthority() const
{
    const AActor* Owner = GetOwner();
    return Owner && Owner->HasAuthority();
}
#pragma endregion

// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGameplayFunctionLibrary.h"
#include <Camera/ROPPlayerCameraManager.h>
#include <Character/ROPCharacterBase.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Player/State/ROPPlayerState.h>
#include <Player/Controller/ROPPlayerController.h>
#include <Player/HUD/ROPHUD.h>
#include <GameFramework/PlayerState.h>
#include <GameFramework/Pawn.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Game/State/ROPGameStateBase.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include <Data/Coop/ROPCoopRules.h>
#include <Engine/Engine.h>
#include <Components/SkeletalMeshComponent.h>
#include <Animation/AnimInstance.h>
#include <Animation/AnimMontage.h>
#include <Animation/AnimNotifies/AnimNotify.h>
#include <Animation/ActiveMontageInstanceScope.h>
#include <Item/Subsystem/ROPItemSubsystem.h>
#include <Item/Data/ROPItemData.h>
#include <Item/Data/Property/ROPItemProperty.h>
#include <Engine/GameInstance.h>

UROPCharacterMovementComponent* UROPGameplayFunctionLibrary::GetCharacterMovementComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPCharacterBase* BaseCharacter = Cast<AROPCharacterBase>(Actor))
    {
        return BaseCharacter->GetCharacterMovement<UROPCharacterMovementComponent>();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPCharacterBase* BaseCharacter = Controller->GetPawn<AROPCharacterBase>())
        {
            return BaseCharacter->GetCharacterMovement<UROPCharacterMovementComponent>();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPCharacterBase* BaseCharacter = PlayerState->GetPawn<AROPCharacterBase>())
        {
            return BaseCharacter->GetCharacterMovement<UROPCharacterMovementComponent>();
        }
    }

    return nullptr;
}

UMotionWarpingComponent* UROPGameplayFunctionLibrary::GetMotionWarpingComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPCharacterBase* BaseCharacter = Cast<AROPCharacterBase>(Actor))
    {
        return BaseCharacter->GetMotionWarpingComponent();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPCharacterBase* BaseCharacter = Controller->GetPawn<AROPCharacterBase>())
        {
            return BaseCharacter->GetMotionWarpingComponent();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPCharacterBase* BaseCharacter = PlayerState->GetPawn<AROPCharacterBase>())
        {
            return BaseCharacter->GetMotionWarpingComponent();
        }
    }

    return nullptr;
}

UROPEquipmentActorComponent* UROPGameplayFunctionLibrary::GetEquipmentActorComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPCharacterBase* BaseCharacter = Cast<AROPCharacterBase>(Actor))
    {
        return BaseCharacter->GetEquipmentActorComponent();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPCharacterBase* BaseCharacter = Controller->GetPawn<AROPCharacterBase>())
        {
            return BaseCharacter->GetEquipmentActorComponent();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPCharacterBase* BaseCharacter = PlayerState->GetPawn<AROPCharacterBase>())
        {
            return BaseCharacter->GetEquipmentActorComponent();
        }
    }

    return nullptr;
}

const FROPItemProperty_Weapon* UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(const AActor* Actor)
{
    const UROPEquipmentActorComponent* Equipment = GetEquipmentActorComponent(Actor);
    const UGameInstance* GameInstance = Actor ? Actor->GetGameInstance() : nullptr;
    const UROPItemSubsystem* ItemSubsystem = GameInstance ? GameInstance->GetSubsystem<UROPItemSubsystem>() : nullptr;
    if (nullptr == Equipment || nullptr == ItemSubsystem)
    {
        return nullptr;
    }

    const UROPItemData* ItemData = ItemSubsystem->GetItemData(Equipment->GetEquipmentItemId(ROPGameplayTags::Item_EquipmentSlots_Weapons));
    return ItemData ? ItemData->GetItemProperty<FROPItemProperty_Weapon>() : nullptr;
}

const FROPItemProperty_LegionArm* UROPGameplayFunctionLibrary::GetEquippedLegionArmProperty(const AActor* Actor)
{
    const UROPEquipmentActorComponent* Equipment = GetEquipmentActorComponent(Actor);
    const UGameInstance* GameInstance = Actor ? Actor->GetGameInstance() : nullptr;
    const UROPItemSubsystem* ItemSubsystem = GameInstance ? GameInstance->GetSubsystem<UROPItemSubsystem>() : nullptr;
    if (nullptr == Equipment || nullptr == ItemSubsystem)
    {
        return nullptr;
    }

    const UROPItemData* ItemData = ItemSubsystem->GetItemData(Equipment->GetEquipmentItemId(ROPGameplayTags::Item_EquipmentSlots_LegionArm));
    return ItemData ? ItemData->GetItemProperty<FROPItemProperty_LegionArm>() : nullptr;
}

const FROPItemProperty_WeaponInfo* UROPGameplayFunctionLibrary::GetEquippedWeaponInfo(const AActor* Actor)
{
    const UROPEquipmentActorComponent* Equipment = GetEquipmentActorComponent(Actor);
    const UGameInstance* GameInstance = Actor ? Actor->GetGameInstance() : nullptr;
    const UROPItemSubsystem* ItemSubsystem = GameInstance ? GameInstance->GetSubsystem<UROPItemSubsystem>() : nullptr;
    if (nullptr == Equipment || nullptr == ItemSubsystem)
    {
        return nullptr;
    }

    const UROPItemData* ItemData = ItemSubsystem->GetItemData(Equipment->GetEquipmentItemId(ROPGameplayTags::Item_EquipmentSlots_Weapons));
    return ItemData ? ItemData->GetItemProperty<FROPItemProperty_WeaponInfo>() : nullptr;
}

UROPActionGroupComponent* UROPGameplayFunctionLibrary::GetActionGroupComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPCharacterBase* BaseCharacter = Cast<AROPCharacterBase>(Actor))
    {
        return BaseCharacter->GetActionGroupComponent();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPCharacterBase* BaseCharacter = Controller->GetPawn<AROPCharacterBase>())
        {
            return BaseCharacter->GetActionGroupComponent();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPCharacterBase* BaseCharacter = PlayerState->GetPawn<AROPCharacterBase>())
        {
            return BaseCharacter->GetActionGroupComponent();
        }
    }

    return nullptr;
}

int32 UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(const FAnimNotifyEventReference& EventReference)
{
    const UE::Anim::FAnimNotifyMontageInstanceContext* MontageContext = EventReference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
    return MontageContext ? MontageContext->MontageInstanceID : INDEX_NONE;
}

bool UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(const USkeletalMeshComponent* MeshComp, const FAnimNotifyEventReference& EventReference)
{
    /* 몽타주가 낸 노티파이에만 몽타주 인스턴스 ID가 실려 온다 */
    const UE::Anim::FAnimNotifyMontageInstanceContext* MontageContext = EventReference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
    if (!MontageContext)
    {
        return true;
    }

    UAnimInstance* AnimInstance = MeshComp ? MeshComp->GetAnimInstance() : nullptr;
    const FAnimMontageInstance* MontageInstance = AnimInstance ? AnimInstance->GetMontageInstanceForID(MontageContext->MontageInstanceID) : nullptr;

    if (!MontageInstance || !MontageInstance->IsValid())
    {
        return false;
    }

    /* 블렌드 아웃 중이 아니면 진행 중 */
    if (MontageInstance->IsActive())
    {
        return true;
    }

    /* 블렌드 아웃 중 : 같은 슬롯 그룹에서 새로 재생된 몽타주에 밀려난 재생만 거른다.
       끝까지 재생돼 스스로 블렌드 아웃 중인 재생은 진행 중으로 본다. 블렌드 아웃 구간 안에서 시작하는 구간
       (길이가 짧은 대시 몽타주의 공격 / 회피 구간 등)도 알려야 하기 때문이다.
       (엔진은 재생이 끊긴 것인지를 밖에서 알 수 있게 해 주지 않아, 그 자리를 차지한 다른 재생이 있는지로 판단한다) */
    const FName GroupName = MontageInstance->Montage->GetGroupName();
    for (const FAnimMontageInstance* OtherInstance : AnimInstance->MontageInstances)
    {
        if (OtherInstance && OtherInstance != MontageInstance && OtherInstance->IsActive() &&
            OtherInstance->Montage && OtherInstance->Montage->GetGroupName() == GroupName)
        {
            return false;
        }
    }

    return true;
}

UROPDefenseWindowComponent* UROPGameplayFunctionLibrary::GetDefenseWindowComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPCharacterBase* BaseCharacter = Cast<AROPCharacterBase>(Actor))
    {
        return BaseCharacter->GetDefenseWindowComponent();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPCharacterBase* BaseCharacter = Controller->GetPawn<AROPCharacterBase>())
        {
            return BaseCharacter->GetDefenseWindowComponent();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPCharacterBase* BaseCharacter = PlayerState->GetPawn<AROPCharacterBase>())
        {
            return BaseCharacter->GetDefenseWindowComponent();
        }
    }

    return nullptr;
}

UROPInventoryManagerComponent* UROPGameplayFunctionLibrary::GetInventoryManagerComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // PlayerState를 직접 전달한 경우
    if (const AROPPlayerState* PlayerState = Cast<AROPPlayerState>(Actor))
    {
        return PlayerState->GetInventoryManagerComponent();
    }

    // Character/Pawn을 전달한 경우
    if (const APawn* Pawn = Cast<APawn>(Actor))
    {
        if (const AROPPlayerState* PlayerState = Pawn->GetPlayerState<AROPPlayerState>())
        {
            return PlayerState->GetInventoryManagerComponent();
        }
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPPlayerState* PlayerState = Controller->GetPlayerState<AROPPlayerState>())
        {
            return PlayerState->GetInventoryManagerComponent();
        }
    }

    return nullptr;
}

UROPMoveMontageComponent* UROPGameplayFunctionLibrary::GetMoveMontageComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPMonsterBase* MonsterBase = Cast<AROPMonsterBase>(Actor))
    {
        return MonsterBase->GetMoveMontageComponent();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPMonsterBase* MonsterBase = Controller->GetPawn<AROPMonsterBase>())
        {
            return MonsterBase->GetMoveMontageComponent();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPMonsterBase* MonsterBase = PlayerState->GetPawn<AROPMonsterBase>())
        {
            return MonsterBase->GetMoveMontageComponent();
        }
    }

    return nullptr;
}

UROPTargetLockComponent* UROPGameplayFunctionLibrary::GetTargetLockComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPPlayerCharacter* PlayerCharacter = Cast<AROPPlayerCharacter>(Actor))
    {
        return PlayerCharacter->GetTargetLockComponent();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPPlayerCharacter* PlayerCharacter = Controller->GetPawn<AROPPlayerCharacter>())
        {
            return PlayerCharacter->GetTargetLockComponent();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPPlayerCharacter* PlayerCharacter = PlayerState->GetPawn<AROPPlayerCharacter>())
        {
            return PlayerCharacter->GetTargetLockComponent();
        }
    }

    return nullptr;
}

UROPSpringArmComponent* UROPGameplayFunctionLibrary::GetSpringArmComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPPlayerCharacter* PlayerCharacter = Cast<AROPPlayerCharacter>(Actor))
    {
        return PlayerCharacter->GetSpringArmComponent();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPPlayerCharacter* PlayerCharacter = Controller->GetPawn<AROPPlayerCharacter>())
        {
            return PlayerCharacter->GetSpringArmComponent();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPPlayerCharacter* PlayerCharacter = PlayerState->GetPawn<AROPPlayerCharacter>())
        {
            return PlayerCharacter->GetSpringArmComponent();
        }
    }

    return nullptr;
}

UROPMaterialVaryingComponent* UROPGameplayFunctionLibrary::GetMaterialVaryingComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPCharacterBase* Character = Cast<AROPCharacterBase>(Actor))
    {
        return Character->GetMaterialVaryingComponent();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPCharacterBase* Character = Controller->GetPawn<AROPCharacterBase>())
        {
            return Character->GetMaterialVaryingComponent();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPCharacterBase* Character = PlayerState->GetPawn<AROPCharacterBase>())
        {
            return Character->GetMaterialVaryingComponent();
        }
    }

    return nullptr;
}

UROPMonsterSkillComponent* UROPGameplayFunctionLibrary::GetMonsterSkillComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPMonsterBase* MonsterBase = Cast<AROPMonsterBase>(Actor))
    {
        return MonsterBase->GetMonsterSkillComponent();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPMonsterBase* MonsterBase = Controller->GetPawn<AROPMonsterBase>())
        {
            return MonsterBase->GetMonsterSkillComponent();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPMonsterBase* MonsterBase = PlayerState->GetPawn<AROPMonsterBase>())
        {
            return MonsterBase->GetMonsterSkillComponent();
        }
    }

    return nullptr;
}

UROPInputComponent* UROPGameplayFunctionLibrary::GetInputComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Controller를 전달한 경우
    if (const AROPPlayerController* Controller = Cast<AROPPlayerController>(Actor))
    {
        return Controller->GetInputComponent();
    }

    // Character/Pawn을 전달한 경우
    if (const AROPCharacterBase* CharacterBase = Cast<AROPCharacterBase>(Actor))
    {
        if (const AROPPlayerController* Controller = CharacterBase->GetController<AROPPlayerController>())
        {
            return Controller->GetInputComponent();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPPlayerController* Controller = Cast<AROPPlayerController>(PlayerState->GetOwningController()))
        {
            return Controller->GetInputComponent();
        }
    }

    return nullptr;
}

AROPHUD* UROPGameplayFunctionLibrary::GetROPHUD(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // PlayerController를 전달한 경우
    if (const APlayerController* Controller = Cast<APlayerController>(Actor))
    {
        return Controller->GetHUD<AROPHUD>();
    }

    // Character/Pawn을 전달한 경우
    if (const APawn* Pawn = Cast<APawn>(Actor))
    {
        if (const APlayerController* Controller = Pawn->GetController<APlayerController>())
        {
            return Controller->GetHUD<AROPHUD>();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const APlayerController* Controller = PlayerState->GetPlayerController())
        {
            return Controller->GetHUD<AROPHUD>();
        }
    }

    return nullptr;
}

AROPPlayerCameraManager* UROPGameplayFunctionLibrary::GetROPPlayerCameraManager(const AActor* Actor)
{
    const APlayerController* Controller = Cast<APlayerController>(Actor);

    // Character/Pawn을 전달한 경우
    if (const APawn* Pawn = Cast<APawn>(Actor))
    {
        Controller = Pawn->GetController<APlayerController>();
    }

    return Controller && Controller->IsLocalController() ? Cast<AROPPlayerCameraManager>(Controller->PlayerCameraManager) : nullptr;
}

bool UROPGameplayFunctionLibrary::IsDownedOrDead(const AActor* Actor)
{
    if (!Actor)
    {
        return false;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPCharacterBase* CharacterBase = Cast<AROPCharacterBase>(Actor))
    {
        return CharacterBase->IsDownedOrDead();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        const AROPCharacterBase* CharacterBase = Controller->GetPawn<AROPCharacterBase>();
        return CharacterBase && CharacterBase->IsDownedOrDead();
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        const AROPCharacterBase* CharacterBase = PlayerState->GetPawn<AROPCharacterBase>();
        return CharacterBase && CharacterBase->IsDownedOrDead();
    }

    return false;
}

UROPInteractorComponent* UROPGameplayFunctionLibrary::GetInteractorComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPPlayerCharacter* PlayerCharacter = Cast<AROPPlayerCharacter>(Actor))
    {
        return PlayerCharacter->GetInteractorComponent();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPPlayerCharacter* PlayerCharacter = Controller->GetPawn<AROPPlayerCharacter>())
        {
            return PlayerCharacter->GetInteractorComponent();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPPlayerCharacter* PlayerCharacter = PlayerState->GetPawn<AROPPlayerCharacter>())
        {
            return PlayerCharacter->GetInteractorComponent();
        }
    }

    return nullptr;
}

UROPHeadTagComponent* UROPGameplayFunctionLibrary::GetHeadTagComponent(const AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }

    // Character/Pawn을 전달한 경우
    if (const AROPMonsterBase* MonsterBase = Cast<AROPMonsterBase>(Actor))
    {
        return MonsterBase->GetHeadTagComponent();
    }

    // Controller를 전달한 경우
    if (const AController* Controller = Cast<AController>(Actor))
    {
        if (const AROPMonsterBase* MonsterBase = Controller->GetPawn<AROPMonsterBase>())
        {
            return MonsterBase->GetHeadTagComponent();
        }
    }

    // PlayerState를 전달한 경우
    if (const APlayerState* PlayerState = Cast<APlayerState>(Actor))
    {
        if (const AROPMonsterBase* MonsterBase = PlayerState->GetPawn<AROPMonsterBase>())
        {
            return MonsterBase->GetHeadTagComponent();
        }
    }

    return nullptr;
}

FGameplayTag UROPGameplayFunctionLibrary::ResolveFallDirection(const AActor* Target, const AActor* Instigator)
{
    if (!Target || !Instigator)
    {
        return ROPGameplayTags::State_FallDirection_Front;
    }

    /* 가해자가 PlayerState라면(플레이어 공격) 그 폰의 위치를 쓴다 */
    const AActor* InstigatorActor = Instigator;
    if (const APlayerState* InstigatorPlayerState = Cast<APlayerState>(Instigator))
    {
        if (const APawn* InstigatorPawn = InstigatorPlayerState->GetPawn())
        {
            InstigatorActor = InstigatorPawn;
        }
    }

    const FVector ToInstigator = (InstigatorActor->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();

    /* 가해자 위치가 대상과 같으면(자기 자신 등) 정면으로 본다 */
    if (ToInstigator.IsNearlyZero())
    {
        return ROPGameplayTags::State_FallDirection_Front;
    }

    return FVector::DotProduct(Target->GetActorForwardVector().GetSafeNormal2D(), ToInstigator) >= 0.f
        ? ROPGameplayTags::State_FallDirection_Front
        : ROPGameplayTags::State_FallDirection_Back;
}

FName UROPGameplayFunctionLibrary::MakeDirectionalActionName(const FName& BaseName, const FGameplayTag& InFallDirection)
{
    const TCHAR* Suffix = InFallDirection.MatchesTagExact(ROPGameplayTags::State_FallDirection_Back) ? TEXT("_B") : TEXT("_F");
    return FName(*(BaseName.ToString() + Suffix));
}

AROPGameStateBase* UROPGameplayFunctionLibrary::GetROPGameState(const UObject* WorldContextObject)
{
    const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
    return World ? World->GetGameState<AROPGameStateBase>() : nullptr;
}

bool UROPGameplayFunctionLibrary::CanPayReviveCost(const UObject* WorldContextObject, bool bSelfRevive)
{
    const AROPGSInGame* InGameState = GetROPGameState<AROPGSInGame>(WorldContextObject);
    if (!InGameState)
    {
        /* 소생 게이지 체계가 없는 맵(개발용 맵 등) : 비용 없이 소생할 수 있다. 출시 빌드에서는 허용하지 않는다 */
#if UE_BUILD_SHIPPING
        return false;
#else
        return true;
#endif
    }

    const UROPCoopRules* Rules = InGameState->GetCoopRules();
    return InGameState->IsRevivePhase() && InGameState->CanAffordRevive(bSelfRevive ? Rules->SelfReviveCost : Rules->AllyReviveCost);
}

bool UROPGameplayFunctionLibrary::TryPayReviveCost(const UObject* WorldContextObject, bool bSelfRevive)
{
    AROPGSInGame* InGameState = GetROPGameState<AROPGSInGame>(WorldContextObject);
    if (!InGameState)
    {
        /* CanPayReviveCost와 같은 규칙 : 낼 게이지가 없는 맵에서는 그냥 통과 */
#if UE_BUILD_SHIPPING
        return false;
#else
        return true;
#endif
    }

    const UROPCoopRules* Rules = InGameState->GetCoopRules();
    return InGameState->IsRevivePhase() && InGameState->TryConsumeReviveGauge(bSelfRevive ? Rules->SelfReviveCost : Rules->AllyReviveCost);
}

bool UROPGameplayFunctionLibrary::IsTargetInRange(const FVector& SelfLocation, const FRotator& SelfRotation, const FVector& TargetLocation,
                                                  float DistanceMin, float DistanceMax, float AngleStart, float AngleEnd)
{
    const FVector ToTarget2D = FVector(TargetLocation.X - SelfLocation.X, TargetLocation.Y - SelfLocation.Y, 0.f);
    const float Distance = ToTarget2D.Size();
    if (Distance < DistanceMin)
    {
        return false;
    }

    if (DistanceMax > 0.f && Distance > DistanceMax)
    {
        return false;
    }

    const float Start = FMath::Fmod(AngleStart, 360.f);
    const float End = FMath::Fmod(AngleEnd, 360.f);
    if (FMath::IsNearlyEqual(Start, End))
    {
        return true;
    }

    /* Yaw 차이 (-180~180, 양수 = 오른쪽 = 시계 방향) -> 0~360 */
    const float DeltaYaw = FMath::FindDeltaAngleDegrees(SelfRotation.Yaw, ToTarget2D.Rotation().Yaw);
    const float ClockwiseAngle = DeltaYaw < 0.f ? DeltaYaw + 360.f : DeltaYaw;

    /* Start에서 시계 방향으로 End까지 (0도를 넘어가는 범위 포함) */
    return Start < End
        ? (ClockwiseAngle >= Start && ClockwiseAngle <= End)
        : (ClockwiseAngle >= Start || ClockwiseAngle <= End);
}

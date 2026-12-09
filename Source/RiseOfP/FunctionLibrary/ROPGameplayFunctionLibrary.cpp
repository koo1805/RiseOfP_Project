// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGameplayFunctionLibrary.h"
#include <Character/ROPCharacterBase.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Player/State/ROPPlayerState.h>
#include <Player/Controller/ROPPlayerController.h>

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

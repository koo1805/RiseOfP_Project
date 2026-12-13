// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Kismet/BlueprintFunctionLibrary.h>
#include <GameplayTagContainer.h>
#include "ROPGameplayFunctionLibrary.generated.h"

class UROPCharacterMovementComponent;
class UROPEquipmentActorComponent;
class UROPActionGroupComponent;
class UROPInventoryManagerComponent;
class UMotionWarpingComponent;
class UROPMoveMontageComponent;
class UROPTargetLockComponent;
class UROPInputComponent;
class UROPInteractorComponent;
class AROPGameStateBase;
class AROPHUD;

/**
 * 게임플레이 시스템에서 공통으로 사용하는 유틸리티 함수 라이브러리
 */
UCLASS()
class RISEOFP_API UROPGameplayFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
public:
    /* Pawn, Controller, PlayerState등의 참조관계에서 CharacterMovementComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPCharacterMovementComponent* GetCharacterMovementComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 MotionWarpingComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UMotionWarpingComponent* GetMotionWarpingComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 EquipmentActorComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPEquipmentActorComponent* GetEquipmentActorComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 ActionGroupComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPActionGroupComponent* GetActionGroupComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 InventoryComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPInventoryManagerComponent* GetInventoryManagerComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 MoveMontageComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPMoveMontageComponent* GetMoveMontageComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 TargetLockComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPTargetLockComponent* GetTargetLockComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 MonsterSkillComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPMonsterSkillComponent* GetMonsterSkillComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 InputComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPInputComponent* GetInputComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 캐릭터를 찾아 기절(State.Downed) 또는 사망(State.Dead) 상태인지 반환. 캐릭터가 없으면 false */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static bool IsDownedOrDead(const AActor* Actor);

    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPInteractorComponent* GetInteractorComponent(const AActor* Actor);

    /**
     * PlayerController, Pawn, PlayerState의 참조관계에서 게임 플레이 HUD(AROPHUD)를 찾아서 반환.
     * HUD는 로컬 플레이어 컨트롤러에만 있으므로, 조작 중인 머신이 아니면(서버의 원격 플레이어, 다른 클라이언트의 캐릭터) nullptr
     */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static AROPHUD* GetROPHUD(const AActor* Actor);

    /**
     * 가해자가 대상의 앞(앞쪽 반원)에 있으면 State.FallDirection.Front, 뒤에 있으면 Back.
     * 가해자가 없거나 위치가 같으면 Front. 가해자가 PlayerState면 그 폰의 위치를 쓴다.
     * (체력 소진·사망·소생 어빌리티가 앞/뒤 몽타주를 고를 때 사용)
     */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary|Direction")
    static FGameplayTag ResolveFallDirection(const AActor* Target, const AActor* Instigator);

    /* 동작 이름에 방향 접미사를 붙인다 (Front = _F, Back = _B). 예: Hit_Dead + Back → Hit_Dead_B */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary|Direction")
    static FName MakeDirectionalActionName(const FName& BaseName, const FGameplayTag& InFallDirection);

    /* UObject Context로부터 GameState 반환. 월드나 GameState가 없거나 ROP GameState가 아니면 nullptr */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary|Game", meta = (WorldContext = "WorldContextObject"))
    static AROPGameStateBase* GetROPGameState(const UObject* WorldContextObject);

    /* C++ 전용 : 원하는 GameState 타입으로 반환 (예: GetROPGameState<AROPGSInGame>(this)). 타입이 다르면 nullptr */
    template <typename T>
    static T* GetROPGameState(const UObject* WorldContextObject)
    {
        return Cast<T>(GetROPGameState(WorldContextObject));
    }
};

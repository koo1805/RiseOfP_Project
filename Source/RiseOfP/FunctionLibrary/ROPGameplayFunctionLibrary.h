// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Kismet/BlueprintFunctionLibrary.h>
#include <GameplayTagContainer.h>
#include "ROPGameplayFunctionLibrary.generated.h"

class UROPCharacterMovementComponent;
class UROPEquipmentActorComponent;
class UROPActionGroupComponent;
class UROPDefenseWindowComponent;
class UROPInventoryManagerComponent;
class UMotionWarpingComponent;
class UROPMoveMontageComponent;
class UROPTargetLockComponent;
class UROPSpringArmComponent;
class UROPMaterialVaryingComponent;
class UROPInputComponent;
class UROPInteractorComponent;
class UROPHeadTagComponent;
class AROPGameStateBase;
class AROPHUD;
class AROPPlayerCameraManager;
class USkeletalMeshComponent;
struct FAnimNotifyEventReference;
struct FROPItemProperty_Weapon;
struct FROPItemProperty_WeaponInfo;
struct FROPItemProperty_LegionArm;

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

    /* 지금 든 무기(Weapons 슬롯)의 무기 속성. 무기가 없거나 아이템 데이터가 아직 로드되지 않았으면 nullptr (C++ 전용) */
    static const FROPItemProperty_Weapon* GetEquippedWeaponProperty(const AActor* Actor);

    /* 지금 든 무기의 정보 속성 (가드 감소율 등). 없으면 nullptr (C++ 전용) */
    static const FROPItemProperty_WeaponInfo* GetEquippedWeaponInfo(const AActor* Actor);

    /* 지금 장착한 리전암의 속성 (동작 데이터, 공격력). 없거나 아이템 데이터가 아직 로드되지 않았으면 nullptr (C++ 전용) */
    static const FROPItemProperty_LegionArm* GetEquippedLegionArmProperty(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 ActionGroupComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPActionGroupComponent* GetActionGroupComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 DefenseWindowComponent(방어 구간 기록, 서버 전용 데이터)를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPDefenseWindowComponent* GetDefenseWindowComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 InventoryComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPInventoryManagerComponent* GetInventoryManagerComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 MoveMontageComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPMoveMontageComponent* GetMoveMontageComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 TargetLockComponent를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPTargetLockComponent* GetTargetLockComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 플레이어 카메라 스프링 암을 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPSpringArmComponent* GetSpringArmComponent(const AActor* Actor);

    /* Pawn, Controller, PlayerState등의 참조관계에서 머티리얼 연출 컴포넌트를 찾아서 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPMaterialVaryingComponent* GetMaterialVaryingComponent(const AActor* Actor);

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

    /* HeadTag(머리 위 HUD바) 컴포넌트 반환 */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static UROPHeadTagComponent* GetHeadTagComponent(const AActor* Actor);

    /**
     * PlayerController, Pawn, PlayerState의 참조관계에서 게임 플레이 HUD(AROPHUD)를 찾아서 반환.
     * HUD는 로컬 플레이어 컨트롤러에만 있으므로, 조작 중인 머신이 아니면(서버의 원격 플레이어, 다른 클라이언트의 캐릭터) nullptr
     */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static AROPHUD* GetROPHUD(const AActor* Actor);

    /**
     * Pawn, Controller에서 카메라 매니저를 찾아서 반환 (연출 카메라, 화면 흔들림)
     * 화면은 조작 중인 머신에만 있으므로, 그 머신이 아니면(서버의 원격 플레이어, 다른 클라이언트의 캐릭터) nullptr
     */
    UFUNCTION(BlueprintPure, Category = "ROP|FunctionLibrary")
    static AROPPlayerCameraManager* GetROPPlayerCameraManager(const AActor* Actor);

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

    /**
     * C++ 전용 : 구간 노티파이를 낸 몽타주 재생(인스턴스)이 아직 진행 중인지.
     * 같은 슬롯 그룹의 다른 몽타주에 밀려나 블렌드 아웃 중이거나 이미 없어진 재생이면 false.
     * 몽타주가 낸 노티파이가 아니면(시퀀스 등) true.
     * 끝까지 재생돼 스스로 블렌드 아웃 중인 재생은 true (블렌드 아웃 구간 안에서 시작하는 구간도 알린다).
     *
     * 구간의 시작 / 끝을 GameplayEvent로 알리는 노티파이(입력 구간, 방어 구간, 회복 정지 구간)가 보내기 전에 확인한다.
     * 같은 몽타주를 이전 재생이 블렌드 아웃 중일 때 다시 재생하면, 이전 재생의 구간 끝이 새 재생의 구간 시작보다
     * 늦게 온다. 받는 쪽은 몽타주로만 구분하므로 이것을 걸러 두지 않으면 새 재생의 구간이 닫힌다.
     * (끊긴 재생의 구간 끝은 알리지 않는다. 받는 쪽은 어빌리티가 끝나거나 다음 동작으로 넘어갈 때 구간 상태를 스스로 비운다)
     */
    static bool IsNotifyMontageInstanceActive(const USkeletalMeshComponent* MeshComp, const FAnimNotifyEventReference& EventReference);

    /**
     * 노티파이를 낸 몽타주 인스턴스 ID. 몽타주가 낸 노티파이가 아니면(시퀀스 등) INDEX_NONE.
     * 구간 노티파이의 시작·끝을 짝지을 때 쓴다 (노티파이 객체는 몽타주 에셋에 하나라 모든 캐릭터가 같이 쓰므로,
     * 상태는 받는 쪽이 이 ID로 갖는다. 예: 충돌 끄기, 카메라 지연)
     */
    static int32 GetNotifyMontageInstanceId(const FAnimNotifyEventReference& EventReference);

    /* C++ 전용 : 원하는 GameState 타입으로 반환 (예: GetROPGameState<AROPGSInGame>(this)). 타입이 다르면 nullptr */
    template <typename T>
    static T* GetROPGameState(const UObject* WorldContextObject)
    {
        return Cast<T>(GetROPGameState(WorldContextObject));
    }

    /*
     * C++ 전용 : 소생 비용(공유 소생 게이지)을 낼 수 있는지. 어빌리티 발동 검사용 (모든 머신, 클라이언트는 복제된 값 기준).
     * bSelfRevive : true = 셀프 소생 비용, false = 동료 소생 비용
     *
     * 인게임 GameState(AROPGSInGame)가 있으면 소생 가능한 단계인지와 게이지를 본다.
     * 인게임 GameState가 없는 맵(개발용 맵 등 소생 게이지 체계가 없는 곳)에서는 비용 없이 통과시킨다 (출시 빌드 제외).
     */
    static bool CanPayReviveCost(const UObject* WorldContextObject, bool bSelfRevive);

    /* C++ 전용 : 소생 비용을 실제로 낸다 (서버 전용). 낼 수 없으면 차감하지 않고 false. 규칙은 CanPayReviveCost와 같다 */
    static bool TryPayReviveCost(const UObject* WorldContextObject, bool bSelfRevive);

public:
    /*
     * 대상이 거리·각도 범위 안에 있는지 (몬스터 스킬 사용 범위, 몬스터 콤보 연결 조건이 같이 쓴다).
     * 거리는 수평(cm). DistanceMax가 0이면 최대 거리 제한 없음.
     * 각도는 원작 표기 그대로 Self 기준 시계 모양(도) :
     *
     *                0 (정면)
     *        300             60
     *     270 (왼쪽)        90 (오른쪽)
     *        240            120
     *               180 (뒤)
     *
     * Start에서 출발해 시계 방향(오른쪽으로 도는 방향)으로 End까지가 허용 범위다.
     *  - 300 -> 60  : 300(왼쪽 앞) -> 0(정면) -> 60(오른쪽 앞) = 정면 좌우 60도씩 (앞쪽 120도 부채꼴)
     *  - 300 -> 150 : 300(왼쪽 앞) -> 0 -> 150(오른쪽 뒤쪽) = 왼쪽 60도, 오른쪽 150도까지
     *  - 60 -> 300  : 오른쪽 앞에서 뒤를 돌아 왼쪽 앞까지 = 뒤쪽 240도 (숫자 순서가 다르면 다른 범위)
     * Start와 End가 같으면 방향 제한 없음.
     */
    static bool IsTargetInRange(const FVector& SelfLocation, const FRotator& SelfRotation, const FVector& TargetLocation,
                                float DistanceMin, float DistanceMax, float AngleStart, float AngleEnd);
};

// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include "ROPActionGroupComponent.generated.h"

class UROPActionGroupData;
class UAnimMontage;
class UAnimInstance;

/* 현재 액션 그룹이 바뀌었을 때 */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnActionGroupChanged, const UROPActionGroupData* /* NewActionGroup */);

/**
 * 캐릭터 애니메이션 레이어 및 몽타주 관리 컴포넌트 (캐릭터에 붙인다)
 *
 *  - 기본 그룹 : 무기가 없을 때(맨손) 쓰는 그룹. 몬스터는 이 그룹 하나만 쓰면 된다.
 *  - 공용 그룹 : 상호작용, 아이템 사용처럼 무기와 무관한 동작. 현재 그룹에 없는 동작을 여기서 찾는다.
 *  - 현재 그룹 : SetActionGroup으로 지정한다. 비우면 기본 그룹으로 돌아간다.
 *
 * 복제하지 않는다. 각 머신(서버, 모든 클라이언트)이 복제된 장비 정보를 보고 직접 SetActionGroup을 부른다.
 */
UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class RISEOFP_API UROPActionGroupComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPActionGroupComponent();

#pragma region[Parent Functions Override]
private:
    virtual void BeginPlay() override;
#pragma endregion

#pragma region[Member Functions]
public:
    /*
     * 현재 액션 그룹 지정. nullptr이면 기본 그룹으로 돌아간다.
     * 그룹에 애님 레이어 클래스가 있으면 캐릭터 메시에 연결한다.
     * 레이어 클래스가 없는 그룹이면 기본 그룹의 레이어를 연결하고, 그것도 없으면 레이어는 그대로 둔다.
     */
    void SetActionGroup(const UROPActionGroupData* NewActionGroup);

    /* 동작 이름에 해당하는 몽타주 반환. 현재 그룹에서 찾고, 없으면 공용 그룹에서 찾는다. 없으면 nullptr */
    UFUNCTION(BlueprintPure, Category = "ActionGroup")
    UAnimMontage* GetMontage(const FName& ActionName) const;

    /* 현재 액션 그룹 (지정된 것이 없으면 기본 그룹) */
    UFUNCTION(BlueprintPure, Category = "ActionGroup")
    const UROPActionGroupData* GetCurrentActionGroup() const { return CurrentActionGroup; }

    /* 무기를 넣고 있는 동안 쓰는 액션 그룹. 지정하지 않았으면 nullptr */
    const UROPActionGroupData* GetSheathedActionGroup() const { return SheathedActionGroup; }

private:
    /* 소유 캐릭터 메시에 애님 레이어 연결 */
    void LinkAnimLayer(TSubclassOf<UAnimInstance> AnimLayerClass);
#pragma endregion

public:
    /* 현재 액션 그룹이 바뀌었을 때 */
    FROPOnActionGroupChanged OnActionGroupChanged;

private:
    /* 현재 연결해 둔 애님 레이어 클래스 (같은 레이어를 다시 연결하지 않기 위함) */
    UPROPERTY(Transient)
    TSubclassOf<UAnimInstance> LinkedAnimLayerClass;

    /* 현재 액션 그룹 */
    UPROPERTY(VisibleInstanceOnly, Transient, Category = "ActionGroup")
    TObjectPtr<const UROPActionGroupData> CurrentActionGroup = nullptr;

private:
    /* 공용 몽타주 (무기와 무관한 동작. 현재 그룹에 없는 동작을 여기서 찾는다) */
    UPROPERTY(EditDefaultsOnly, Category = "ActionGroup")
    TMap<FName, TObjectPtr<UAnimMontage>> CommonMontages;

    /* 기본 액션 그룹 (무기가 없을 때) */
    UPROPERTY(EditDefaultsOnly, Category = "ActionGroup")
    TObjectPtr<UROPActionGroupData> DefaultActionGroup = nullptr;

    /* 무기를 넣고 있는 동안(비무장 구역)의 액션 그룹 */
    UPROPERTY(EditDefaultsOnly, Category = "ActionGroup")
    TObjectPtr<UROPActionGroupData> SheathedActionGroup = nullptr;
};

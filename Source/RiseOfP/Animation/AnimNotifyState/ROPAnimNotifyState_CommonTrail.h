// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotifyState.h>
#include "ROPAnimNotifyState_CommonTrail.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class USceneComponent;

/* 원작 ELMeshSelectionType. 원작 기본값(직렬화 안 됨)의 이름은 모른다 → Weapon(주 무기 = 오른손)으로 둔다 */
UENUM(BlueprintType)
enum class EROPMeshSelectionType : uint8
{
    Weapon,
    Weapon_R,
    Weapon_L,
    Character,
    Body,
    SlaveArm,
};

/* 원작 ELTrailConditionType: 무기 날 종류·상태에 따라 궤적을 고른다 */
UENUM(BlueprintType)
enum class EROPTrailConditionType : uint8
{
    Normal,
    Knife,
    Blunt,
    Frenzy,
};

/*
 * 무기 궤적 노티파이. 원작 LAnimNotifyState_CommonTrail 대응 (MeshSelectionType + TrailList).
 * 원작은 캐스케이드 애님 트레일(무기 메시의 소켓 두 개 사이를 잇는 띠)인데, 여기서는 같은 이름·경로의 나이아가라
 * 리본 시스템을 무기 위치에 붙인다(구간 끝에서 Deactivate → 남은 띠는 수명대로 사라짐).
 * 붙일 곳: ① 소유 액터의 컴포넌트 중 태그 ROPWeapon_R / ROPWeapon_L 이 있는 것(무기 메시가 생기면 이 태그를 준다),
 * ② 없으면 캐릭터 메시의 무기 소켓(BN_Weapon_R_Real 등, 처음 발견되는 것), ③ SocketNameOverride가 있으면 그것.
 * 어느 궤적을 고르는지(Knife/Blunt/Frenzy) 판정은 무기 시스템이 없어 Condition 값(기본 Normal)으로만 한다.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Common Trail (ROP)"))
class RISEOFP_API UROPAnimNotifyState_CommonTrail : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    virtual FString GetNotifyName_Implementation() const override;
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

    /* 궤적을 붙일 컴포넌트와 소켓을 찾는다 */
    static USceneComponent* ResolveTarget(USkeletalMeshComponent* MeshComp, EROPMeshSelectionType Type, FName Override, FName& OutSocket);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trail")
    EROPMeshSelectionType MeshSelectionType = EROPMeshSelectionType::Weapon;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trail")
    TMap<EROPTrailConditionType, TObjectPtr<UNiagaraSystem>> TrailList;

    /* 원작에 없음: 고를 궤적 종류 (무기 시스템이 생기면 무기에서 읽는다) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trail|ROP")
    EROPTrailConditionType Condition = EROPTrailConditionType::Normal;

    /* 원작에 없음: 붙일 소켓을 직접 지정 (비우면 자동) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trail|ROP")
    FName SocketNameOverride;

private:
    mutable TMap<TWeakObjectPtr<USkeletalMeshComponent>, TArray<TWeakObjectPtr<UNiagaraComponent>>> Active;
};

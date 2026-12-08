// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <AnimNotifyState_TimedNiagaraEffect.h>
#include "ROPAnimNotifyState_TimedNiagaraEffect.generated.h"

class UFXSystemComponent;

/*
 * 구간 나이아가라 노티파이. 원작 LAnimNotifyState_TimedNiagaraEffect 대응.
 * 엔진 Timed Niagara Effect(Template, SocketName, LocationOffset, RotationOffset, Scale, bDestroyAtEnd)에
 * 원작 필드를 더한다: 노티파이별 User 파라미터 덮어쓰기(ApplyVariableFloat / ApplyVariableVector3), bAttached(false면
 * 시작 위치에 남김), 절대 회전, Enabled, 무기 파손 조건(목록만 보관).
 * 예: 알레키노 핏기둥 노티파이 8개는 각자 StartPosition / EndPostion / X_S ... 를 넣는다.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Timed Niagara Effect (ROP)"))
class RISEOFP_API UROPAnimNotifyState_TimedNiagaraEffect : public UAnimNotifyState_TimedNiagaraEffect
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_TimedNiagaraEffect(const FObjectInitializer& ObjectInitializer);

    virtual FString GetNotifyName_Implementation() const override;
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

protected:
    virtual UFXSystemComponent* SpawnEffect(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation) const override;

public:
    /* 원작 Enabled: false면 생성하지 않는다 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NiagaraSystem|ROP")
    bool bEnabled = true;

    /* 원작 bAttached: false면 소켓에 붙이지 않고 시작 시점의 위치·회전에 남긴다 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NiagaraSystem|ROP")
    bool bAttached = true;

    /* 원작 ApplyVariableFloat: 나이아가라 User 실수 덮어쓰기 ("User." 없이) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NiagaraSystem|ROP")
    TMap<FName, float> ApplyVariableFloat;

    /* 원작 ApplyVariableVector3: 나이아가라 User 벡터 덮어쓰기 (예: StartPosition, EndPostion) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NiagaraSystem|ROP")
    TMap<FName, FVector> ApplyVariableVector3;

    /* 원작 UseAbsoluteRotation: RotationOffset을 월드 회전으로 쓴다 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NiagaraSystem|ROP")
    bool bUseAbsoluteRotation = false;

    /* 원작 EnableWhenWeaponInListBroken / DisableWhenWeaponInListBroken. 판정 = ROPNiagaraNotify::PassesWeaponBrokenCondition (소유 액터 태그 ROPWeaponBroken_E_R 등) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NiagaraSystem|ROP")
    TArray<FName> EnableWhenWeaponInListBroken;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NiagaraSystem|ROP")
    TArray<FName> DisableWhenWeaponInListBroken;

private:
    /* 붙이지 않은(bAttached=false) 컴포넌트는 메시의 자식이 아니라서 엔진 방식(태그로 자식 검색)으로 못 찾는다 → 메시별로 기억 */
    mutable TMap<TWeakObjectPtr<USkeletalMeshComponent>, TArray<TWeakObjectPtr<UFXSystemComponent>>> Detached;
};

// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <AnimNotify_PlayNiagaraEffect.h>
#include "ROPAnimNotify_PlayNiagaraEffect.generated.h"

/*
 * 나이아가라 한 번 생성 노티파이. 원작 LAnimNotify_PlayNiagaraEffect 대응.
 * 엔진 Play Niagara Particle Effect(Template, SocketName, LocationOffset, RotationOffset, Attached, Scale)에
 * 원작 필드를 더한다: 노티파이별 User 파라미터 덮어쓰기(ApplyVariableFloat / ApplyVariableVector3), 절대 회전,
 * Enabled, 무기 파손 조건(목록만 보관, 무기 시스템이 생기면 판정).
 */
UCLASS(const, hidecategories = Object, collapsecategories, meta = (DisplayName = "Play Niagara Effect (ROP)"))
class RISEOFP_API UROPAnimNotify_PlayNiagaraEffect : public UAnimNotify_PlayNiagaraEffect
{
    GENERATED_BODY()

public:
    virtual FString GetNotifyName_Implementation() const override;
    virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

protected:
    virtual UFXSystemComponent* SpawnEffect(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation) override;

public:
    /* 원작 Enabled: false면 생성하지 않는다 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AnimNotify|ROP")
    bool bEnabled = true;

    /* 원작 ApplyVariableFloat: 나이아가라 User 실수 덮어쓰기 ("User." 없이) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AnimNotify|ROP")
    TMap<FName, float> ApplyVariableFloat;

    /* 원작 ApplyVariableVector3: 나이아가라 User 벡터 덮어쓰기 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AnimNotify|ROP")
    TMap<FName, FVector> ApplyVariableVector3;

    /* 원작 UseAbsoluteRotation: RotationOffset을 소켓 회전이 아닌 월드 회전으로 쓴다 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AnimNotify|ROP")
    bool bUseAbsoluteRotation = false;

    /* 원작 EnableWhenWeaponInListBroken / DisableWhenWeaponInListBroken (ELWeaponAttachPointType: E_R, E_L ...). 판정 = ROPNiagaraNotify::PassesWeaponBrokenCondition (소유 액터 태그 ROPWeaponBroken_E_R 등) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AnimNotify|ROP")
    TArray<FName> EnableWhenWeaponInListBroken;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AnimNotify|ROP")
    TArray<FName> DisableWhenWeaponInListBroken;
};

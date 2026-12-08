// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotify.h>
#include <Data/Surface/ROPSurfaceEnums.h>
#include "ROPAnimNotify_FootStep.generated.h"

/*
 * 발소리 노티파이. 원작 LAnimNotify_FootStep 대응(BoneName, EventName, VolumeModifier).
 * 본 위치에서 아래로 트레이스 → 바닥 피직스 머티리얼의 표면 → 표면 사운드 테이블(UROPSurfaceSettings)에서 사운드를 골라 재생한다.
 * 행의 bUseCurve가 켜져 있으면 VolumeCurve(입력 = 캐릭터 속도)를 볼륨에 곱한다.
 */
UCLASS(meta = (DisplayName = "FootStep (ROP)"))
class RISEOFP_API UROPAnimNotify_FootStep : public UAnimNotify
{
    GENERATED_BODY()

public:
    UROPAnimNotify_FootStep();

    virtual FString GetNotifyName_Implementation() const override;
    virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

public:
    /* 트레이스를 시작할 본(비어 있으면 메시 위치) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FootStep")
    FName BoneName;

    /* 표면 사운드 테이블의 이벤트 이름 (원작 EventName_Sound) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FootStep")
    FName EventName = TEXT("fs_pinocchio");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FootStep")
    float VolumeModifier = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FootStep")
    EROPCharacterSoundType CharacterSoundType = EROPCharacterSoundType::None;

    /* 본 위치 기준 트레이스 시작 높이 / 아래로 내려갈 거리(cm) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FootStep|Trace")
    float TraceUp = 30.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FootStep|Trace")
    float TraceDown = 80.f;

#if WITH_EDITORONLY_DATA
    /* 디버그: 트레이스와 결과 표면을 화면에 그린다 */
    UPROPERTY(EditAnywhere, Category = "FootStep|Debug")
    bool bDrawDebug = false;
#endif
};

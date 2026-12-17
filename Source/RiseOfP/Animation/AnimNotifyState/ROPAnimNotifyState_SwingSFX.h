// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <Animation/Defines/ROPSwingSoundTypes.h>
#include "ROPAnimNotifyState_SwingSFX.generated.h"

/*  휘두름 소리 구간 (원작 LAnimNotifyState_Swing_SFX)

    원작은 노티파이에 동작 종류(MotionType)만 두고, 무기별 표(SwingSFXTable)에서 소리를 골랐다.
    여기서는 캐릭터의 지금 액션 그룹(무기별 에셋)의 SwingSounds 표에서 고른다 → 무기를 바꾸면 소리도 바뀐다.

    - 구간이 시작할 때 한 번 재생한다 (원작이 구간 동안 무엇을 했는지는 데이터에 없음)
    - 굵기(Weight)는 원작 노티파이에 없다 → 노티파이마다 지정 (원작에서 굵기를 고르는 규칙은 C++ 로직이라 모름)
    - 데디케이티드 서버에서는 재생하지 않는다
    - 끊겼거나 블렌드 아웃 중인 재생에서는 내지 않는다 (콤보로 넘어간 뒤 이전 동작의 소리가 나지 않게)
 */
UCLASS(meta = (DisplayName = "Swing SFX (ROP)"))
class RISEOFP_API UROPAnimNotifyState_SwingSFX : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_SwingSFX();

    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

public:
    /* 원작 MotionType */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SwingSFX")
    EROPSkillMotionType MotionType = EROPSkillMotionType::Swing;

    /* 표의 어느 굵기를 쓸지 (원작에 없는 값) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SwingSFX")
    EROPSwingSoundWeight Weight = EROPSwingSoundWeight::Medium;

    /* 소리를 붙일 메시 소켓(본). 메시에 없으면 메시 원점 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SwingSFX")
    FName AttachName = TEXT("BN_Weapon_R");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SwingSFX")
    float VolumeMultiplier = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SwingSFX")
    float PitchMultiplier = 1.f;
};

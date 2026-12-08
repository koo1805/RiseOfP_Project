// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <Components/AudioComponent.h>
#include "ROPAnimNotifyState_PlayLoopSound.generated.h"

class USoundBase;

/* 원작 FadeIn / FadeOut 구조체 (bUseFade, FadeDuration, FadeVolumeLevel, FadeCurve) */
USTRUCT(BlueprintType)
struct FROPLoopSoundFade
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fade")
    bool bUseFade = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fade", meta = (ClampMin = "0.0"))
    float FadeDuration = 0.f;

    /* 페이드 인에서만 쓴다 (도달 볼륨) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fade", meta = (ClampMin = "0.0"))
    float FadeVolumeLevel = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fade")
    EAudioFaderCurve FadeCurve = EAudioFaderCurve::Linear;
};

/*
 * 구간 반복음 노티파이. 원작 LAnimNotifyState_PlayLoopSound 대응 (알레키노 82건, 피노 182건).
 * 구간 시작에 소리를 틀고(페이드 인), 구간 끝에 멈춘다(페이드 아웃). 반복 여부는 사운드 큐가 정한다.
 * bFollow면 AttachName 소켓에 붙어 따라가고, 아니면 시작 시점의 소켓 위치에 둔다.
 * 원작 로직이 없어 bPlayFadeInWhenAttached의 뜻은 모른다(값만 보관).
 */
UCLASS(Blueprintable, meta = (DisplayName = "Play Loop Sound (ROP)"))
class RISEOFP_API UROPAnimNotifyState_PlayLoopSound : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    virtual FString GetNotifyName_Implementation() const override;
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
    TObjectPtr<USoundBase> Sound;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
    float VolumeMultiplier = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
    float PitchMultiplier = 1.f;

    /* 원작 bFollow: 소켓에 붙어 따라간다 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
    bool bFollow = false;

    /* 원작 AttachName: 메시의 소켓·본 이름 (예: SD_Wing_R, SD_SK_Weapon_L) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
    FName AttachName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
    FROPLoopSoundFade FadeIn;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
    FROPLoopSoundFade FadeOut;

    /* 원작 값 보관용 (동작 미상) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
    bool bPlayFadeInWhenAttached = false;

    /* 원작 무기 파손 조건. 판정 = ROPNiagaraNotify::PassesWeaponBrokenCondition */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
    TArray<FName> EnableWhenWeaponInListBroken;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
    TArray<FName> DisableWhenWeaponInListBroken;

private:
    mutable TMap<TWeakObjectPtr<USkeletalMeshComponent>, TArray<TWeakObjectPtr<UAudioComponent>>> Active;
};

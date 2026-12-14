// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Subsystems/WorldSubsystem.h>
#include "ROPBGMSubsystem.generated.h"

class USoundBase;
class UAudioComponent;

/**
 * 배경 음악(BGM) 재생 담당 (월드 서브시스템, 클라이언트 전용)
 *
 * - 맵마다 새로 생기고 맵이 바뀌면 같이 정리된다 (맵 이동 중에는 로딩 화면이 덮는다).
 * - 데디케이티드 서버에는 만들지 않는다. 음악은 각 클라이언트가 자기 화면에서만 튼다
 *   (보스 페이즈 음악 등은 서버가 복제한 상태를 보고 각 클라이언트가 PlayBGM을 부른다).
 * - 곡은 한 번에 하나. 다른 곡을 틀면 이전 곡은 페이드 아웃하며 넘어간다(크로스페이드).
 */
UCLASS()
class RISEOFP_API UROPBGMSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    static UROPBGMSubsystem* Get(const UObject* WorldContextObject);

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Deinitialize() override;

public:
    /* Sound를 튼다. 이미 같은 곡을 틀고 있으면 무시. 틀던 곡은 FadeOutTime 동안 사라진다 */
    UFUNCTION(BlueprintCallable, Category = "BGM")
    void PlayBGM(USoundBase* Sound, float FadeInTime = 0.f, float FadeOutTime = 1.f);

    /* 지금 곡을 FadeOutTime 동안 줄이며 끈다 */
    UFUNCTION(BlueprintCallable, Category = "BGM")
    void StopBGM(float FadeOutTime = 1.f);

    UFUNCTION(BlueprintPure, Category = "BGM")
    USoundBase* GetCurrentBGM() const { return CurrentSound; }

private:
    UPROPERTY(Transient)
    TObjectPtr<USoundBase> CurrentSound;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> CurrentComponent;
};

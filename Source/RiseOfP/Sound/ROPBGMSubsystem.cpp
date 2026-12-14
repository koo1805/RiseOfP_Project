// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPBGMSubsystem.h"
#include <Components/AudioComponent.h>
#include <Engine/World.h>
#include <Kismet/GameplayStatics.h>
#include <Sound/SoundBase.h>

UROPBGMSubsystem* UROPBGMSubsystem::Get(const UObject* WorldContextObject)
{
    const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
    return World ? World->GetSubsystem<UROPBGMSubsystem>() : nullptr;
}

bool UROPBGMSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    if (!Super::ShouldCreateSubsystem(Outer))
    {
        return false;
    }

    /* 게임 월드(PIE 포함)에서만, 데디케이티드 서버 제외 */
    const UWorld* World = Cast<UWorld>(Outer);
    return World && World->IsGameWorld() && World->GetNetMode() != NM_DedicatedServer;
}

void UROPBGMSubsystem::Deinitialize()
{
    if (CurrentComponent)
    {
        CurrentComponent->Stop();
    }
    CurrentComponent = nullptr;
    CurrentSound = nullptr;

    Super::Deinitialize();
}

void UROPBGMSubsystem::PlayBGM(USoundBase* Sound, float FadeInTime, float FadeOutTime)
{
    if (!Sound)
    {
        StopBGM(FadeOutTime);
        return;
    }

    if (Sound == CurrentSound && CurrentComponent && CurrentComponent->IsPlaying())
    {
        return;
    }

    StopBGM(FadeOutTime);

    /* 맵이 바뀌면 월드와 함께 정리된다 (bPersistAcrossLevelTransition = false), 끝나면 스스로 정리 (bAutoDestroy) */
    CurrentComponent = UGameplayStatics::CreateSound2D(this, Sound, 1.f, 1.f, 0.f, nullptr, false, true);
    if (!CurrentComponent)
    {
        return;
    }

    CurrentSound = Sound;
    CurrentComponent->FadeIn(FadeInTime);
}

void UROPBGMSubsystem::StopBGM(float FadeOutTime)
{
    if (CurrentComponent && CurrentComponent->IsPlaying())
    {
        if (FadeOutTime > 0.f)
        {
            /* 다 줄어들면 스스로 멈추고 정리된다 (CreateSound2D의 bAutoDestroy) */
            CurrentComponent->FadeOut(FadeOutTime, 0.f);
        }
        else
        {
            CurrentComponent->Stop();
        }
    }

    CurrentComponent = nullptr;
    CurrentSound = nullptr;
}

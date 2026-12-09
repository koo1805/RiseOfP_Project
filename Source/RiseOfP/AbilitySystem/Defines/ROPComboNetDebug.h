// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <HAL/IConsoleManager.h>
#include <Animation/AnimInstance.h>
#include <Animation/AnimMontage.h>
#include <Components/SkeletalMeshComponent.h>
#include <GameFramework/Character.h>
#include <GameFramework/CharacterMovementComponent.h>

/**
 * 임시 측정용 (2026-12-08) : 지연 환경에서 서버 / 클라이언트의 콤보 몽타주 시각이 얼마나 어긋나는지 재기 위한 로그 도우미.
 * 콘솔 변수 ROP.Debug.ComboNet 1 로 켠다. (변수 등록은 ROPAbilityTask_AdvanceCombo.cpp)
 * 원인을 찾으면 이 파일과 ROP_COMBO_NET_LOG 호출을 지운다.
 */
namespace ROPComboNetDebug
{
    inline bool IsEnabled()
    {
        const IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.ComboNet"));
        return CVar && CVar->GetInt() != 0;
    }

    /**
     * "[S|C] W=월드 시각 MT=이동 시각 Mon=몽타주 Pos=위치 RM=루트 모션 중"
     * MT : 클라이언트 = 마지막으로 만든 이동의 시각, 서버 = 마지막으로 처리한 클라이언트 이동의 시각.
     *      같은 시계(클라이언트 이동 시각)라서 서버와 클라이언트 로그를 이 값으로 나란히 놓고 비교할 수 있다.
     */
    inline FString Describe(const AActor* Avatar)
    {
        const ACharacter* Character = Cast<ACharacter>(Avatar);
        if (!Character)
        {
            return TEXT("[?]");
        }

        const bool bServer = Character->HasAuthority();
        const UWorld* World = Character->GetWorld();

        float MoveTime = -1.f;
        if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
        {
            if (bServer)
            {
                if (MoveComp->HasPredictionData_Server())
                {
                    MoveTime = MoveComp->GetPredictionData_Server_Character()->CurrentClientTimeStamp;
                }
            }
            else if (MoveComp->HasPredictionData_Client())
            {
                MoveTime = MoveComp->GetPredictionData_Client_Character()->CurrentTimeStamp;
            }
        }

        FString MontageName = TEXT("None");
        float MontagePos = -1.f;
        if (const USkeletalMeshComponent* Mesh = Character->GetMesh())
        {
            if (const UAnimInstance* AnimInstance = Mesh->GetAnimInstance())
            {
                if (const UAnimMontage* Montage = AnimInstance->GetCurrentActiveMontage())
                {
                    MontageName = Montage->GetName();
                    MontagePos = AnimInstance->Montage_GetPosition(Montage);
                }
            }
        }

        return FString::Printf(TEXT("[%s] W=%.3f MT=%.3f Mon=%s Pos=%.3f RM=%d"),
            bServer ? TEXT("S") : TEXT("C"),
            World ? World->GetTimeSeconds() : -1.f,
            MoveTime,
            *MontageName,
            MontagePos,
            Character->IsPlayingRootMotion() ? 1 : 0);
    }
}

/* 플레이어가 조종하는 캐릭터만 찍는다 (몬스터 공격은 제외) */
#define ROP_COMBO_NET_LOG(Avatar, Format, ...) \
    if (ROPComboNetDebug::IsEnabled() && Cast<APawn>(Avatar) && Cast<APawn>(Avatar)->IsPlayerControlled()) \
    { \
        UE_LOG(LogROPAbility, Log, TEXT("ComboNet %s | ") Format, *ROPComboNetDebug::Describe(Avatar), ##__VA_ARGS__); \
    }

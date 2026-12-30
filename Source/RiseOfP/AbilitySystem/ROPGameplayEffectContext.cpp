// Fill out your copyright notice in the Description page of Project Settings.

#include "AbilitySystem/ROPGameplayEffectContext.h"

const FROPGameplayEffectContext* FROPGameplayEffectContext::Get(const FGameplayEffectContextHandle& Handle)
{
    const FGameplayEffectContext* Context = Handle.Get();
    if (nullptr == Context || false == Context->GetScriptStruct()->IsChildOf(FROPGameplayEffectContext::StaticStruct()))
    {
        return nullptr;
    }

    return static_cast<const FROPGameplayEffectContext*>(Context);
}

FROPGameplayEffectContext* FROPGameplayEffectContext::Get(FGameplayEffectContextHandle& Handle)
{
    FGameplayEffectContext* Context = Handle.Get();
    if (nullptr == Context || false == Context->GetScriptStruct()->IsChildOf(FROPGameplayEffectContext::StaticStruct()))
    {
        return nullptr;
    }

    return static_cast<FROPGameplayEffectContext*>(Context);
}

FGameplayEffectContext* FROPGameplayEffectContext::Duplicate() const
{
    FROPGameplayEffectContext* NewContext = new FROPGameplayEffectContext();
    *NewContext = *this;

    /* 엔진 기본 구현과 같다 : 히트 결과는 공유하지 않고 따로 복사한다 */
    if (GetHitResult())
    {
        NewContext->AddHitResult(*GetHitResult(), true);
    }

    return NewContext;
}

bool FROPGameplayEffectContext::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
    FGameplayEffectContext::NetSerialize(Ar, Map, bOutSuccess);

    /* 우리 값 : 있는 것만 보낸다 (1비트로 유무를 먼저) */
    uint8 bHasSkillHitRowName = (Ar.IsSaving() && false == SkillHitRowName.IsNone()) ? 1 : 0;
    Ar.SerializeBits(&bHasSkillHitRowName, 1);

    if (bHasSkillHitRowName)
    {
        Ar << SkillHitRowName;
    }
    else if (Ar.IsLoading())
    {
        SkillHitRowName = NAME_None;
    }

    /* 피격 FX 각도 : 1도 단위 (-360 ~ 360) */
    int16 HitFxAngleDegrees = static_cast<int16>(FMath::Clamp(FMath::RoundToInt32(HitFxAngle), -360, 360));
    uint8 bHasHitFxAngle = (Ar.IsSaving() && 0 != HitFxAngleDegrees) ? 1 : 0;
    Ar.SerializeBits(&bHasHitFxAngle, 1);

    if (bHasHitFxAngle)
    {
        Ar << HitFxAngleDegrees;

        if (Ar.IsLoading())
        {
            HitFxAngle = static_cast<float>(HitFxAngleDegrees);
        }
    }
    else if (Ar.IsLoading())
    {
        HitFxAngle = 0.0f;
    }

    uint8 bHasHitReact =(Ar.IsSaving() && EROPHitMotionType::None != HitReactMotion) ? 1 : 0;
    Ar.SerializeBits(&bHasHitReact, 1);

    if (bHasHitReact)
    {
        uint8 Motion = static_cast<uint8>(HitReactMotion);
        uint8 Direction = static_cast<uint8>(HitReactDirection);
        uint16 Milliseconds = static_cast<uint16>(FMath::Clamp(FMath::RoundToInt32(HitReactDuration * 1000.0f), 0, 10000));
        uint16 KnockbackPermille = static_cast<uint16>(FMath::Clamp(FMath::RoundToInt32(HitReactKnockbackScale * 1000.0f), 0, 10000));

        Ar << Motion;
        Ar << Direction;
        Ar << Milliseconds;
        Ar << KnockbackPermille;

        if (Ar.IsLoading())
        {
            HitReactMotion = static_cast<EROPHitMotionType>(Motion);
            HitReactDirection = static_cast<ELOPDirection>(Direction);
            HitReactDuration = Milliseconds * 0.001f;
            HitReactKnockbackScale = KnockbackPermille * 0.001f;
        }

        /* 따로 밀어내는 이동 : 있을 때만 보낸다 (1cm / 1밀리초 단위, 높이는 쓰지 않음) */
        uint8 bHasKnockback = (Ar.IsSaving() && false == HitReactKnockback.IsNearlyZero()) ? 1 : 0;
        Ar.SerializeBits(&bHasKnockback, 1);

        if (bHasKnockback)
        {
            int16 KnockbackX = static_cast<int16>(FMath::Clamp(FMath::RoundToInt32(HitReactKnockback.X), -30000, 30000));
            int16 KnockbackY = static_cast<int16>(FMath::Clamp(FMath::RoundToInt32(HitReactKnockback.Y), -30000, 30000));
            uint16 KnockbackMilliseconds = static_cast<uint16>(FMath::Clamp(FMath::RoundToInt32(HitReactKnockbackDuration * 1000.0f), 0, 10000));

            Ar << KnockbackX;
            Ar << KnockbackY;
            Ar << KnockbackMilliseconds;

            if (Ar.IsLoading())
            {
                HitReactKnockback = FVector(KnockbackX, KnockbackY, 0.0);
                HitReactKnockbackDuration = KnockbackMilliseconds * 0.001f;
            }
        }
        else if (Ar.IsLoading())
        {
            HitReactKnockback = FVector::ZeroVector;
            HitReactKnockbackDuration = 0.0f;
        }
    }
    else if (Ar.IsLoading())
    {
        HitReactMotion = EROPHitMotionType::None;
        HitReactDirection = ELOPDirection::Front;
        HitReactDuration = 0.0f;
        HitReactKnockbackScale = 1.0f;
        HitReactKnockback = FVector::ZeroVector;
        HitReactKnockbackDuration = 0.0f;
    }

    bOutSuccess = true;
    return true;
}

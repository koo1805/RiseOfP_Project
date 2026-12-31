// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include <Data/MaterialVarying/ROPMaterialVaryingData.h>
#include "ROPMaterialVaryingComponent.generated.h"

class UMaterialInstanceDynamic;
class UMeshComponent;
class USkeletalMeshComponent;

/* 재생 중인 머티리얼 연출 하나 */
USTRUCT()
struct FROPMaterialVaryingPlayback
{
    GENERATED_BODY()

public:
    /* 출처 : 몽타주 인스턴스 ID + 노티파이 객체 (같은 재생 안의 같은 노티파이를 가리킨다) */
    int32 SourceId = INDEX_NONE;

    UPROPERTY()
    TObjectPtr<const UObject> SourceObject;

    UPROPERTY()
    TObjectPtr<const UROPMaterialVaryingData> Data;

    /* 값을 넣을 동적 머티리얼 인스턴스들 (메시가 사라지면 같이 무효가 된다) */
    TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Materials;

    /* 시작부터 흐른 시간(초), 커브 전체 길이(초, 시간 배율 적용 전) */
    float Elapsed = 0.f;
    float CurveLength = 0.f;

    bool bReverse = false;

    /* 구간이 끝날 때 건드린 값을 즉시 원래 값으로 되돌릴지 */
    bool bCleanOnEnd = false;

    /* 구간이 끝났는지 (끝난 뒤에는 커브를 끝까지 재생하고 사라진다) */
    bool bReleased = false;

    /* 끊겨서 원래 값으로 돌아가는 중인지, 그 경과 시간 */
    bool bFadingOut = false;
    float FadeElapsed = 0.f;
};

/*
 * 캐릭터 머티리얼 연출 재생 컴포넌트 (원작 LAnimNotifyState_MaterialVarying + LMaterialVarying)
 *
 * Material Varying (ROP) 노티파이가 구간 시작에 Play, 끝에 Stop을 부른다.
 * 재생 중인 항목이 있을 때만 틱하며, 매 틱 경과 시간으로 커브를 읽어 대상 메시의 동적 머티리얼 인스턴스에 이름으로 값을 넣는다.
 *
 *  - 같은 파라미터를 여러 항목이 건드리면 나중에 시작한 항목이 이긴다.
 *  - 구간이 정상으로 끝나면 커브를 끝까지 재생하고 마지막 값을 남긴다 (bCleanOnEnd면 즉시 원래 값으로).
 *  - 몽타주가 끊겨 끝나면 InterruptFadeTime 동안 원래 값으로 돌아간다.
 *  - 순수 연출 : 복제하지 않고 몽타주가 재생되는 각 머신이 따로 처리한다. 데디케이티드 서버에서는 아무것도 하지 않는다.
 *
 * 한 번 만든 동적 머티리얼 인스턴스는 메시에 그대로 둔다 (값이 기본값이면 원래 머티리얼과 똑같이 보인다).
 */
UCLASS(ClassGroup = (Character), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPMaterialVaryingComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPMaterialVaryingComponent();

public:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

public:
    /**
     * 연출 시작.
     * @param CalledMesh    노티파이가 불린 메시 (본체 몸 메시 또는 분신 메시)
     * @param bCleanOnEnd   구간이 끝날 때 건드린 값을 즉시 원래 값으로 되돌릴지
     * @param bReverse      커브를 거꾸로 재생할지
     */
    void Play(int32 SourceId, const UObject* SourceObject, const UROPMaterialVaryingData* Data, USkeletalMeshComponent* CalledMesh,
        EROPMaterialVaryingTarget Target, bool bCleanOnEnd, bool bReverse);

    /* 연출 구간 끝. bInterrupted : 몽타주가 끊겨서 끝났는지. 시작하지 않은 출처면 아무 일도 없다 */
    void Stop(int32 SourceId, const UObject* SourceObject, bool bInterrupted);

    /* 구간이 끝난 뒤 남아 있는 마지막 값(다 흩어진 몸 등)을 원래 값으로 되돌린다. 재생 중인 연출은 그대로 둔다 */
    void ClearRemainingValues();

private:
    /* 대상 종류에 맞는 메시 컴포넌트들을 모은다 */
    void ResolveTargetMeshes(USkeletalMeshComponent* CalledMesh, EROPMaterialVaryingTarget Target, TArray<UMeshComponent*>& OutMeshes) const;

    /* 메시들의 슬롯 중 Data의 파라미터를 가진 머티리얼을 동적 인스턴스로 바꿔 모은다 */
    void GatherMaterials(const TArray<UMeshComponent*>& Meshes, const UROPMaterialVaryingData& Data, TArray<TWeakObjectPtr<UMaterialInstanceDynamic>>& OutMaterials) const;

    /* 그 항목의 지금 값을 머티리얼에 넣는다. RestoreAlpha : 0 = 커브 값, 1 = 원래 값 */
    void ApplyPlayback(const FROPMaterialVaryingPlayback& Playback, float RestoreAlpha) const;

    static bool HasAnyParameter(const UMaterialInterface& Material, const UROPMaterialVaryingData& Data);
    static float GetCurveLength(const UROPMaterialVaryingData& Data);

public:
    /* 몽타주가 끊겼을 때 원래 값으로 돌아가는 데 걸리는 시간(초) */
    UPROPERTY(EditDefaultsOnly, Category = "MaterialVarying", meta = (ClampMin = "0.0"))
    float InterruptFadeTime = 0.15f;

private:
    UPROPERTY(Transient)
    TArray<FROPMaterialVaryingPlayback> Playbacks;

    /* 끝까지 재생하고 마지막 값을 남긴 항목 (노티파이마다 마지막 것 하나). ClearRemainingValues가 되돌린다 */
    UPROPERTY(Transient)
    TArray<FROPMaterialVaryingPlayback> FinishedPlaybacks;
};

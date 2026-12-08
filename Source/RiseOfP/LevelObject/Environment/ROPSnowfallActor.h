// 카메라 주변 눈 내림 (원작 BP_EnvMain의 날씨 나이아가라 대응, 원작 구조 아님).

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/Actor.h>
#include "ROPSnowfallActor.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

/** 눈이 내리지 않는 상자 (월드 기준 중심·회전 + 반 크기, cm). */
USTRUCT(BlueprintType)
struct FROPSnowBlockerBox
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	FTransform Transform;

	/** 반 크기 (cm, Transform 로컬 축 기준). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	FVector Extent = FVector(100.0);
};

/**
 * 로컬 플레이어 카메라를 따라다니며 눈 나이아가라(User.SpawnScale)를 켜고 끈다.
 * - 카메라가 BlockerBoxes(원작 차단 판 BP_RainBlockingVolume* 아래 공간 + LKillPaticlesInVolume) 안이면 생성을 서서히 0으로.
 * - 데디케이티드 서버에서는 컴포넌트를 만들지 않는다(화면이 없음). 레벨에 하나만 두면 된다.
 */
UCLASS()
class RISEOFP_API AROPSnowfallActor : public AActor
{
	GENERATED_BODY()

public:
	AROPSnowfallActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** 눈 나이아가라 (NS_ROP_Snowfall). User.SpawnScale 0..1로 생성량을 조절한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow")
	TObjectPtr<UNiagaraSystem> SnowSystem;

	/** 눈이 내리지 않는 상자 목록 (스크립트로 채움: Scripts/place_snowfall_actor.py). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow")
	TArray<FROPSnowBlockerBox> BlockerBoxes;

	/** 카메라 기준 나이아가라 위치 오프셋 (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow")
	FVector CameraOffset = FVector(0.0, 0.0, 0.0);

	/** SpawnScale이 0 <-> 1로 바뀌는 속도 (초당). 떨어지고 있던 눈도 같은 값으로 투명해진다(FX 알파 × SpawnScale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow")
	float FadeSpeed = 3.0f;

	/** 상자 판정 시 상자를 키우는 여유 (cm, 문턱에서 깜빡임 방지). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow")
	float BlockerMargin = 50.0f;

	/** 카메라 위치가 상자 안인지. */
	UFUNCTION(BlueprintPure, Category = "Snow")
	bool IsInsideBlocker(const FVector& WorldLocation) const;

private:
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SnowComponent;

	float CurrentScale = 1.0f;
};

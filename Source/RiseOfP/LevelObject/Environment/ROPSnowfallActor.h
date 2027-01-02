// 카메라 주변 눈 내림 (원작 BP_EnvMain의 날씨 나이아가라 대응, 원작 구조 아님).

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/Actor.h>
#include "ROPSnowfallActor.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

/**
 * 눈 나이아가라를 로컬 플레이어 카메라 위치로 옮긴다.
 * - 눈송이는 월드에 고정된 격자에서 떨어지고 카메라 주변 범위만 그린다. 범위를 벗어난 눈송이는 반대편에서 나온다.
 * - 지붕·동굴 아래는 눈 머티리얼이 맵의 높이 텍스처로 눈송이마다 가린다 (굽기 : Scripts/bake_snow_height.py).
 * - 데디케이티드 서버에서는 컴포넌트를 만들지 않는다. 레벨에 하나만 두면 된다.
 */
UCLASS()
class RISEOFP_API AROPSnowfallActor : public AActor
{
	GENERATED_BODY()

public:
	AROPSnowfallActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** 눈 나이아가라 (NS_ROP_Snowfall). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow")
	TObjectPtr<UNiagaraSystem> SnowSystem;

private:
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SnowComponent;
};

// 캐릭터가 눈을 밟고 지나간 자리의 기록판 (원작 BP_InfinityDisplacementCapture 대응).

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/Actor.h>
#include "ROPSnowTrailRecorder.generated.h"

class AROPCharacterBase;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMaterialParameterCollection;
class UTextureRenderTarget2D;

/** 눈을 파는 몸의 도형. 뼈 하나의 공, 또는 두 뼈를 잇는 막대. 그 뼈가 없는 캐릭터는 건너뛴다. */
USTRUCT(BlueprintType)
struct FROPSnowTrailShape
{
	GENERATED_BODY()

	/** 도형을 붙일 뼈. 막대면 시작점 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	FName BoneName;

	/** 비우면 공. 이 뼈가 없는 캐릭터도 공으로 처리한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	FName EndBoneName;

	/** 바닥에 남는 자국의 반지름 (cm). 캐릭터 캡슐이 플레이어보다 크면 그만큼 커진다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	float Radius = 8.0f;

	/** 뼈에서 도형 바닥까지의 거리 (cm). 이 바닥이 눈 표면보다 낮은 만큼 파인다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	float BottomOffset = 8.0f;

	/** 켜면 거의 멈춰서 디뎠을 때만 찍는다 (발, 종아리). 내려오며 앞으로 미끄러지는 구간까지 찍혀 발자국이 길어지는 것을 막는다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	bool bOnlyWhenPlanted = false;

	/** 이 뼈에서 BoneName 쪽으로 향하는 방향으로 도형을 더 늘인다 (EndBoneName이 비었을 때). 발끝 관절 앞에는 뼈가 없어서 신발 코를 덮는 데 쓴다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	FName ExtendFromBoneName;

	/** 위 방향으로 늘이는 길이 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	float ExtendLength = 0.0f;
};

/**
 * 플레이어 둘레 AreaSize 구역에서 눈이 눌린 정도(0 = 그대로, 1 = 바닥까지)를 텍스처에 기록한다.
 * - 가까운 캐릭터의 발·종아리·몸통 도형이 지난 프레임부터 움직인 길을 따라 기록하므로 구르거나 쓰러진 자국도 남는다.
 * - 텍스처 좌표는 월드 위치를 AreaSize로 나눈 나머지라 구역이 움직여도 자국은 같은 칸에 남는다. 새로 들어온 칸만 지운다.
 * - 바닥 머티리얼은 TrailTexture와 파라미터 컬렉션(AreaSize, CenterX, CenterY)으로 읽는다.
 * - 각자 화면에서만 계산한다. 데디케이티드 서버에서는 아무것도 하지 않는다. 레벨에 하나만 둔다.
 */
UCLASS()
class RISEOFP_API AROPSnowTrailRecorder : public AActor
{
	GENERATED_BODY()

public:
	AROPSnowTrailRecorder();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	/** 이번 프레임에 찍을 원 하나 */
	struct FStamp
	{
		/** 월드 위치 (cm) */
		FVector2D Location = FVector2D::ZeroVector;

		/** 반지름 (cm) */
		float Radius = 0.0f;

		/** 눌린 정도 (0 = 그대로, 1 = 바닥까지) */
		float Depth = 0.0f;
	};

	/** 기록 구역의 중심으로 삼을 위치 (조작 중인 캐릭터, 없으면 카메라) */
	bool FindCenter(FVector2D& OutCenter) const;

	/** 가까운 캐릭터들이 이번 프레임에 남길 자국을 모은다 */
	void GatherStamps(const FVector2D& Center, TArray<FStamp>& OutStamps);

	/** 캐릭터 한 명의 도형마다, 지난 프레임부터 움직인 길을 원으로 채운다 */
	void GatherCharacterStamps(const AROPCharacterBase& Character, TArray<FStamp>& OutStamps);

	/** 도형이 눈을 누른 깊이 (0~1). 바닥이 없거나 눈 표면 위면 0 */
	float CalcPressDepth(const FVector& ShapeBottom, const AActor& IgnoredActor) const;

	/** 모은 원들을 StampTexture에 그린다 */
	void DrawStamps(const TArray<FStamp>& Stamps);

	/** 기존 기록에 이번 자국을 합쳐 TrailTexture를 갱신한다. FadeAmount = 이번에 메울 양 (0~1) */
	void MergeStamps(const FVector2D& Center, float FadeAmount);

public:
	/** 바닥 머티리얼이 읽는 기록 텍스처 (에셋). Wrap 주소, R 채널 = 눌린 정도 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	TObjectPtr<UTextureRenderTarget2D> TrailTexture;

	/** 바닥 머티리얼에 기록 구역의 크기와 중심을 알려 주는 파라미터 컬렉션 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	TObjectPtr<UMaterialParameterCollection> TrailParameters;

	/** 원 하나를 그리는 머티리얼. 정점 색 R = 눌린 정도, 가장자리는 얕아진다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail|Materials")
	TObjectPtr<UMaterialInterface> StampMaterial;

	/** 기존 기록과 이번 자국 중 깊은 쪽을 고르는 머티리얼. 새로 들어온 칸 지우기와 메워짐도 여기서 한다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail|Materials")
	TObjectPtr<UMaterialInterface> MergeMaterial;

	/** 합친 결과를 TrailTexture로 옮기는 머티리얼 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail|Materials")
	TObjectPtr<UMaterialInterface> CopyMaterial;

	/** 기록 구역 한 변 (cm). 원작 겨울바다 값은 8192. 줄이면 한 칸이 촘촘해지고(6144 = 3 cm) 자국이 남는 거리가 짧아진다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	float AreaSize = 6144.0f;

	/** 이 거리 안의 캐릭터만 기록한다 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	float CharacterRange = 3000.0f;

	/** 발이 바닥에서 이 높이(cm) 안에 있으면 눈을 누른 것으로 본다. 높을수록 얕게 눌린다. 걸을 때 내딛는 발이 바닥 위 10 cm로 스치므로 그보다 작아야 원작처럼 디딘 자리만 찍힌다. 쌓인 눈의 두께와는 별개다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	float SnowDepth = 7.0f;

	/** bOnlyWhenPlanted 도형이 이보다 빠르게 움직이면 찍지 않는다 (cm/s). 달릴 때 디딘 발은 120 이하, 내려오는 발은 300 이상이다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	float PlantedMaxSpeed = 150.0f;

	/** 끝까지 눌린 자국이 다시 메워지는 시간 (초). 0이면 메워지지 않는다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	float RefillTime = 120.0f;

	/** 눈을 파는 도형 목록. 모든 캐릭터가 같이 쓴다 (기본값은 생성자) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Snow Trail")
	TArray<FROPSnowTrailShape> Shapes;

private:
	/** 이번 프레임에 밟은 자국만 그리는 임시 텍스처. 매번 지우고 다시 그린다 */
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> StampTexture;

	/** 기존 기록 + 이번 자국을 합친 결과를 잠시 담는 텍스처. 읽고 있는 TrailTexture에 바로 쓸 수 없어서 필요하다 */
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> MergedTexture;

	/** MergeMaterial에 텍스처와 구역 중심, 메울 양을 넣기 위한 인스턴스 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MergeInstance;

	/** CopyMaterial에 MergedTexture를 넣기 위한 인스턴스 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CopyInstance;

	/** 캐릭터마다 지난 프레임의 도형 위치 (도형 하나에 시작, 끝 두 개) */
	TMap<TWeakObjectPtr<const AROPCharacterBase>, TArray<FVector>> PreviousPoints;

	/** 마지막으로 기록을 갱신했을 때의 구역 중심. 지금 중심과 비교해 새로 들어온 칸을 찾는다 */
	FVector2D LastCenter = FVector2D::ZeroVector;

	/** 마지막으로 메운 뒤 지난 시간 (초). 일정 시간이 모이면 한 번에 메운다 */
	float PendingRefillTime = 0.0f;
};

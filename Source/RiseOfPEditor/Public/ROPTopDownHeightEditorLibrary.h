#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPTopDownHeightEditorLibrary.generated.h"

/**
 * 맵을 위에서 내려다본 가장 높은 면의 높이를 텍스처로 굽는다 (unreal.ROPTopDownHeightEditorLibrary).
 * 눈 머티리얼이 눈송이마다 이 높이와 비교해 지붕·동굴 아래의 눈을 그리지 않는다.
 */
UCLASS()
class RISEOFPEDITOR_API UROPTopDownHeightEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * 열려 있는 에디터 월드를 직교 깊이 캡처로 찍어 높이(m, R16F) 텍스처를 만들거나 덮어쓴다. 저장은 부른 쪽에서 한다.
	 * 텍셀 (ix, iy)의 월드 위치 = MinCorner + (ix + 0.5, iy + 0.5) * (SizeCm / Resolution), ix = X, iy = Y.
	 * 폴리지·반투명·파티클, 게임에서 숨긴 컴포넌트, 이름에 IgnoreNames가 든 메시는 뺀다.
	 * @param CameraZ      찍는 높이 (cm, 맵의 모든 지붕보다 위)
	 * @param FloorZ       이보다 낮은 곳은 이 값으로 (cm)
	 * @param OpenPixels   전선·가지처럼 이 픽셀 수의 두 배보다 얇은 것을 지운다 (0 = 안 함)
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Height")
	static FString BakeTopDownHeight(const FString& TexturePath, FVector2D MinCorner, float SizeCm, int32 Resolution,
		float CameraZ, float FloorZ, const TArray<FString>& IgnoreNames, int32 OpenPixels = 1);

	/** 구운 텍스처에서 월드 위치들의 높이(cm)를 읽는다. 범위 밖은 -1000000. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Height")
	static TArray<float> SampleTopDownHeight(const FString& TexturePath, FVector2D MinCorner, float SizeCm, const TArray<FVector2D>& Points);
};

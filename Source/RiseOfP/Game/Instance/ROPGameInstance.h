// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/GameInstance.h>
#include "ROPGameInstance.generated.h"

class UROPWidgetLoading;
class UTexture2D;

/**
 * 게임 인스턴스.
 * 로딩 화면 설정만 들고 있고, 표시는 UROPLoadingScreenSubsystem이 한다.
 */
UCLASS()
class RISEOFP_API UROPGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
    virtual void Shutdown() override;

    /* 클라이언트 : 서버가 내보낸 이유. 메인 메뉴로 돌아온 뒤 한 번 보여 준다 (맵이 바뀌어도 남아야 해서 여기에 둔다) */
    void SetKickReason(const FText& Reason) { KickReason = Reason; }
    FText TakeKickReason()
    {
        const FText Reason = KickReason;
        KickReason = FText::GetEmpty();
        return Reason;
    }

private:
    FText KickReason;

private:
    /*
     * 종료(Shutdown) 때 이 게임 인스턴스가 쓰던 EOS 온라인 서브시스템을 정리한다. 이 함수는 그 인스턴스 이름(EOS 모듈이 안 올라왔으면 None)을 구한다.
     * 기본 서브시스템이 Null이라 EOS는 처음 쓸 때 늦게 만들어진다 → 엔진 종료 때 EOS SDK(EOSShared 모듈)가 먼저 내려간 뒤
     * OnlineSubsystem 모듈이 EOS를 정리하다 이미 해제된 플랫폼에 접근해 크래시가 났다(FOnlineSubsystemEOS::Shutdown).
     * 게임 인스턴스 종료는 모듈 정리보다 먼저 오므로 여기서 미리 정리한다.
     */
    FName FindEOSInstanceKey() const;

public:
    TSubclassOf<UROPWidgetLoading> GetFirstLoadingScreenWidgetClass() const { return FirstLoadingScreenWidgetClass; }
    TSubclassOf<UROPWidgetLoading> GetLoadingScreenWidgetClass() const { return LoadingScreenWidgetClass; }
    const TArray<TSoftObjectPtr<UTexture2D>>& GetLoadingScreenImages() const { return LoadingScreenImages; }
    const TArray<FText>& GetLoadingScreenTips() const { return LoadingScreenTips; }
    float GetLoadingScreenMinimumDisplayTime() const { return LoadingScreenMinimumDisplayTime; }
    float GetFirstLoadingScreenMinimumDisplayTime() const { return FirstLoadingScreenMinimumDisplayTime; }
    float GetLoadingScreenHoldTime() const { return LoadingScreenHoldTime; }
    int32 GetLoadingScreenZOrder() const { return LoadingScreenZOrder; }

private:
    /* 게임을 켜고 처음 맵을 읽을 때 한 번 쓰는 로딩 위젯 (비우면 LoadingScreenWidgetClass) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading")
    TSubclassOf<UROPWidgetLoading> FirstLoadingScreenWidgetClass;

    /* 그 밖의 모든 로딩 위젯 (UIW_Loading) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading")
    TSubclassOf<UROPWidgetLoading> LoadingScreenWidgetClass;

    /* 로딩 화면 장소 사진 후보 (UROPLoadingScreenSubsystem이 게임 시작 때 미리 읽고, 띄울 때 무작위로 하나를 위젯에 넘김) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading")
    TArray<TSoftObjectPtr<UTexture2D>> LoadingScreenImages;

    /* 로딩 화면 팁 문구 후보 (띄울 때 무작위로 하나). 원작 Loading_Tip_001~127 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading", meta = (MultiLine = "true"))
    TArray<FText> LoadingScreenTips;

    /* 첫 로딩 화면 최소 표시 시간(초). 안내 문구를 읽을 시간 (MoviePlayer 화면부터 세며, 이어지는 뷰포트 화면과 합쳐서 한 번) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading", meta = (ClampMin = "0.0"))
    float FirstLoadingScreenMinimumDisplayTime = 5.0f;

    /* 로딩 화면 최소 표시 시간(초) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading", meta = (ClampMin = "0.0"))
    float LoadingScreenMinimumDisplayTime = 1.0f;

    /* 준비가 끝난 뒤 로딩 화면을 더 유지하는 시간(초). 텍스처 스트리밍 등을 가린다 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading", meta = (ClampMin = "0.0"))
    float LoadingScreenHoldTime = 0.5f;

    /* 뷰포트 ZOrder (HUD보다 위) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading")
    int32 LoadingScreenZOrder = 10000;
};

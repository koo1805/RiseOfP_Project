// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Subsystems/GameInstanceSubsystem.h>
#include <Tickable.h>
#include <Game/Defines/ROPLoadingScreenTypes.h>
#include "ROPLoadingScreenSubsystem.generated.h"

class UROPWidgetLoading;
class SWidget;

/**
 * 로딩 화면 관리 (클라이언트 전용, 데디케이티드 서버에서는 아무것도 하지 않는다).
 *
 * 위젯 두 종류 (UROPGameInstance BP에서 지정)
 *  - 첫 로딩 위젯 : 게임을 켜고 처음 맵을 읽는 동안 한 번
 *  - 로딩 위젯    : 그 밖의 모든 로딩 (원작 UIW_Loading)
 *
 * 표시 방법 두 가지
 *  1. 게임이 멈춘 채 읽는 일반 맵 로드(PreLoadMap ~ PostLoadMap) : MoviePlayer(별도 스레드에서 그림).
 *     MoviePlayer는 에디터(PIE)에서는 꺼져 있다(엔진 IsMoviePlayerEnabled) → Standalone·패키지에서만 보인다.
 *  2. 게임이 돌아가는 동안의 대기 : 게임 뷰포트에 직접 붙인 위젯(AddViewportWidgetContent, 맵이 바뀌어도 남음).
 *     아래 중 하나라도 맞으면 보이고, 모두 풀리면 유지 시간 뒤에 닫는다.
 *      - seamless travel 중
 *      - 클라이언트인데 GameState가 아직 복제되지 않음
 *      - 인게임 단계가 None / WaitingPlayers
 *      - 게임 맵(로비·인게임 GameState)인데 로컬 폰이 아직 없음
 */
UCLASS()
class RISEOFP_API UROPLoadingScreenSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /* FTickableGameObject */
    virtual void Tick(float DeltaTime) override;
    virtual ETickableTickType GetTickableTickType() const override;
    virtual bool IsTickable() const override;
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual bool IsTickableInEditor() const override { return false; }
    virtual UWorld* GetTickableGameObjectWorld() const override;
    virtual TStatId GetStatId() const override;

    UFUNCTION(BlueprintPure, Category = "LoadingScreen")
    bool IsLoadingScreenShown() const { return LoadingWidget != nullptr; }

    UFUNCTION(BlueprintPure, Category = "LoadingScreen")
    EROPLoadingStage GetLoadingStage() const { return CurrentStage; }

    /* 뷰포트 로딩 화면이 닫힌 직후 (게임 화면이 보이기 시작함). 도착 연출이 이때 시작한다 */
    FSimpleMulticastDelegate OnLoadingScreenHidden;

private:
    void HandlePreLoadMap(const FString& MapName);
    void HandlePostLoadMap(UWorld* LoadedWorld);

    /* 일반 맵 로드 : MoviePlayer에 로딩 위젯을 맡긴다 */
    void SetupMoviePlayerLoadingScreen();

    /* 지금 뷰포트 로딩 화면이 필요하면 단계를 돌려준다(필요 없으면 Ready). OutWaitingRatio = 입장 대기 도착 비율 */
    EROPLoadingStage EvaluateStage(float& OutWaitingRatio) const;

    void ShowLoadingScreen();
    void HideLoadingScreen();
    void UpdateProgress(float DeltaTime, EROPLoadingStage Stage, float WaitingRatio);

    /* 첫 로딩이면 첫 로딩 위젯(없으면 일반 위젯), 아니면 일반 위젯 */
    TSubclassOf<UROPWidgetLoading> GetWidgetClassToUse() const;

    /* 아직 첫 로딩이고 첫 로딩 위젯이 지정돼 있으면 true */
    bool IsUsingFirstLoadingScreen() const;

    /* 지금 로딩 화면의 최소 표시 시간 (첫 로딩 / 일반) */
    float GetMinimumDisplayTime() const;

    /* 단계별 진행 바 구간 [Min, Max]. 단계 안에서는 Max 바로 앞까지만 천천히 다가간다. */
    static void GetStageRange(EROPLoadingStage Stage, float WaitingRatio, float& OutMin, float& OutMax);

    /*
     * GameInstance의 장소 사진 후보를 미리 읽어 붙잡아 둔다.
     * 맵 로드 직전(PreLoadMap)에 처음 읽은 텍스처는 렌더 리소스가 준비되기 전에 MoviePlayer 스레드가 그려 사진이 빈칸으로 나왔다(추정).
     */
    void PreloadLoadingImages();

    /* 미리 읽은 사진 중 하나 (없으면 nullptr) */
    UTexture2D* PickLoadingImage() const;

    /* 팁 문구 중 하나 (없으면 빈 문구) */
    FText PickLoadingTip() const;

    /* 위젯에 사진·팁을 골라 넣는다 */
    void InitWidget(UROPWidgetLoading* Widget) const;

private:
    /* 미리 읽은 장소 사진 (GC 방지) */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTexture2D>> PreloadedLoadingImages;

    /* MoviePlayer에 넘긴 로딩 위젯 (로드가 끝날 때까지 살려 둔다) */
    UPROPERTY(Transient)
    TObjectPtr<UROPWidgetLoading> MoviePlayerWidget;

    /* 뷰포트에 붙인 로딩 위젯 */
    UPROPERTY(Transient)
    TObjectPtr<UROPWidgetLoading> LoadingWidget;

    TSharedPtr<SWidget> LoadingSlateWidget;

    

    EROPLoadingStage CurrentStage = EROPLoadingStage::None;
    float DisplayedProgress = 0.f;

    double ShownTime = 0.0;
    double LastNeededTime = 0.0;

    /* 첫 로딩 화면이 처음 뜬 시각 (MoviePlayer 화면 → 뷰포트 화면으로 이어져도 최소 시간을 한 번만 세려고) */
    double FirstLoadStartTime = 0.0;

    /* MoviePlayer 화면이 끝날 때의 진행률 (이어서 뜨는 뷰포트 로딩 화면이 여기서부터 시작) */
    float HandoffProgress = 0.f;

    bool bInitialized = false;
    bool bLoadingMap = false;

    /* 아직 첫 로딩 화면을 쓰지 않았으면 true */
    bool bFirstLoad = true;
};

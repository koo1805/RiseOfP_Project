// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <LevelObject/ROPLevelObject.h>
#include <Character/Interface/ROPInteractableInterface.h>
#include <UI/Defines/ROPUIStructs.h>
#include <Game/Defines/ROPGameEnums.h>
#include "ROPStargazer.generated.h"

class UROPTravelDestinationData;
class UROPInteractableComponent;
class AGameStateBase;
class AROPGSLobby;
class UNiagaraSystem;
class UNiagaraComponent;
class AROPStargazer;

/* 플레이어가 이 별바라기를 사용했을 때 (사용한 플레이어를 조작 중인 머신에서만) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnStargazerUsed, AROPStargazer*, Stargazer, AActor*, User);

/* 플레이어가 메뉴 항목을 골랐을 때 (고른 플레이어를 조작 중인 머신에서만) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FROPOnStargazerMenuEntryChosen, AROPStargazer*, Stargazer, AActor*, User, FGameplayTag, ActionTag);

/**
 * 별바라기 (원작 LStargazerObject)
 *
 * 상호작용 대상 : 가까이 가면 안내가 뜨고, 상호작용하면 Event.Interact.Stargazer를 돌려준다
 * → 별바라기 사용 Ability(UROPGA_UseStargazer)가 발동한다.
 *
 * 호텔 로비에서 출발 준비 중(AROPGSLobby의 Departure)일 때
 *  - 출발을 시작한 플레이어 + 그 출발의 별바라기 : Event.Interact.Stargazer.CancelDeparture (다시 사용하면 취소)
 *  - 그 밖의 플레이어, 다른 별바라기, 이동 중 : 상호작용할 수 없다
 *  - 고리(DepartureRingRadius) 안에 접속한 전원이 들어오면 서버(AROPGMLobby)가 카운트다운을 시작한다
 *
 * 레벨에 배치하는 액터이고 복제하지 않는다 (상태가 없다. 레벨에 저장된 액터라 이름으로 네트워크 참조가 된다).
 * 모양(메시·이펙트·소리)은 BP 자식이 컴포넌트로 추가한다 (별바라기마다 구성이 달라 C++에는 두지 않는다).
 */
UCLASS()
class RISEOFP_API AROPStargazer : public AROPLevelObject, public IROPInteractableInterface
{
    GENERATED_BODY()

public:
    AROPStargazer();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /* 출발 준비 중에만 켜진다 : 고리 임시 표시 (bDrawDepartureRing) */
    virtual void Tick(float DeltaSeconds) override;

#pragma region [IROPInteractableInterface]
public:
    virtual FGameplayTag GetInteractionEventTag(const AActor* Interactor) const override;
    virtual FVector GetInteractionLocation() const override;
    virtual float GetInteractionRadius() const override;
    virtual FText GetInteractionDisplayName() const override { return DisplayName; }
#pragma endregion

#pragma region [Member Functions]
public:
    /* 상호작용을 켜고 끈다 (그 머신에서만. 끄면 안내가 사라지고 상호작용할 수 없다) */
    UFUNCTION(BlueprintCallable, Category = "Stargazer")
    void SetUsable(bool bNewUsable);

    UFUNCTION(BlueprintPure, Category = "Stargazer")
    bool IsUsable() const { return bUsable; }

public:
    /* 별바라기 사용 Ability가 부른다 (사용한 플레이어를 조작 중인 머신) */
    void NotifyUsedLocally(AActor* User);

    /* 별바라기 사용 Ability가 부른다 : 메뉴 항목을 골랐다 (고른 플레이어를 조작 중인 머신) */
    void NotifyMenuEntryChosenLocally(AActor* User, const FGameplayTag& ActionTag);

private:
    /* 로비 GameState의 출발 준비 내용·단계 변경을 구독한다 (로비가 아닌 맵에서는 아무것도 하지 않는다) */
    void BindLobbyGameState(AGameStateBase* GameState);
    void UnbindLobbyGameState();
    void HandleDepartureChanged();

    /* 출발 준비 상태가 바뀌었다 → 상호작용 대상을 다시 고르게 하고 고리 표시를 켜거나 끈다 */
    void RefreshDepartureState();

    /* 이 별바라기에서 시작한 출발 준비가 진행 중인지 */
    bool IsDepartureStargazer() const;

    /* 출발 고리 연출을 지금 상태에 맞춘다 : 출발 준비 중이면 띄우고(카운트다운 중이면 밝게), 아니면 끈다 (데디케이티드 서버에서는 만들지 않는다) */
    void RefreshDepartureRingEffect();

public:
    UROPInteractableComponent* GetInteractableComponent() const { return InteractableComponent; }

    /* 메뉴에 보일 내용 (메뉴를 띄우는 것은 사용 Ability가 HUD에 요청한다). 항목이 없으면 메뉴 없이 사용 동작만 한다 */
    const FText& GetMenuDescription() const { return MenuDescription; }
    const TArray<FROPUIMenuEntry>& GetMenuEntries() const { return MenuEntries; }

    /* 이동 화면에 보일 지역 (메뉴에서 "다른 지역으로 이동한다"를 고르면 사용 Ability가 HUD에 이동 화면을 요청한다) */
    const UROPTravelDestinationData* GetTravelDestinations() const { return TravelDestinations; }

    /* 출발 고리의 반경 (cm, 액터 위치 기준 수평 거리). 접속한 전원이 이 안에 들어오면 카운트다운이 시작된다 */
    float GetDepartureRingRadius() const { return DepartureRingRadius; }

    /* 지역을 골랐을 때 띄우는 확인 팝업의 제목과 안내 문구 ({Name} = 고른 지역 이름) */
    const FText& GetTravelConfirmTitle() const { return TravelConfirmTitle; }
    const FText& GetTravelConfirmMessage() const { return TravelConfirmMessage; }

private:
    UFUNCTION()
    void HandleLobbyPhaseChanged(EROPLobbyPhase NewPhase, EROPLobbyPhase OldPhase);
#pragma endregion

public:
    /* 플레이어가 이 별바라기를 사용했을 때 (사용한 플레이어를 조작 중인 머신에서만) */
    UPROPERTY(BlueprintAssignable, Category = "Stargazer")
    FROPOnStargazerUsed OnStargazerUsed;

    /* 플레이어가 메뉴 항목을 골랐을 때 (고른 플레이어를 조작 중인 머신에서만) */
    UPROPERTY(BlueprintAssignable, Category = "Stargazer")
    FROPOnStargazerMenuEntryChosen OnMenuEntryChosen;

#pragma region [Member Variables]
private:
    TWeakObjectPtr<AROPGSLobby> BoundLobbyGameState;
    FDelegateHandle GameStateSetHandle;
    FDelegateHandle DepartureChangedHandle;

    /* 지금 떠 있는 출발 고리 연출 */
    UPROPERTY(Transient)
    TObjectPtr<UNiagaraComponent> DepartureRingComponent;

protected:
    /* 표시 이름 (예 : 호텔 별바라기) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stargazer")
    FText DisplayName;

    /* 거리 판정·UI 기준점 (액터 기준 위치) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stargazer")
    FVector InteractionLocationOffset = FVector::ZeroVector;

    /* 처음부터 사용할 수 있는지 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stargazer")
    bool bUsable = true;

    /* 메뉴 아래쪽 설명 문구 (예 : 별바라기를 사용한다) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stargazer|Menu")
    FText MenuDescription;

    /* 메뉴 항목 (위에서부터) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stargazer|Menu", meta = (Categories = "UI.Menu.Stargazer"))
    TArray<FROPUIMenuEntry> MenuEntries;

    /* 이 별바라기에서 이동할 수 있는 지역 목록 (에셋 하나에 지역 전부) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stargazer|Travel")
    TObjectPtr<UROPTravelDestinationData> TravelDestinations;

    /* 지역을 골랐을 때 띄우는 확인 팝업의 제목 (예 : 이동) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stargazer|Travel")
    FText TravelConfirmTitle;

    /* 확인 팝업의 안내 문구. {Name} 자리에 고른 지역 이름이 들어간다 (예 : {Name} / 해당 장소로 이동하시겠습니까?) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stargazer|Travel", meta = (MultiLine = "true"))
    FText TravelConfirmMessage;

    /* 출발 고리의 반경 (cm) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stargazer|Travel", meta = (ClampMin = "0.0"))
    float DepartureRingRadius = 500.f;

    /**
     * 출발 고리 연출 (출발 준비 중 별바라기 둘레 바닥에 뜬다. /Game/ArtAsset/FX/04_Env/ROP/NS_ROP_DepartureRing).
     * User 파라미터 : Radius = DepartureRingRadius, Ready = 0(모이는 중) / 1(카운트다운 중)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stargazer|Travel")
    TObjectPtr<UNiagaraSystem> DepartureRingEffect;

    /* 출발 고리 연출의 위치 (액터 기준. 바닥 높이를 맞출 때) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stargazer|Travel")
    FVector DepartureRingOffset = FVector::ZeroVector;

    /* 출발 준비 중 판정 범위를 선으로 그린다 (연출과 실제 판정 범위를 맞춰 볼 때. 개발 빌드에서만) */
    UPROPERTY(EditAnywhere, Category = "Stargazer|Travel")
    bool bDrawDepartureRing = false;
#pragma endregion

#pragma region [Components]
protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot;

    /* 상호작용 대상 트리거 (반경은 받침 크기에 맞춰 BP·인스턴스에서 조정) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UROPInteractableComponent> InteractableComponent;
#pragma endregion

};

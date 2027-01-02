// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/Actor.h>
#include <GameplayTagContainer.h>
#include <UI/Defines/ROPUIEnums.h>
#include "ROPCharacterRoom.generated.h"

class UAnimSequenceBase;
class UCineCameraComponent;
class UMeshComponent;
class USkeletalMeshComponent;
class AROPCharacterBase;

/**
 * 장비 창·리전 암 화면·캐릭터 정보 창 뒤에 내 캐릭터를 보여 주는 방 (원작 맵 CH_StatRoom_P).
 *
 * 벽과 조명이 든 별도 레벨(CH_StatRoom_P)에 하나 놓는다. AROPHUD가 그 레벨을 클라이언트마다 맵에서 떨어진 자리에 불러온다
 * (서버는 이 레벨을 모른다, 복제 없음). 화면이 떠 있는 동안에만 레벨을 보이게 한다.
 *  - Show : 지금 내 캐릭터의 모습(몸, 딸린 메시, 무기, 리전 암)을 복사해 세우고 화면 시점을 방의 카메라로 바꾼다
 *  - 떠 있는 동안 장비나 메시가 바뀌면 다시 복사한다
 *  - Hide : 시점을 폰으로 되돌리고 복사본을 지운다
 *
 * 카메라 위치와 자세 애니메이션은 BP_CharacterRoom에서 정한다.
 */
UCLASS(Abstract)
class RISEOFP_API AROPCharacterRoom : public AActor
{
    GENERATED_BODY()

public:
    AROPCharacterRoom();

#pragma region [Override]
public:
    virtual void Tick(float DeltaSeconds) override;

private:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

#pragma region [Member Functions]
public:
    /* 방을 보여 준다. 이미 보이는 중이면 카메라와 자세만 바꾼다 */
    void Show(APlayerController* InViewer, EROPCharacterRoomView InView);
    void Hide();

    /**
     * 장비 창에서 고른 무기 칸의 아이템. 방의 캐릭터만 그 무기를 든다 (실제로 든 무기는 그대로).
     * 빈 칸이면 유효하지 않은 ID = 맨손. 한 번도 부르지 않았으면 실제로 든 무기를 보인다. 방을 닫으면 잊는다.
     */
    void SetSelectedWeapon(const FPrimaryAssetId& ItemId);

    bool IsShown() const { return CurrentView != EROPCharacterRoomView::None; }

    /* 마우스로 끈 가로 거리(화면 배율을 뺀 픽셀)만큼 캐릭터를 돌린다. 보이는 앞면이 끈 쪽으로 따라온다 */
    void DragCharacter(float DragDistance);

private:
    /* 화면에 맞는 카메라 하나만 켠다 (액터가 시점 대상이면 켜져 있는 카메라 컴포넌트로 본다) */
    void ApplyCamera();

    /* 카메라와 소리를 방 / 폰으로 옮긴다 */
    void EnterView();
    void LeaveView();

    /* 지금 캐릭터 모습으로 복사본을 다시 만든다 */
    void RebuildCharacter();
    void ClearCharacter();

    /**
     * 장비 창 : 무기는 복사하지 않고 아이템의 무기 액터를 방에 따로 만들어 손에 붙인다.
     * (고른 무기를 실제로는 들고 있지 않으면 복사할 액터가 없다. 이 클라이언트에만 있고 복제되지 않는다)
     */
    void RefreshWeaponActor();
    FPrimaryAssetId GetShownWeaponId() const;
    FGameplayTag GetExcludedSlotTag() const;

    /* 방은 가까이에서 크게 보이므로 가장 자세한 모델과 텍스처를 쓴다 */
    static void UseBestDetail(UMeshComponent* Mesh);

    /* 화면과 장비에 맞는 자세를 재생한다. 리전 암 화면이면 그 팔의 동작을 먼저 한 번 보여 준다 */
    void PlayPose();
    void PlayAnimationOnCopy(UAnimSequenceBase* Animation, bool bLooping, float StartTime = 0.f);

    /* 리전 암 동작 : 시간을 재서 달린 소리를 내고, 끝나면 반복 자세로 넘어간다 */
    void TickLegionArmIntro(float DeltaSeconds);
    UAnimSequenceBase* FindPose() const;

    AROPCharacterBase* GetViewerCharacter() const;

    /* 복사해야 할 모습의 목록 (메시 에셋과 장비 액터). 달라지면 다시 복사한다 */
    void GatherAppearance(TArray<TObjectKey<UObject>>& OutAppearance) const;
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 장비 창 자세 : 들고 있는 무기 아이템마다. 없으면 기본 자세 */
    UPROPERTY(EditDefaultsOnly, Category = "CharacterRoom|Pose", meta = (AllowedTypes = "ROPItem"))
    TMap<FPrimaryAssetId, TObjectPtr<UAnimSequenceBase>> WeaponPoses;

    UPROPERTY(EditDefaultsOnly, Category = "CharacterRoom|Pose")
    TObjectPtr<UAnimSequenceBase> DefaultWeaponPose;

    /* 리전 암 화면 자세 */
    UPROPERTY(EditDefaultsOnly, Category = "CharacterRoom|Pose")
    TObjectPtr<UAnimSequenceBase> DefaultLegionArmPose;

    /* 캐릭터 정보 창 자세 */
    UPROPERTY(EditDefaultsOnly, Category = "CharacterRoom|Pose")
    TObjectPtr<UAnimSequenceBase> CharacterInfoPose;

    /* 리전 암 화면을 열 때와 팔을 바꿀 때 한 번 재생하는 동작 : 리전 암 아이템마다. 시작과 끝이 DefaultLegionArmPose와 같은 자세다 */
    UPROPERTY(EditDefaultsOnly, Category = "CharacterRoom|Pose", meta = (AllowedTypes = "ROPItem"))
    TMap<FPrimaryAssetId, TObjectPtr<UAnimSequenceBase>> LegionArmIntros;

    /* 리전 암 화면에서 1도 돌리는 데 끄는 거리 (픽셀, 원작 값) */
    UPROPERTY(EditDefaultsOnly, Category = "CharacterRoom|Rotation", meta = (ClampMin = "0.1"))
    float LegionArmDragDistancePerDegree = 13.f;

    /* 장비 창과 캐릭터 정보 창에서 1도 돌리는 데 끄는 거리 (픽셀, 원작 값) */
    UPROPERTY(EditDefaultsOnly, Category = "CharacterRoom|Rotation", meta = (ClampMin = "0.1"))
    float EquipmentDragDistancePerDegree = 5.f;

    /* 리전 암 화면에서 돌릴 수 있는 범위 (도). 장비 창은 제한이 없다 (원작 MinRotation / MaxRotation) */
    UPROPERTY(EditDefaultsOnly, Category = "CharacterRoom|Rotation")
    FVector2D LegionArmYawRange = FVector2D(-15.f, 30.f);

private:
    EROPCharacterRoomView CurrentView = EROPCharacterRoomView::None;

    TWeakObjectPtr<APlayerController> Viewer;

    float CharacterYaw = 0.f;

    /* 장비 창에서 고른 무기. 고른 적이 없으면 비어 있다 */
    TOptional<FPrimaryAssetId> SelectedWeaponId;

    /* 방에 만든 무기 액터와 그 아이템 (장비 창) */
    UPROPERTY(Transient)
    TObjectPtr<AActor> WeaponActor;
    FPrimaryAssetId WeaponActorItemId;

    /* 지금 재생 중인 리전 암 동작과 지난 시간. 끝나면 nullptr */
    UPROPERTY(Transient)
    TObjectPtr<UAnimSequenceBase> LegionArmIntro;
    float LegionArmIntroTime = 0.f;

    /* 동작을 이미 시작한 리전 암. 같은 팔로 다시 복사할 때(메시가 늦게 도착) 처음부터 다시 하지 않게 */
    FPrimaryAssetId IntroArmId;

    /* 마지막으로 복사한 모습 */
    TArray<TObjectKey<UObject>> CopiedAppearance;

    /* 복사본 메시들. 맨 앞이 몸 */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMeshComponent>> CopiedMeshes;

    UPROPERTY(Transient)
    TObjectPtr<USkeletalMeshComponent> CopiedBody;
#pragma endregion

#pragma region [Components]
protected:
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot;

    /* 캐릭터가 서는 자리 (바닥 높이). 돌릴 때 이 컴포넌트를 돌린다 */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<USceneComponent> CharacterPoint;

    /* 장비 창 카메라 (원작 Cam_FS) */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UCineCameraComponent> EquipmentCamera;

    /* 리전 암 화면 카메라 (원작 Cam_Slave_Equip) */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UCineCameraComponent> LegionArmCamera;

    /* 캐릭터 정보 창 카메라 (원작 Cam_BS) */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UCineCameraComponent> CharacterInfoCamera;
#pragma endregion
};

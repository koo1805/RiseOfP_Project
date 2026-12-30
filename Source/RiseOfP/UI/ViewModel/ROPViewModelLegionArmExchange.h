// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPViewModelUIScreen.h"
#include "ROPViewModelLegionArmExchange.generated.h"

class UROPViewModelInventory;
class UROPViewModelInventoryItem;

/* 고른 리전 암(인벤토리 항목)의 장착을 요청했다. 화면을 띄운 쪽이 받는다 */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnLegionArmExchangeRequested, const FGuid& /*EntryId*/);

/* 화면에서 닫기를 요청했다. 화면을 띄운 쪽이 받는다 */
DECLARE_MULTICAST_DELEGATE(FROPOnLegionArmExchangeCloseRequested);

/**
 * 리전 암 교체 화면 ViewModel (호텔의 공작 기계, 원작 UIW_SlaveArm_Equipment)
 *
 * 채우는 쪽 : AROPHUD::OpenLegionArmExchange / CloseLegionArmExchange (화면을 띄우려는 쪽은 HUD에 요청한다)
 *             열려 있는 동안 인벤토리 ViewModel의 장착 변화를 받아 스스로 다시 채운다
 * 보는 쪽   : UROPWidgetLegionArmExchange
 * 받는 쪽   : 화면을 띄운 쪽(UROPGA_UseLegionArmMachine)이 OnExchangeRequested / OnCloseRequested에 연결한다
 *
 *  - bIsOpen     : 화면이 떠 있는지
 *  - EquippedArm : 지금 장착한 리전 암 (없으면 null)
 *  - bIsSelecting: 팔 고르기 화면인지. 아니면 첫 화면(지금 장착한 리전 암)
 *  - Arms        : 갖고 있는 리전 암 (고르는 중에만 채워진다)
 *  - SelectedArm : 목록에서 고른 리전 암
 * 장착해도 화면은 그대로 남고, 인벤토리가 바뀌면 EquippedArm이 새 팔로 바뀐다
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelLegionArmExchange : public UROPViewModelUIScreen
{
    GENERATED_BODY()

#pragma region [Open / Close]
public:
    /* 인벤토리에서 내용을 채우고 연다. 띄운 쪽의 연결은 건드리지 않는다 (CloseScreen에서 비운다) */
    void OpenScreen(UROPViewModelInventory* InInventoryViewModel);

    /* 닫는다. 띄운 쪽의 연결을 비운다 (UROPViewModelUIScreen : HUD가 화면을 닫을 때 부른다) */
    virtual void CloseScreen() override;

    bool GetIsOpen() const { return bIsOpen; }
    UROPViewModelInventoryItem* GetEquippedArm() const { return EquippedArm; }
    bool GetIsSelecting() const { return bIsSelecting; }
    const TArray<TObjectPtr<UROPViewModelInventoryItem>>& GetArms() const { return Arms; }
    UROPViewModelInventoryItem* GetSelectedArm() const { return SelectedArm; }
#pragma endregion

#pragma region [View]
public:
    /* 팔 고르기 화면으로 / 첫 화면으로 */
    UFUNCTION(BlueprintCallable, Category = "LegionArm")
    void BeginSelect();

    UFUNCTION(BlueprintCallable, Category = "LegionArm")
    void EndSelect();

    /* 목록에서 고른다. 새 아이템 표시를 끈다. 목록에 없으면 무시 */
    UFUNCTION(BlueprintCallable, Category = "LegionArm")
    void SelectArm(UROPViewModelInventoryItem* Item);

    /* 고른 리전 암의 장착을 요청한다. 이미 장착 중이면 무시 */
    UFUNCTION(BlueprintCallable, Category = "LegionArm")
    void RequestExchange();

    /* 고른 리전 암이 장착할 수 있는 상태인지 (지금 장착한 것이 아닌지) */
    bool CanExchange() const { return bIsSelecting && SelectedArm && SelectedArm != EquippedArm; }

    /* 화면 위젯이 닫기 요청을 알린다 (닫혀 있거나 입력이 멈춘 중이면 무시) */
    UFUNCTION(BlueprintCallable, Category = "LegionArm")
    void RequestClose();

    /* 화면을 보여 줄 위젯이 있는지 (없으면 HUD가 열지 않는다) */
    void AddView() { ++ViewCount; }
    void RemoveView() { ViewCount = FMath::Max(0, ViewCount - 1); }
    bool HasView() const { return ViewCount > 0; }
#pragma endregion

public:
    /* 화면을 띄운 쪽이 연결한다. CloseScreen에서 비워진다 */
    FROPOnLegionArmExchangeRequested OnExchangeRequested;
    FROPOnLegionArmExchangeCloseRequested OnCloseRequested;

private:
    void SetIsOpen(bool bNewValue);

    /* 인벤토리의 지금 상태로 내용을 다시 채운다 */
    void Refresh();

    void RefreshArms();

    void SetIsSelecting(bool bNewValue);
    void SetSelectedArm(UROPViewModelInventoryItem* NewValue);

    void UnbindInventory();

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsOpen, meta = (AllowPrivateAccess = "true"))
    bool bIsOpen = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetEquippedArm, meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UROPViewModelInventoryItem> EquippedArm;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsSelecting, meta = (AllowPrivateAccess = "true"))
    bool bIsSelecting = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetArms, meta = (AllowPrivateAccess = "true"))
    TArray<TObjectPtr<UROPViewModelInventoryItem>> Arms;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetSelectedArm, meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UROPViewModelInventoryItem> SelectedArm;

    TWeakObjectPtr<UROPViewModelInventory> InventoryViewModel;

    int32 ViewCount = 0;
};

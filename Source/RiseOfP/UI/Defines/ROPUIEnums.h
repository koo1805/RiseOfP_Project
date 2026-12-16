// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPUIEnums.generated.h"

/*
 * HUD에 띄우는 남은 시간 카운트다운의 종류.
 * AROPHUD가 로비·인게임 상태를 보고 정해 카운트다운 뷰모델(UROPViewModelHUDCountdown)에 넣고,
 * 위젯은 이 값으로 안내 문구·막대 색 같은 보이는 모습을 고른다.
 */
UENUM(BlueprintType)
enum class EROPHUDCountdownType : uint8
{
    None        UMETA(DisplayName = "None"),         // 카운트다운 없음
    AllDowned   UMETA(DisplayName = "All Downed"),   // 전원 기절, 게이지가 남아 전멸을 기다리는 중 (전멸까지)
    ClearReturn UMETA(DisplayName = "Clear Return"), // 보스를 잡고 호텔 귀환 대기 (호텔 귀환까지)
    Departure   UMETA(DisplayName = "Departure"),    // 호텔 로비 : 전원이 별바라기 고리 안에 모여 출발을 기다리는 중 (출발까지). 지금은 화면 중앙 대신 출발 안내 패널(UROPViewModelDepartureInfo)이 보여 주므로 HUD가 넣지 않는다
};

/*
 * 확인 팝업(UROPViewModelConfirmPopup)에 보일 버튼.
 *  - ConfirmCancel : 확인 / 취소 (묻는 팝업)
 *  - ConfirmOnly   : 확인만 (알림·오류. Esc도 확인으로 닫는다)
 *  - None          : 버튼 없음 (처리 중 안내. 입력을 받지 않고, 띄운 쪽이 끝나면 닫는다)
 */
UENUM(BlueprintType)
enum class EROPPopupButtons : uint8
{
    ConfirmCancel UMETA(DisplayName = "Confirm / Cancel"),
    ConfirmOnly   UMETA(DisplayName = "Confirm Only"),
    None          UMETA(DisplayName = "None"),
};

/*
 * 인벤토리 섹션의 칸 모양 (원작 UIW_ItemEntry_Small / Large / Weapon).
 * 레이아웃 에셋(UROPInventoryUILayoutData)의 섹션마다 정하고, 섹션 위젯이 이 값으로 칸 위젯을 고른다.
 */
UENUM(BlueprintType)
enum class EROPInventoryEntryType : uint8
{
    Small  UMETA(DisplayName = "Small"),   // 소모품
    Large  UMETA(DisplayName = "Large"),   // 리전 암, 의상
    Weapon UMETA(DisplayName = "Weapon"),  // 무기 (강화 수치 등 추가 표시)
};

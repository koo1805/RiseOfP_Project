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
 * 화면을 덮는 UI 뒤에 내 캐릭터를 보여 주는 방(AROPCharacterRoom)의 카메라와 자세.
 * 화면마다 하나를 정하고(UROPViewModelUIScreen), HUD가 맨 위 화면의 값으로 방을 켜고 끈다.
 */
UENUM(BlueprintType)
enum class EROPCharacterRoomView : uint8
{
    None      UMETA(DisplayName = "None"),       // 방을 보여 주지 않음
    Equipment UMETA(DisplayName = "Equipment"),  // 장비 창 : 전신, 무기를 든 자세
    LegionArm UMETA(DisplayName = "Legion Arm"), // 리전 암 화면 : 상반신, 팔을 든 자세
    CharacterInfo UMETA(DisplayName = "Character Info"), // 캐릭터 정보 창 : 얼굴 쪽 상반신, 무기 없이 서 있는 자세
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
    // 소모품
    Small  UMETA(DisplayName = "Small"),   
    // 리전 암, 의상
    Large  UMETA(DisplayName = "Large"),   
    // 무기 (강화 수치 등 추가 표시)
    Weapon UMETA(DisplayName = "Weapon"),  
};


/**
 * HUD에서 지금 숨길 부분 (비트 플래그. UROPViewModelHUDVisibility가 들고 메인 HUD 위젯이 본다)
 * 부분마다 숨김·표시 위젯 애니메이션 한 쌍이 있다. 부분을 늘리려면 여기에 비트를 더하고 메인 HUD 위젯에 애니메이션 쌍을 더한다.
 */
UENUM(BlueprintType, meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class EROPHUDHiddenFlags : uint8
{
    None    = 0 UMETA(Hidden),

    /* HUD 구역 (체력·스태미나, 에르고, 퀵슬롯, 무기). 기절·사망, 메뉴, 처치 알림 */
    Regions = 1 << 0,

    /* 평소 숨김에서도 남겨 두는 것 (파티원 체력바, 소생 게이지). 처치 알림 동안만 */
    Extra   = 1 << 1,
};
ENUM_CLASS_FLAGS(EROPHUDHiddenFlags);

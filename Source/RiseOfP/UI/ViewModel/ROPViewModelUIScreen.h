// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include <UI/Defines/ROPUIEnums.h>
#include "ROPViewModelUIScreen.generated.h"

/**
 * 화면을 덮는 UI(목록 메뉴, 이동 화면, 확인 팝업 등) ViewModel의 공통 부모.
 *
 * AROPHUD가 떠 있는 화면을 순서대로 관리한다 (AROPHUD::PushUIScreen / PopUIScreen).
 *  - 새 화면이 위에 뜨면 그 아래 화면의 bInputSuspended가 켜지고, 위 화면이 닫히면 꺼진다
 *  - 화면을 닫으면 그 위에 떠 있던 화면들도 함께 닫힌다 (HUD가 위에서부터 CloseScreen을 부른다)
 *  - 어느 화면 위에 어느 화면이 뜨는지는 HUD도 각 화면도 알 필요가 없다
 *
 * 입력이 멈춘 동안 어떻게 보일지는 각 화면 위젯이 정한다
 *  (예 : 목록 메뉴는 숨는다, 이동 화면은 보이는 채로 입력만 받지 않는다). 풀리면 위젯이 포커스를 다시 가져온다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPViewModelUIScreen : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    /* 화면을 닫는다 (AROPHUD가 부른다). 자식이 자기 닫기 처리를 넣는다 : 띄운 쪽의 연결을 비우고 닫힘 상태로 */
    virtual void CloseScreen() PURE_VIRTUAL(UROPViewModelUIScreen::CloseScreen, );

    /* 이 화면 위에 다른 화면이 떠 있는 동안 입력을 멈춘다 (AROPHUD가 부른다) */
    void SetInputSuspended(bool bNewValue);

    bool GetInputSuspended() const { return bInputSuspended; }

    /* 이 화면 뒤에 내 캐릭터를 보여 줄지. AROPHUD가 화면을 올리기 전에 정한다 */
    void SetCharacterRoomView(EROPCharacterRoomView InView) { CharacterRoomView = InView; }
    EROPCharacterRoomView GetCharacterRoomView() const { return CharacterRoomView; }

private:
    /* 이 화면 위에 다른 화면이 떠 있어 입력을 받지 않는 중인지 */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetInputSuspended, meta = (AllowPrivateAccess = "true"))
    bool bInputSuspended = false;

    EROPCharacterRoomView CharacterRoomView = EROPCharacterRoomView::None;
};

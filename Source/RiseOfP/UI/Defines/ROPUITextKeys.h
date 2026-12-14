// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>

/*
 * 코드에서 문구 표(String Table)를 찾을 때 쓰는 키 모음.
 * 키 문자열은 여기에만 둔다. 새 문구 = 표에 키 추가 + 여기에 한 줄.
 * 위젯에 직접 박힌 문구(제목·버튼 이름)는 표를 위젯에서 바로 참조하므로 여기에 없다.
 */
namespace ROPUITextKey
{
    /* 메인 메뉴 (/Game/UI/DataTable/ST_MainMenu, AROPHUDMainMenu::TextTable) */
    namespace MainMenu
    {
        inline const TCHAR* const PopupTitleServer = TEXT("Popup.Title.Server");
        inline const TCHAR* const PopupTitleQuit   = TEXT("Popup.Title.Quit");
        inline const TCHAR* const LoggingIn        = TEXT("Popup.LoggingIn");
        inline const TCHAR* const Searching        = TEXT("Popup.Searching");
        inline const TCHAR* const LoginFailed      = TEXT("Popup.LoginFailed");
        inline const TCHAR* const SearchFailed     = TEXT("Popup.SearchFailed");
        inline const TCHAR* const NoServer         = TEXT("Browser.NoServer");
        inline const TCHAR* const JoinConfirm      = TEXT("Popup.JoinConfirm");  // {Name}
        inline const TCHAR* const Joining          = TEXT("Popup.Joining");
        inline const TCHAR* const JoinFailed       = TEXT("Popup.JoinFailed");
        inline const TCHAR* const QuitConfirm      = TEXT("Popup.QuitConfirm");
    }
}

// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>

/**
 * EOS 신분증(ID 토큰) 발급과 확인
 *
 * 클라이언트가 보내는 계정 ID는 꾸며 낼 수 있다. 그래서 EOS가 발급한 토큰을 접속 옵션으로 보내고, 서버가 EOS에 물어 진짜인지 확인한다.
 *  - 클라이언트 : MakeLoginOptions()를 접속 주소 뒤에 붙인다
 *  - 서버       : VerifyLoginOptions()로 확인된 계정 ID(Product User ID)를 받는다
 * 엔진이 접속 주소를 로그에 남기므로 토큰도 로그에 남는다 (유효 시간이 지나면 쓸 수 없다). 로그를 외부에 공유할 때 주의할 것.
 */
class FROPEOSIdToken
{
public:
    /* 클라이언트 : 로그인한 계정의 토큰을 접속 옵션("?이름=값?이름=값")으로 만든다. 로그인하지 않았으면 빈 문자열 */
    static FString MakeLoginOptions(const UWorld* World);

    /* 서버 : 토큰을 확인할 수 있는 서버인지 (EOS 서버 자격 증명으로 띄운 데디케이티드 서버) */
    static bool CanVerify();

    /* 서버 : 접속 옵션의 토큰을 확인한다. 끝나면 게임 스레드에서 OnVerified를 반드시 한 번 부른다. 확인하지 못하면 AccountId가 빈 문자열 */
    static void VerifyLoginOptions(const UWorld* World, const FString& Options, TFunction<void(const FString& /* AccountId */)> OnVerified);

    /* 접속 옵션에 들어 있는 토큰. 없으면 빈 문자열 */
    static FString GetToken(const FString& Options);

private:
    static constexpr const TCHAR* UserOption = TEXT("EosUser");
    static constexpr const TCHAR* TokenOption = TEXT("EosToken");
};

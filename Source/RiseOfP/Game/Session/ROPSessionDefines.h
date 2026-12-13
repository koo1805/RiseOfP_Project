// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>

/**
 * 온라인 세션(EOS)에 광고하는 값의 이름. 서버(AROPGameSession)와 클라이언트(세션 검색)가 같이 쓴다.
 *  - 기본 서브시스템은 아직 바꾸지 않았으므로 EOS는 이름(EOS_SUBSYSTEM)으로 직접 찾는다.
 */
namespace ROPSession
{
    /* 이 게임의 세션인지 구분하는 값. 같은 제품의 다른 세션과 섞이지 않게 검색 조건으로 쓴다. */
    inline const FName GameKey = TEXT("ROP_GAME");
    inline const FString GameValue = TEXT("RiseOfP");

    /*
     * EOS 세션 검색 버킷. 서버와 클라이언트가 같은 값이어야 검색된다.
     * 비우면 OSS EOS가 빌드 번호(BuildUniqueId)를 쓴다 → 에디터 서버와 패키징 클라이언트처럼 빌드가 다르면 서로 못 찾으므로 고정한다.
     * 키 이름은 OnlineSubsystemEOS의 OSSEOS_BUCKET_ID_ATTRIBUTE_KEY와 같은 문자열(모듈 의존성을 늘리지 않으려고 직접 적음).
     */
    inline const FName BucketKey = TEXT("OSSEOS_BUCKET_ID_ATTRIBUTE_KEY");
    inline const FString BucketValue = TEXT("RiseOfP:Default");

    /* 지금 새 접속을 받는지(로비에서 출발 카운트다운 전이고 자리가 남음). 검색 조건으로 쓴다. */
    inline const FName JoinableKey = TEXT("ROP_JOINABLE");

    /* 지금 접속해 있는 인원(EOS에 플레이어를 등록하지 않으므로 직접 광고한다). */
    inline const FName PlayerCountKey = TEXT("ROP_PLAYERS");

    /* 목록에 보여 줄 서버 이름. 서버 명령줄 -ServerName= 으로 바꾼다. */
    inline const FName ServerNameKey = TEXT("ROP_SERVERNAME");
}

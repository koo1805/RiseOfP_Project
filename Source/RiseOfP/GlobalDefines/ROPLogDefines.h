// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

/* Log Macro */
#pragma region[Log Macro]
// 로컬 역할 가져오는 매크로.
#define LOG_LOCALROLEINFO *(UEnum::GetValueAsString(TEXT("Engine.ENetRole"), GetLocalRole()))

// 리모트 역할 가져오는 매크로.
#define LOG_REMOTEROLEINFO *(UEnum::GetValueAsString(TEXT("Engine.ENetRole"), GetRemoteRole()))

// 로컬 역할 가져오는 매크로.(Sub)
#define LOG_SUBLOCALROLEINFO *(UEnum::GetValueAsString(TEXT("Engine.ENetRole"), GetOwner()->GetLocalRole()))

// 리모트 역할 가져오는 매크로.(Sub)
#define LOG_SUBREMOTEROLEINFO *(UEnum::GetValueAsString(TEXT("Engine.ENetRole"), GetOwner()->GetRemoteRole()))

// 로그 매크로 작성.
#define LOG_NETMODEINFO ((GetNetMode() == ENetMode::NM_Client) ? \
		*FString::Printf(TEXT("CLIENT%d"), UE::GetPlayInEditorID()) : \
		((GetNetMode() == ENetMode::NM_Standalone) ? TEXT("STANDALONE") : TEXT("SERVER")))

#define LOG_CALLINFO ANSI_TO_TCHAR(__FUNCTION__)

#define ROP_LOG(LogCat, Verbosity, Format, ...) \
	UE_LOG(LogCat, Verbosity, TEXT("[%s][%s/%s] %s %s"), \
		LOG_NETMODEINFO, LOG_LOCALROLEINFO, LOG_REMOTEROLEINFO, LOG_CALLINFO, *FString::Printf(Format, ##__VA_ARGS__))

#define ROP_SUBLOG(LogCat, Verbosity, Format, ...) \
	UE_LOG(LogCat, Verbosity, TEXT("[%s][%s/%s] %s %s"), \
		LOG_NETMODEINFO, LOG_SUBLOCALROLEINFO, LOG_SUBREMOTEROLEINFO, LOG_CALLINFO, *FString::Printf(Format, ##__VA_ARGS__))
#pragma endregion

/* Log Category */
#pragma region[Log Category]
DECLARE_LOG_CATEGORY_EXTERN(LogROPGame, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogROPCharacter, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogROPAbilitySystem, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogROPAbility, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogROPPlayer, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogROPItem, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogROPAnimation, Log, All);
#pragma endregion
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPAIAssetEditorLibrary.generated.h"

class UBehaviorTree;
class UBlackboardData;
class UEnum;

/**
 * 블랙보드·비헤이비어 트리 에셋 편집 (에디터 파이썬 unreal.ROPAIAssetEditorLibrary), 2026-12-10.
 * 파이썬에서는 블랙보드 키 타입(BlackboardKeyType_*)을 만들 수 없고 BT 에디터 그래프(BTGraph)에도 접근할 수 없어서 만든 도구.
 * BT를 바꾼 뒤에는 UROPBehaviorTreeEditorLibrary::Finalize(bt)로 실행용 트리를 다시 만들고 저장할 것.
 * 고치는 에셋의 에디터 탭은 닫고 쓴다.
 */
UCLASS()
class RISEOFPEDITOR_API UROPAIAssetEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 블랙보드 키 목록 설명 ("이름 : 타입 (enum / 기본값)" 줄 단위) */
	UFUNCTION(BlueprintCallable, Category = "ROP|AI")
	static FString DescribeBlackboard(UBlackboardData* Blackboard);

	/**
	 * enum 키를 추가한다. 같은 이름의 키가 있으면 enum 키로 바꾼다(타입이 다르면 교체).
	 * DefaultValue = 블랙보드가 처음 만들어질 때의 값.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|AI")
	static bool SetBlackboardEnumKey(UBlackboardData* Blackboard, FName KeyName, UEnum* EnumType, int32 DefaultValue = 0);

	/** 키를 지운다. 없으면 false */
	UFUNCTION(BlueprintCallable, Category = "ROP|AI")
	static bool RemoveBlackboardKey(UBlackboardData* Blackboard, FName KeyName);

	/** BT 에디터 그래프의 모든 노드 인스턴스 (컴포지트·태스크와 거기 붙은 데코레이터·서비스). 루트는 빠진다 */
	UFUNCTION(BlueprintCallable, Category = "ROP|AI")
	static TArray<UObject*> GetGraphNodeInstances(UBehaviorTree* BehaviorTree);

	/**
	 * 노드 인스턴스에 해당하는 그래프 노드를 지운다 (데코레이터·서비스면 붙어 있던 노드에서 떼고, 컴포지트·태스크면 연결을 끊고 지운다).
	 * 컴포지트를 지우면 그 아래 노드들은 연결이 끊긴 채 그래프에 남는다.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|AI")
	static bool RemoveGraphNode(UBehaviorTree* BehaviorTree, UObject* NodeInstance);
};

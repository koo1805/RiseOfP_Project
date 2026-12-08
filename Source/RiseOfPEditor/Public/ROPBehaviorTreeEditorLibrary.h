#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPBehaviorTreeEditorLibrary.generated.h"

class UBehaviorTree;
class UEdGraphNode;

/**
 * Behavior Tree graph editing for editor Python (unreal.ROPBehaviorTreeEditorLibrary), 2026-12-07.
 * Python / MCP can only inspect BT assets; the editor graph (BTGraph) cannot be built from script.
 * These helpers go through the same schema actions the BT editor uses (node placement, sub nodes, pin links),
 * then rebuild the runtime tree with UpdateAsset. Close the BT editor tab of the asset before using them.
 *
 * Typical use:
 *   root = ResetGraph(bt)                              -> root graph node
 *   sel  = AddNode(bt, root, BTComposite_Selector, 0, 150)
 *   svc  = AddSubNode(bt, sel, SomeServiceClass)         -> node instance (set properties on it)
 *   ...
 *   Finalize(bt)                                       -> runtime tree rebuilt, asset dirty
 * Children are ordered by their X position (left to right), like in the editor.
 */
UCLASS()
class RISEOFPEDITOR_API UROPBehaviorTreeEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Makes sure the asset has an editor graph and removes every node except the root.
	 * Returns the root graph node (parent for the first composite). Blackboard asset of the tree is kept.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|BehaviorTree")
	static UEdGraphNode* ResetGraph(UBehaviorTree* BehaviorTree);

	/**
	 * Adds a composite or task node (NodeClass = BTCompositeNode / BTTaskNode subclass, incl. Blueprint task classes)
	 * at (X, Y) and links it under ParentNode (root or composite graph node). Returns the new graph node.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|BehaviorTree")
	static UEdGraphNode* AddNode(UBehaviorTree* BehaviorTree, UEdGraphNode* ParentNode, UClass* NodeClass, float X, float Y);

	/**
	 * Adds a decorator or service (NodeClass = BTDecorator / BTService subclass) to a composite or task graph node.
	 * Returns the new node instance (UBTDecorator / UBTService) so its properties can be set.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|BehaviorTree")
	static UObject* AddSubNode(UBehaviorTree* BehaviorTree, UEdGraphNode* OwnerNode, UClass* NodeClass);

	/** The BT node instance (UBTNode) behind a graph node. */
	UFUNCTION(BlueprintCallable, Category = "ROP|BehaviorTree")
	static UObject* GetNodeInstance(UEdGraphNode* GraphNode);

	/**
	 * Sets a property of a node instance from text (ImportText format), dotted paths allowed,
	 * e.g. "BlackboardKey.SelectedKeyName" = "TargetActor", "WaitTime" = "0.5", "MoveMontage" = "/Game/...".
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|BehaviorTree")
	static bool SetNodeProperty(UObject* NodeInstance, const FString& PropertyPath, const FString& Value);

	/** Re-resolves blackboard keys of every node, rebuilds the runtime tree from the graph and marks the asset dirty. */
	UFUNCTION(BlueprintCallable, Category = "ROP|BehaviorTree")
	static bool Finalize(UBehaviorTree* BehaviorTree);

	/** One line per runtime node (depth, class, node name, decorators/services) for checking the result. */
	UFUNCTION(BlueprintCallable, Category = "ROP|BehaviorTree")
	static FString DescribeTree(UBehaviorTree* BehaviorTree);
};

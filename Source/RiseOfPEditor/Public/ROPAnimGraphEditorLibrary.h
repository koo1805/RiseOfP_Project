#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AlphaBlend.h"
#include "ROPAnimGraphEditorLibrary.generated.h"

class UEdGraph;
class UEdGraphNode;
class UBlueprint;

/**
 * Editor helpers to build Anim Blueprint graphs from script (2026-11-29, Pino ABP rebuild).
 * The MCP Blueprint tools only edit top-level graphs; these also reach state machines, states, transition rules and
 * nodes inside them. Graphs and nodes are passed as objects (Python: unreal.find_object(None, path)).
 * After building, compile the blueprint (BlueprintEditorLibrary.compile_blueprint) and save it.
 */
UCLASS()
class UROPAnimGraphEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Spawn a graph node of NodeClass (any UAnimGraphNode_* or UK2Node_* class) in Graph at (X, Y). */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static UEdGraphNode* AddNode(UEdGraph* Graph, UClass* NodeClass, int32 X, int32 Y);

	/** Spawn a "Get <member variable>" node (self member of the blueprint) in Graph. */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static UEdGraphNode* AddVariableGet(UEdGraph* Graph, FName VariableName, int32 X, int32 Y);

	/** Connect output pin FromPin of From to input pin ToPin of To (schema rules; breaks an existing link on a single input). */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static bool ConnectPins(UEdGraphNode* From, FName FromPin, UEdGraphNode* To, FName ToPin);

	/** Set the default value text of an input pin (e.g. "1.0", "true", an enum entry name). */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static bool SetPinDefault(UEdGraphNode* Node, FName PinName, const FString& Value);

	/** Set a property on the node from text, by dotted path (e.g. "Node.SlotName", "Node.BlendSpace", "CacheName"). */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static bool SetNodeProperty(UEdGraphNode* Node, const FString& PropertyPath, const FString& Value);

	/** Show or hide the pin of an anim node property (FOptionalPinFromProperty), then rebuild the node's pins. */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static bool SetShowPin(UEdGraphNode* Node, FName PropertyName, bool bShow);

	/** Rebuild a node's pins after property changes. */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static void ReconstructNode(UEdGraphNode* Node);

	/** Name a Save Cached Pose node. */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static bool SetCachedPoseName(UEdGraphNode* SaveNode, const FString& CacheName);

	/** Point a Use Cached Pose node at a Save Cached Pose node. */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static bool LinkUseCachedPose(UEdGraphNode* UseNode, UEdGraphNode* SaveNode);

	/** Nodes of a graph (optionally only of a class). */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static TArray<UEdGraphNode*> GetNodes(UEdGraph* Graph, UClass* NodeClass);

	/** The graph a state, conduit, transition or state machine node owns (state machine graph / state graph / rule graph). */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static UEdGraph* GetBoundGraph(UEdGraphNode* Node);

	/** Add a state (or conduit) to a state machine graph; the state's own graph is GetBoundGraph(result). */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static UEdGraphNode* AddState(UEdGraph* StateMachineGraph, const FString& Name, int32 X, int32 Y, bool bConduit);

	/** Find a state / conduit by name in a state machine graph. */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static UEdGraphNode* FindState(UEdGraph* StateMachineGraph, const FString& Name);

	/** Make the state machine's entry point to State. */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static bool SetEntryState(UEdGraph* StateMachineGraph, UEdGraphNode* State);

	/** Add a transition From -> To with crossfade time and blend option; its rule graph is GetBoundGraph(result). */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static UEdGraphNode* AddTransition(UEdGraph* StateMachineGraph, UEdGraphNode* FromState, UEdGraphNode* ToState,
		float CrossfadeDuration, EAlphaBlendOption BlendOption);

	/** Remove a node from its graph. */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static bool RemoveNode(UEdGraphNode* Node);

	/** Mark the blueprint structurally modified (call once after edits, before compiling). */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static void MarkModified(UEdGraph* AnyGraphInBlueprint);

	/** Pin names of a node ("in:Name" / "out:Name"), for scripting. */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimGraph")
	static TArray<FString> GetPinNames(UEdGraphNode* Node);
};

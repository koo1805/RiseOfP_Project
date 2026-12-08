#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPBlueprintEditorLibrary.generated.h"

class UBlueprint;

/**
 * Blueprint component helpers for editor Python (unreal.ROPBlueprintEditorLibrary), 2026-12-03.
 * Python / the MCP blueprint tools cannot read or write the parent socket of a component added in a Blueprint
 * (USCS_Node::AttachToName), e.g. a capsule attached to a bone of the character mesh.
 */
UCLASS()
class RISEOFPEDITOR_API UROPBlueprintEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Sets the parent socket (bone or socket name) of a component that was added in this Blueprint.
	 * ComponentName = the component's variable name. Returns false if the Blueprint has no such component
	 * (inherited components are not SCS nodes of this Blueprint). Marks the Blueprint as structurally modified.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Blueprint")
	static bool SetComponentAttachSocket(UBlueprint* Blueprint, FName ComponentName, FName SocketName);

	/** One line per component added in this Blueprint: name, class, parent component, parent socket. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Blueprint")
	static FString DescribeAddedComponents(UBlueprint* Blueprint);
};

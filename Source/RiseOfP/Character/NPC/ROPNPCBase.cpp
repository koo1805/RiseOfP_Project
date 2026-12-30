#include <Character/NPC/ROPNPCBase.h>
#include <Character/Components/ROPInteractableComponent.h>
#include <GlobalDefines/ROPLogDefines.h>

AROPNPCBase::AROPNPCBase(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    InteractableComponent = CreateDefaultSubobject<UROPInteractableComponent>(TEXT("InteractableComponent"));
    checkf(InteractableComponent, TEXT("[%s], Invalid InteractableComponent"), LOG_CALLINFO);
    InteractableComponent->SetupAttachment(RootComponent);
}

#pragma region [IROPInteractableInterface]
FVector AROPNPCBase::GetInteractionLocation() const
{
    return InteractableComponent->GetComponentLocation();
}

float AROPNPCBase::GetInteractionRadius() const
{
    return InteractableComponent->GetScaledSphereRadius();
}
#pragma endregion
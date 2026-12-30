#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "ROPBTService_CheckStrafeStuck.generated.h"

/*
* StrafeAroundTarget에 부착한다. 대치 이동이 정체되면 글쿨을 해제해 대치 분기를 빠져나오게 한다. 
*/
UCLASS()
class RISEOFP_API UROPBTService_CheckStrafeStuck : public UBTService
{
    GENERATED_BODY()

public:
    UROPBTService_CheckStrafeStuck();

private:
    virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

    /* 기준 위치에서 이 거리(cm) 이상 수평 이동하면 정체 시간을 다시 잰다. */
    UPROPERTY(EditAnywhere, Category = "Strafe", meta = (ClampMin = "0.1", Units = "cm"))
    float MinMovementDistance = 10.f;

    /* 정체를 허용하는 시간(초). 대치 태스크의 PlayTime보다 짧게 설정한다. */
    UPROPERTY(EditAnywhere, Category = "Strafe", meta = (ClampMin = "0.1", Units = "s"))
    float HoldingTime = 1.5f;

    FVector ReferenceLocation = FVector::ZeroVector;
    double ReferenceTime = -1.0;
};

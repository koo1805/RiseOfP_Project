#include "ROPMonsterStatData.h"
#include <GameplayEffect.h>

bool FROPMonsterStatInitializeData::IsValid() const
{
    return nullptr != InitStatGameplayEffect &&
        !StatDataTableHandle.IsNull();
}
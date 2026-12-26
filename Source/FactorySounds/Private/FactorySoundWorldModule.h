#pragma once

#include "Module/GameWorldModule.h"
#include "Module/GameInstanceModule.h"
#include "FactorySoundWorldModule.generated.h"

UCLASS()
class UFactorySoundWorldModule : public UGameWorldModule
{
    GENERATED_BODY()

public:
    UFactorySoundWorldModule() { bRootModule=true; }
    void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};

UCLASS()
class UFactorySoundGameInstanceModule : public UGameInstanceModule
{
    GENERATED_BODY()
public:
    UFactorySoundGameInstanceModule() { bRootModule = true; }
    void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};

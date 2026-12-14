#pragma once

#include "Commandlets/Commandlet.h"
#include "SokobanDemoCommandlet.generated.h"

UCLASS()
class USokobanDemoCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    int32 Main(const FString& Params) override;
};

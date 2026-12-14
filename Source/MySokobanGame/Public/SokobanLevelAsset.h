#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SokobanTypes.h"
#include "SokobanLevelAsset.generated.h"

class UTexture2D;

UCLASS(BlueprintType)
class MYSOKOBANGAME_API USokobanLevelAsset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sokoban") FSokobanLevel Level;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sokoban|Hint", meta=(DisplayName="关卡提示图片"))
    TObjectPtr<UTexture2D> HintImage;
};

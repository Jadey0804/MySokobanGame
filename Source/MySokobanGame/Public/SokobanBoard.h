#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SokobanLevelAsset.h"
#include "SokobanBoard.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSokobanBoardEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSokobanMoveEvent, FSokobanMove, Move);

UCLASS(Blueprintable)
class MYSOKOBANGAME_API ASokobanBoard : public AActor
{
    GENERATED_BODY()
public:
    ASokobanBoard();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sokoban") TObjectPtr<USokobanLevelAsset> LevelAsset;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sokoban|View", meta=(ClampMin="1")) float CellSize = 100.f;
    UPROPERTY(BlueprintAssignable, Category="Sokoban") FSokobanBoardEvent OnLevelLoaded;
    UPROPERTY(BlueprintAssignable, Category="Sokoban") FSokobanMoveEvent OnMoveCommitted;
    UPROPERTY(BlueprintAssignable, Category="Sokoban") FSokobanBoardEvent OnWon;

    UFUNCTION(BlueprintCallable, Category="Sokoban") bool LoadLevel(USokobanLevelAsset* Asset, FString& Error);
    UFUNCTION(BlueprintCallable, Category="Sokoban") bool ResetLevel(FString& Error);
    UFUNCTION(BlueprintCallable, Category="Sokoban") virtual FSokobanMove TryMove(ESokobanDirection Direction);
    UFUNCTION(BlueprintPure, Category="Sokoban") FSokobanState GetState() const { return Rules.GetState(); }
    UFUNCTION(BlueprintPure, Category="Sokoban") bool IsInitialized() const { return Rules.IsInitialized(); }
    UFUNCTION(BlueprintPure, Category="Sokoban|Hint") UTexture2D* GetHintImage() const;
    UFUNCTION(BlueprintPure, Category="Sokoban|View") FVector GridToWorld(FIntPoint Cell) const;
private:
    FSokobanRules Rules;
    bool bDispatching = false;
};

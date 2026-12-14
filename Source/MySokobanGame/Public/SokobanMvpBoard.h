#pragma once

#include "SokobanBoard.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "SokobanMvpBoard.generated.h"

class UCameraComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;

USTRUCT(BlueprintType)
struct MYSOKOBANGAME_API FSokobanVisualStyle
{
    GENERATED_BODY()

    // Empty assets use the prototype mesh/material.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TObjectPtr<UStaticMesh> Mesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TObjectPtr<UMaterialInterface> Material;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") FVector ScaleMultiplier = FVector::OneVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") FVector OffsetInCells = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") FRotator Rotation = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") bool bApplyTint = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") FName TintParameter = TEXT("Color");
};

UCLASS(Blueprintable)
class MYSOKOBANGAME_API ASokobanMvpBoard : public ASokobanBoard
{
    GENERATED_BODY()
public:
    ASokobanMvpBoard();
    FString GetStatus() const;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sokoban|Art") FSokobanVisualStyle FloorStyle;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sokoban|Art") FSokobanVisualStyle WallStyle;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sokoban|Art") FSokobanVisualStyle GoalStyle;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sokoban|Art") FSokobanVisualStyle PlayerStyle;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sokoban|Art") FSokobanVisualStyle ShadowStyle;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sokoban|Art") FSokobanVisualStyle BoxStyle;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sokoban|Art") FSokobanVisualStyle BoxFaceStyle;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sokoban|Art") FLinearColor PlayerColor = FLinearColor(.93f, .53f, .04f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sokoban|Art") FLinearColor ShadowColor = FLinearColor(.018f, .022f, .032f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sokoban|Art") FLinearColor BothFaceColor = FLinearColor(.57f, .59f, .64f);
    UPROPERTY(BlueprintReadWrite, Category="Sokoban|Art") bool bPresentationBusy = false;

    FSokobanMove TryMove(ESokobanDirection Direction) override;
    UFUNCTION(BlueprintPure, Category="Sokoban|Art") UStaticMeshComponent* GetPlayerVisual() const { return PlayerMesh; }
    UFUNCTION(BlueprintPure, Category="Sokoban|Art") UStaticMeshComponent* GetShadowVisual() const { return ShadowMesh; }
    UFUNCTION(BlueprintPure, Category="Sokoban|Art") UStaticMeshComponent* GetBoxVisual(int32 BoxId) const;
    UFUNCTION(BlueprintPure, Category="Sokoban|Art") UStaticMeshComponent* GetBoxFaceVisual(int32 BoxId, ESokobanDirection Side) const;
    UFUNCTION(BlueprintPure, Category="Sokoban|Art") UCameraComponent* GetBoardCamera() const { return BoardCamera; }

    // Called after all components exist. Reset/load destroys old component references.
    UFUNCTION(BlueprintImplementableEvent, Category="Sokoban|Art")
    void OnVisualsReady(const FSokobanState& State);
    // Components have reached their destination. Use PreviousState for animation/effects.
    UFUNCTION(BlueprintImplementableEvent, Category="Sokoban|Art")
    void OnVisualsUpdated(const FSokobanMove& Move, const FSokobanState& PreviousState, const FSokobanState& State);

protected:
    void BeginPlay() override;

private:
    UFUNCTION() void Rebuild();
    UFUNCTION() void UpdatePieces(FSokobanMove Move);

    void StartControls();
    void MoveUp() { TryMove(ESokobanDirection::South); }
    void MoveDown() { TryMove(ESokobanDirection::North); }
    void MoveLeft() { TryMove(ESokobanDirection::West); }
    void MoveRight() { TryMove(ESokobanDirection::East); }
    void Restart();
    FVector CellCenter(FIntPoint Cell, double Height) const;
    UStaticMeshComponent* AddShape(const FSokobanVisualStyle& Style, UStaticMesh* DefaultMesh, FVector Position, FVector Scale, FLinearColor Color);

    UPROPERTY() TObjectPtr<UCameraComponent> BoardCamera;
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
    UPROPERTY() TObjectPtr<UMaterialInterface> ShapeMaterial;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Shapes;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> PlayerMesh;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ShadowMesh;
    TArray<TArray<UStaticMeshComponent*>> BoxMeshes;
    FSokobanState VisualState;
    bool bRebuilding = false;
    FString LoadError;
};

UCLASS()
class MYSOKOBANGAME_API ASokobanMvpHUD : public AHUD
{
    GENERATED_BODY()
    void DrawHUD() override;
    TWeakObjectPtr<ASokobanMvpBoard> Board;
};

UCLASS()
class MYSOKOBANGAME_API ASokobanMvpGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ASokobanMvpGameMode();
};

#include "SokobanBoard.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"

ASokobanBoard::ASokobanBoard()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("GridOrigin"));
}

bool ASokobanBoard::LoadLevel(USokobanLevelAsset* Asset, FString& Error)
{
    if (bDispatching) { Error = TEXT("Cannot load during a board event."); return false; }
    if (!Asset) { Error = TEXT("Assign a level asset."); return false; }
    if (!Rules.Initialize(Asset->Level, Error)) return false;
    LevelAsset = Asset;
    TGuardValue<bool> Guard(bDispatching, true);
    OnLevelLoaded.Broadcast();
    if (Rules.GetState().bWon) OnWon.Broadcast();
    return true;
}

bool ASokobanBoard::ResetLevel(FString& Error)
{
    return LoadLevel(LevelAsset, Error);
}

UTexture2D* ASokobanBoard::GetHintImage() const
{
    return LevelAsset ? LevelAsset->HintImage.Get() : nullptr;
}

FSokobanMove ASokobanBoard::TryMove(ESokobanDirection Direction)
{
    if (bDispatching)
    {
        FSokobanMove Rejected;
        Rejected.Direction = Direction;
        Rejected.PlayerFrom = Rejected.PlayerTo = Rules.GetState().Player;
        Rejected.bWon = Rules.GetState().bWon;
        return Rejected;
    }
    const FSokobanMove Move = Rules.TryMove(Direction);
    if (Move.bMoved)
    {
        TGuardValue<bool> Guard(bDispatching, true);
        OnMoveCommitted.Broadcast(Move);
        if (Move.bWon) OnWon.Broadcast();
    }
    return Move;
}

FVector ASokobanBoard::GridToWorld(FIntPoint Cell) const
{
    return GetActorTransform().TransformPosition(FVector(Cell.X * CellSize, Cell.Y * CellSize, 0));
}

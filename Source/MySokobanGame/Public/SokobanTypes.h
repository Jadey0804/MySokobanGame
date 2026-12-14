#pragma once

#include "CoreMinimal.h"
#include "SokobanTypes.generated.h"

UENUM(BlueprintType)
enum class ESokobanDirection : uint8 { North, East, South, West };

UENUM(BlueprintType)
enum class ESokobanFace : uint8 { Both, Gold, Black };

USTRUCT(BlueprintType)
struct MYSOKOBANGAME_API FSokobanBoxFaces
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) ESokobanFace North = ESokobanFace::Both;
    UPROPERTY(EditAnywhere) ESokobanFace East = ESokobanFace::Both;
    UPROPERTY(EditAnywhere) ESokobanFace South = ESokobanFace::Both;
    UPROPERTY(EditAnywhere) ESokobanFace West = ESokobanFace::Both;

    ESokobanFace& Face(ESokobanDirection Side);
    ESokobanFace Face(ESokobanDirection Side) const;
};

USTRUCT(BlueprintType)
struct MYSOKOBANGAME_API FSokobanLevel
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) FIntPoint Size = FIntPoint(8, 8);
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FIntPoint PlayerStart = FIntPoint(0, 0);
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FIntPoint> Walls;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FIntPoint> Voids;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FIntPoint> Goals;
    // Array index is the stable box ID; movement never reorders this array.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FIntPoint> Boxes;
    // Empty keeps old assets pushable from all sides. Otherwise indices match Boxes.
    UPROPERTY(EditAnywhere) TArray<FSokobanBoxFaces> BoxFaces;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) int32 ShadowDelay = 0;
};

USTRUCT(BlueprintType)
struct MYSOKOBANGAME_API FSokobanState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FIntPoint Player = FIntPoint::ZeroValue;
    UPROPERTY(BlueprintReadOnly) TArray<FIntPoint> Boxes;
    UPROPERTY(BlueprintReadOnly) bool bShadowActive = false;
    UPROPERTY(BlueprintReadOnly) FIntPoint Shadow = FIntPoint::ZeroValue;
    UPROPERTY(BlueprintReadOnly) int32 Steps = 0;
    UPROPERTY(BlueprintReadOnly) int32 ShadowSteps = 0;
    UPROPERTY(BlueprintReadOnly) bool bWon = false;
};

USTRUCT(BlueprintType)
struct MYSOKOBANGAME_API FSokobanMove
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool bMoved = false;
    UPROPERTY(BlueprintReadOnly) ESokobanDirection Direction = ESokobanDirection::North;
    UPROPERTY(BlueprintReadOnly) FIntPoint PlayerFrom = FIntPoint::ZeroValue;
    UPROPERTY(BlueprintReadOnly) FIntPoint PlayerTo = FIntPoint::ZeroValue;
    UPROPERTY(BlueprintReadOnly) int32 BoxId = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly) FIntPoint BoxFrom = FIntPoint::ZeroValue;
    UPROPERTY(BlueprintReadOnly) FIntPoint BoxTo = FIntPoint::ZeroValue;
    UPROPERTY(BlueprintReadOnly) int32 ShadowBoxId = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly) bool bWon = false;
};

// No world, actors, input, or animation dependencies. Owns the authoritative state.
struct MYSOKOBANGAME_API FSokobanRules
{
    bool Initialize(const FSokobanLevel& InLevel, FString& OutError);
    FSokobanMove TryMove(ESokobanDirection Direction);
    const FSokobanState& GetState() const { return State; }
    bool IsInitialized() const { return bInitialized; }

private:
    int32 MoveActor(FIntPoint& Position, ESokobanDirection Direction, bool bShadow, bool& bMoved);
    bool IsFloor(FIntPoint Cell) const;
    bool IsWon() const;
    FSokobanLevel Level;
    FSokobanState State;
    TArray<ESokobanDirection> Recording;
    bool bInitialized = false;
};

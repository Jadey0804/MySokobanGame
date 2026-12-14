#include "SokobanTypes.h"

namespace
{
    FIntPoint DirectionDelta(ESokobanDirection Direction)
    {
        switch (Direction)
        {
        case ESokobanDirection::North: return {0, 1};
        case ESokobanDirection::East: return {1, 0};
        case ESokobanDirection::South: return {0, -1};
        case ESokobanDirection::West: return {-1, 0};
        }
        return FIntPoint::ZeroValue;
    }
}

ESokobanFace& FSokobanBoxFaces::Face(ESokobanDirection Side)
{
    switch (Side)
    {
    case ESokobanDirection::North: return North;
    case ESokobanDirection::East: return East;
    case ESokobanDirection::South: return South;
    default: return West;
    }
}

ESokobanFace FSokobanBoxFaces::Face(ESokobanDirection Side) const
{
    switch (Side)
    {
    case ESokobanDirection::North: return North;
    case ESokobanDirection::East: return East;
    case ESokobanDirection::South: return South;
    default: return West;
    }
}

bool FSokobanRules::IsFloor(FIntPoint Cell) const
{
    return Cell.X >= 0 && Cell.Y >= 0 && Cell.X < Level.Size.X && Cell.Y < Level.Size.Y
        && !Level.Walls.Contains(Cell) && !Level.Voids.Contains(Cell);
}

bool FSokobanRules::IsWon() const
{
    for (const FIntPoint Box : State.Boxes)
    {
        if (!Level.Goals.Contains(Box)) return false;
    }
    return !State.Boxes.IsEmpty();
}

bool FSokobanRules::Initialize(const FSokobanLevel& InLevel, FString& OutError)
{
    // Validate in a candidate so a failed load preserves the current game.
    FSokobanRules Candidate;
    Candidate.Level = InLevel;
    auto Fail = [&OutError](const TCHAR* Message) { OutError = Message; return false; };
    if (InLevel.Size.X <= 0 || InLevel.Size.Y <= 0)
        return Fail(TEXT("Grid dimensions must be positive."));
    if (InLevel.Boxes.IsEmpty() || InLevel.Boxes.Num() != InLevel.Goals.Num())
        return Fail(TEXT("Provide at least one box and exactly one goal per box."));
    if (InLevel.ShadowDelay < 0 || (!InLevel.BoxFaces.IsEmpty() && InLevel.BoxFaces.Num() != InLevel.Boxes.Num()))
        return Fail(TEXT("Use a nonnegative shadow delay and one face configuration per box."));

    TSet<FIntPoint> SeenWalls;
    for (const FIntPoint Wall : InLevel.Walls)
    {
        if (Wall.X < 0 || Wall.Y < 0 || Wall.X >= InLevel.Size.X || Wall.Y >= InLevel.Size.Y || SeenWalls.Contains(Wall))
            return Fail(TEXT("Walls must be unique and inside the grid."));
        SeenWalls.Add(Wall);
    }
    for (const FIntPoint Void : InLevel.Voids)
    {
        if (Void.X < 0 || Void.Y < 0 || Void.X >= InLevel.Size.X || Void.Y >= InLevel.Size.Y || SeenWalls.Contains(Void))
            return Fail(TEXT("Voids must be unique, inside the grid, and separate from walls."));
        SeenWalls.Add(Void);
    }
    if (!Candidate.IsFloor(InLevel.PlayerStart)) return Fail(TEXT("Player must start on floor."));
    TSet<FIntPoint> SeenBoxes;
    for (const FIntPoint Box : InLevel.Boxes)
    {
        if (!Candidate.IsFloor(Box) || Box == InLevel.PlayerStart || SeenBoxes.Contains(Box))
            return Fail(TEXT("Boxes must occupy unique floor cells without the player."));
        SeenBoxes.Add(Box);
    }
    TSet<FIntPoint> SeenGoals;
    for (const FIntPoint Goal : InLevel.Goals)
    {
        if (!Candidate.IsFloor(Goal) || SeenGoals.Contains(Goal))
            return Fail(TEXT("Goals must occupy unique floor cells."));
        SeenGoals.Add(Goal);
    }
    Candidate.State.Player = InLevel.PlayerStart;
    Candidate.State.Boxes = InLevel.Boxes;
    Candidate.State.bWon = Candidate.IsWon();
    Candidate.bInitialized = true;
    *this = MoveTemp(Candidate);
    OutError.Reset();
    return true;
}

int32 FSokobanRules::MoveActor(FIntPoint& Position, ESokobanDirection Direction, bool bShadow, bool& bMoved)
{
    const FIntPoint Delta = DirectionDelta(Direction);
    const FIntPoint Destination = Position + Delta;
    if (Delta == FIntPoint::ZeroValue || !IsFloor(Destination)) return INDEX_NONE;
    const int32 BoxId = State.Boxes.IndexOfByKey(Destination);
    if (BoxId != INDEX_NONE)
    {
        const FIntPoint BoxDestination = Destination + Delta;
        if (!IsFloor(BoxDestination) || State.Boxes.Contains(BoxDestination)
            || (Level.ShadowDelay > 0 && !State.bShadowActive && BoxDestination == Level.PlayerStart)
            || (State.bShadowActive && BoxDestination == (bShadow ? State.Player : State.Shadow))) return INDEX_NONE;
        if (Level.BoxFaces.IsValidIndex(BoxId))
        {
            const auto Side = static_cast<ESokobanDirection>((static_cast<uint8>(Direction) + 2) % 4);
            const ESokobanFace Permission = Level.BoxFaces[BoxId].Face(Side);
            if (Permission != ESokobanFace::Both && Permission != (bShadow ? ESokobanFace::Black : ESokobanFace::Gold))
                return INDEX_NONE;
        }
        State.Boxes[BoxId] = BoxDestination;
    }
    Position = Destination;
    bMoved = true;
    return BoxId;
}

FSokobanMove FSokobanRules::TryMove(ESokobanDirection Direction)
{
    FSokobanMove Result;
    Result.Direction = Direction;
    Result.PlayerFrom = Result.PlayerTo = State.Player;
    Result.bWon = State.bWon;
    if (!bInitialized || State.bWon) return Result;

    Result.BoxId = MoveActor(State.Player, Direction, false, Result.bMoved);
    if (!Result.bMoved) return Result;
    Result.PlayerTo = State.Player;
    if (Result.BoxId != INDEX_NONE)
    {
        Result.BoxFrom = State.Player;
        Result.BoxTo = State.Boxes[Result.BoxId];
    }
    ++State.Steps;
    if (State.bShadowActive && Recording.IsValidIndex(State.ShadowSteps))
    {
        bool bShadowMoved = false;
        Result.ShadowBoxId = MoveActor(State.Shadow, Recording[State.ShadowSteps++], true, bShadowMoved);
    }
    else if (!State.bShadowActive && Level.ShadowDelay > 0)
    {
        Recording.Add(Direction);
        if (Recording.Num() == Level.ShadowDelay)
        {
            State.bShadowActive = true;
            State.Shadow = Level.PlayerStart;
        }
    }
    State.bWon = IsWon();
    Result.bWon = State.bWon;
    return Result;
}

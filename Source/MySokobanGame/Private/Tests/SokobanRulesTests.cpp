#include "SokobanTypes.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
FSokobanLevel MakeLevel()
{
    FSokobanLevel L;
    L.Size = FIntPoint(5, 5);
    L.PlayerStart = FIntPoint(1, 1);
    L.Boxes = { FIntPoint(2, 1) };
    L.Goals = { FIntPoint(4, 1) };
    return L;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSokobanMovementTest, "Sokoban.Rules.Movement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSokobanMovementTest::RunTest(const FString& Parameters)
{
    FSokobanRules R;
    FString Error;
    FSokobanLevel L = MakeLevel();
    L.Walls = { FIntPoint(1, 2) };
    TestTrue(TEXT("Load"), R.Initialize(L, Error));
    TestFalse(TEXT("Wall blocks"), R.TryMove(ESokobanDirection::North).bMoved);
    TestEqual(TEXT("Blocked player unchanged"), R.GetState().Player, L.PlayerStart);
    TestTrue(TEXT("South walk"), R.TryMove(ESokobanDirection::South).bMoved);
    TestFalse(TEXT("Boundary blocks"), R.TryMove(ESokobanDirection::South).bMoved);
    TestTrue(TEXT("West walk"), R.TryMove(ESokobanDirection::West).bMoved);
    TestFalse(TEXT("West boundary"), R.TryMove(ESokobanDirection::West).bMoved);
    TestTrue(TEXT("North walk"), R.TryMove(ESokobanDirection::North).bMoved);
    TestTrue(TEXT("East walk"), R.TryMove(ESokobanDirection::East).bMoved);
    TestEqual(TEXT("Walking never pulls box"), R.GetState().Boxes[0], L.Boxes[0]);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSokobanPushTest, "Sokoban.Rules.PushAndWin",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSokobanPushTest::RunTest(const FString& Parameters)
{
    FSokobanRules R;
    FString Error;
    auto L = MakeLevel();
    TestTrue(TEXT("Load"), R.Initialize(L, Error));
    const auto Move = R.TryMove(ESokobanDirection::East);
    TestTrue(TEXT("Push accepted"), Move.bMoved);
    TestEqual(TEXT("Stable box ID"), Move.BoxId, 0);
    TestEqual(TEXT("Box from"), Move.BoxFrom, FIntPoint(2, 1));
    TestEqual(TEXT("Box to"), Move.BoxTo, FIntPoint(3, 1));
    TestEqual(TEXT("Player enters old box cell"), R.GetState().Player, FIntPoint(2, 1));
    TestFalse(TEXT("Not yet won"), R.GetState().bWon);
    TestTrue(TEXT("Last push wins"), R.TryMove(ESokobanDirection::East).bWon);
    TestFalse(TEXT("Won board stops"), R.TryMove(ESokobanDirection::West).bMoved);
    TestTrue(TEXT("Reset"), R.Initialize(L, Error));
    TestFalse(TEXT("Reset clears win"), R.GetState().bWon);
    TestEqual(TEXT("Reset position"), R.GetState().Player, L.PlayerStart);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSokobanBlockedPushTest, "Sokoban.Rules.BlockedPush",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSokobanBlockedPushTest::RunTest(const FString& Parameters)
{
    FString Error;
    for (int32 Case = 0; Case < 3; ++Case)
    {
        auto L = MakeLevel();
        if (Case == 0) L.Walls.Add(FIntPoint(3, 1));
        if (Case == 1) { L.Boxes.Add(FIntPoint(3, 1)); L.Goals.Add(FIntPoint(0, 0)); }
        if (Case == 2) { L.Size.X = 3; L.Goals[0] = FIntPoint(0, 0); }
        FSokobanRules R;
        TestTrue(TEXT("Valid blocked-push fixture"), R.Initialize(L, Error));
        TestFalse(TEXT("Wall / box / boundary rejects push"), R.TryMove(ESokobanDirection::East).bMoved);
        TestEqual(TEXT("Player unchanged"), R.GetState().Player, L.PlayerStart);
        TestTrue(TEXT("All boxes unchanged"), R.GetState().Boxes == L.Boxes);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSokobanValidationTest, "Sokoban.Rules.ValidationAndReplay",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSokobanValidationTest::RunTest(const FString& Parameters)
{
    FString Error;
    FSokobanRules R;
    TestFalse(TEXT("Unloaded board cannot move"), R.TryMove(ESokobanDirection::East).bMoved);
    const auto L = MakeLevel();
    TestTrue(TEXT("Load"), R.Initialize(L, Error));
    for (int32 Case = 0; Case < 8; ++Case)
    {
        auto Bad = L;
        switch (Case)
        {
        case 0: Bad.Size.X = 0; break;
        case 1: Bad.Boxes.Reset(); break;
        case 2: Bad.PlayerStart = Bad.Boxes[0]; break;
        case 3: Bad.Walls.Add(Bad.Boxes[0]); break;
        case 4: Bad.Boxes.Add(FIntPoint(2, 1)); Bad.Goals.Add(FIntPoint(0, 0)); break;
        case 5: Bad.Goals[0] = FIntPoint(9, 9); break;
        case 6: Bad.Goals.Add(FIntPoint(4, 1)); Bad.Boxes.Add(FIntPoint(0, 0)); break;
        case 7: Bad.Walls.Add(FIntPoint(-1, 0)); break;
        }
        TestFalse(TEXT("Reject invalid level"), R.Initialize(Bad, Error));
        TestFalse(TEXT("Diagnostic supplied"), Error.IsEmpty());
        TestEqual(TEXT("Failed load preserves state"), R.GetState().Player, L.PlayerStart);
    }
    FSokobanRules Replay;
    TestTrue(TEXT("Second independent runtime"), Replay.Initialize(L, Error));
    const ESokobanDirection Commands[] = { ESokobanDirection::North, ESokobanDirection::South,
        ESokobanDirection::East, ESokobanDirection::East };
    for (auto Command : Commands) { R.TryMove(Command); Replay.TryMove(Command); }
    TestEqual(TEXT("Replay player"), R.GetState().Player, Replay.GetState().Player);
    TestTrue(TEXT("Replay boxes"), R.GetState().Boxes == Replay.GetState().Boxes);
    TestTrue(TEXT("Replay win"), Replay.GetState().bWon);
    auto Multi = L;
    Multi.Boxes.Add(FIntPoint(0, 0)); Multi.Goals.Add(FIntPoint(0, 0));
    TestTrue(TEXT("Partly solved load"), R.Initialize(Multi, Error));
    TestFalse(TEXT("One of two goals insufficient"), R.GetState().bWon);
    R.TryMove(ESokobanDirection::East);
    TestTrue(TEXT("All boxes required"), R.TryMove(ESokobanDirection::East).bWon);
    Multi.Boxes = Multi.Goals;
    TestTrue(TEXT("Solved level load"), R.Initialize(Multi, Error));
    TestTrue(TEXT("Initial victory"), R.GetState().bWon);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSokobanShadowReplayTest, "Sokoban.Rules.ShadowReplay",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSokobanShadowReplayTest::RunTest(const FString& Parameters)
{
    using D = ESokobanDirection;
    FSokobanLevel L;
    L.Size = FIntPoint(6, 5);
    L.PlayerStart = FIntPoint(1, 1);
    L.ShadowDelay = 2;
    L.Boxes = {FIntPoint(3, 1)};
    L.Goals = {FIntPoint(5, 4)};
    L.Voids = {FIntPoint(1, 0)};
    L.BoxFaces.AddDefaulted_GetRef().West = ESokobanFace::Gold;
    FSokobanRules Rules;
    FString Error;
    if (!TestTrue(TEXT("Initialize"), Rules.Initialize(L, Error))) return false;
    TestFalse(TEXT("Void blocks player"), Rules.TryMove(D::South).bMoved);
    TestEqual(TEXT("Blocked input does not record"), Rules.GetState().Steps, 0);
    Rules.TryMove(D::East);
    TestFalse(TEXT("No shadow after one step"), Rules.GetState().bShadowActive);
    TestTrue(TEXT("Player pushes gold west face"), Rules.TryMove(D::East).bMoved);
    TestTrue(TEXT("Spawns after N"), Rules.GetState().bShadowActive);
    TestEqual(TEXT("Spawns at start"), Rules.GetState().Shadow, L.PlayerStart);
    TestEqual(TEXT("Replay starts on following turn"), Rules.GetState().ShadowSteps, 0);
    Rules.TryMove(D::North);
    Rules.TryMove(D::East);
    const FIntPoint LastShadow = Rules.GetState().Shadow;
    Rules.TryMove(D::North);
    TestEqual(TEXT("Only first N commands replay"), Rules.GetState().ShadowSteps, 2);
    TestEqual(TEXT("Shadow stays after replay"), Rules.GetState().Shadow, LastShadow);
    TestTrue(TEXT("Reset succeeds"), Rules.Initialize(L, Error));
    TestFalse(TEXT("Reset clears shadow"), Rules.GetState().bShadowActive);
    L.BoxFaces[0].West = ESokobanFace::Black;
    TestTrue(TEXT("Reload black face"), Rules.Initialize(L, Error));
    Rules.TryMove(D::East);
    TestFalse(TEXT("Player cannot push black face"), Rules.TryMove(D::East).bMoved);
    return true;
}
#endif

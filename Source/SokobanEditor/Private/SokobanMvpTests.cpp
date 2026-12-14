#include "SokobanMvpBoard.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "EngineUtils.h"
#include "Engine/Texture2D.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace
{
    ASokobanMvpBoard* FindBoard()
    {
        UWorld* World = GEditor->PlayWorld;
        if (!World) return nullptr;
        for (TActorIterator<ASokobanMvpBoard> It(World); It; ++It) return *It;
        return nullptr;
    }

    class FDemoKey : public IAutomationLatentCommand
    {
    public:
        explicit FDemoKey(FKey InKey) : Key(InKey) {}
        bool Update() override
        {
            UWorld* World = GEditor->PlayWorld;
            APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
            if (!Controller) return true;
            Controller->InputKey(FInputKeyParams(Key, bPressed ? IE_Released : IE_Pressed, bPressed ? 0.0 : 1.0));
            if (bPressed) return true;
            bPressed = true;
            return false;
        }
    private:
        FKey Key;
        bool bPressed = false;
    };
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckDemoStart, FAutomationTestBase*, Test);
bool FCheckDemoStart::Update()
{
    ASokobanMvpBoard* Board = FindBoard();
    if (!Test->TestNotNull(TEXT("Runtime board exists"), Board)) return true;
    Test->TestTrue(TEXT("Asset loaded"), Board->IsInitialized());
    // A user's map can select a different puzzle. Exercise the known demo in PIE only.
    auto* Demo = LoadObject<USokobanLevelAsset>(nullptr, TEXT("/Game/SokobanMVP/Levels/DA_ShadowDemo.DA_ShadowDemo"));
    if (!Test->TestNotNull(TEXT("Demo fixture exists"), Demo)) return true;
    FString Error;
    Test->TestTrue(TEXT("Load known demo without changing the saved map"), Board->LoadLevel(Demo, Error));
    auto* HintLevel = NewObject<USokobanLevelAsset>();
    HintLevel->Level = Demo->Level;
    HintLevel->HintImage = NewObject<UTexture2D>(HintLevel);
    Test->TestTrue(TEXT("Load level with a hint"), Board->LoadLevel(HintLevel, Error));
    Test->TestTrue(TEXT("Blueprint gets the selected level hint"), Board->GetHintImage() == HintLevel->HintImage.Get());
    auto* OtherHintLevel = NewObject<USokobanLevelAsset>();
    OtherHintLevel->Level = Demo->Level;
    OtherHintLevel->HintImage = NewObject<UTexture2D>(OtherHintLevel);
    Test->TestTrue(TEXT("Switch hint level"), Board->LoadLevel(OtherHintLevel, Error));
    Test->TestTrue(TEXT("Switch returns the new hint"), Board->GetHintImage() == OtherHintLevel->HintImage.Get());
    OtherHintLevel->HintImage = nullptr;
    Test->TestNull(TEXT("An unconfigured hint returns null"), Board->GetHintImage());
    Test->TestTrue(TEXT("Restore demo fixture"), Board->LoadLevel(Demo, Error));
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    Board->PlayerStyle.Mesh = Cube;
    Board->PlayerStyle.ScaleMultiplier = FVector(1.2);
    Board->PlayerStyle.OffsetInCells = FVector(0, 0, .1);
    Board->PlayerStyle.Rotation = FRotator(0, 35, 0);
    Board->PlayerStyle.bApplyTint = false;
    UStaticMeshComponent* PreviousVisual = Board->GetPlayerVisual();
    Test->TestTrue(TEXT("Reset applies configured art"), Board->ResetLevel(Error));
    auto* Visual = Board->GetPlayerVisual();
    if (Test->TestNotNull(TEXT("Player visual is available to Blueprint"), Visual))
    {
        Test->TestTrue(TEXT("Configured mesh applied"), Visual->GetStaticMesh() == Cube);
        Test->TestTrue(TEXT("Old component was replaced"), PreviousVisual != Visual);
        Test->TestTrue(TEXT("Art scale applied"), Visual->GetRelativeScale3D().Equals(FVector(.59 * 1.2)));
        Test->TestTrue(TEXT("Art offset applied"), FMath::IsNearlyEqual(Visual->GetRelativeLocation().Z, 41.0));
        Test->TestTrue(TEXT("Authored material preserved without tint"), Visual->GetMaterial(0) == Cube->GetMaterial(0));
    }
    Test->TestNotNull(TEXT("Box body accessible"), Board->GetBoxVisual(0));
    Test->TestNotNull(TEXT("Box edge accessible"), Board->GetBoxFaceVisual(0, ESokobanDirection::East));
    Board->bPresentationBusy = true;
    Test->TestFalse(TEXT("Animation gate blocks another command"), Board->TryMove(ESokobanDirection::East).bMoved);
    Test->TestEqual(TEXT("Animation gate preserves steps"), Board->GetState().Steps, 0);
    Board->bPresentationBusy = false;
    APlayerController* Controller = Board->GetWorld()->GetFirstPlayerController();
    if (Test->TestNotNull(TEXT("Player controller exists"), Controller))
        Test->TestTrue(TEXT("Player sees board camera"), Controller->GetViewTarget() == Board);
    return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FCheckDemoProgress, FAutomationTestBase*, Test, bool, bAfterRestart);
bool FCheckDemoProgress::Update()
{
    ASokobanMvpBoard* Board = FindBoard();
    if (!Test->TestNotNull(TEXT("Runtime board exists"), Board)) return true;
    const FSokobanState State = Board->GetState();
    Test->TestEqual(TEXT("Expected win state"), State.bWon, !bAfterRestart);
    Test->TestEqual(TEXT("Steps after play or reset"), State.Steps, bAfterRestart ? 0 : 8);
    Test->TestEqual(TEXT("Shadow commands played"), State.ShadowSteps, bAfterRestart ? 0 : 2);
    if (Test->TestEqual(TEXT("One demo box"), State.Boxes.Num(), 1))
        Test->TestEqual(TEXT("Box coordinate"), State.Boxes[0], bAfterRestart ? FIntPoint(3, 2) : FIntPoint(2, 3));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSokobanDemoPlayTest, "Sokoban.MVP.PlayDemo",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSokobanDemoPlayTest::RunTest(const FString&)
{
    if (!AutomationOpenMap(TEXT("/Game/SokobanMVP/L_SokobanMVP"))) return false;
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.f));
    ADD_LATENT_AUTOMATION_COMMAND(FCheckDemoStart(this));
    for (const FKey Key : {EKeys::D, EKeys::S, EKeys::S, EKeys::D, EKeys::D, EKeys::W, EKeys::A, EKeys::W})
        ADD_LATENT_AUTOMATION_COMMAND(FDemoKey(Key));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.1f));
    ADD_LATENT_AUTOMATION_COMMAND(FCheckDemoProgress(this, false));
    ADD_LATENT_AUTOMATION_COMMAND(FDemoKey(EKeys::R));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.1f));
    ADD_LATENT_AUTOMATION_COMMAND(FCheckDemoProgress(this, true));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}

#endif

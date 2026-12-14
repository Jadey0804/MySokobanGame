#include "SokobanMvpBoard.h"

#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FVector FaceOffsets[] = {{0, .28, 0}, {.28, 0, 0}, {0, -.28, 0}, {-.28, 0, 0}};
}

ASokobanMvpBoard::ASokobanMvpBoard()
{
    BoardCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("BoardCamera"));
    BoardCamera->SetupAttachment(GetRootComponent());
    BoardCamera->SetProjectionMode(ECameraProjectionMode::Orthographic);
    BoardCamera->SetRelativeRotation(FRotator(-90, -90, 0));
    BoardCamera->SetAspectRatio(16.f / 9.f);
    BoardCamera->SetConstraintAspectRatio(true);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialAsset(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Cube = CubeAsset.Object;
    Sphere = SphereAsset.Object;
    ShapeMaterial = MaterialAsset.Object;
}

void ASokobanMvpBoard::BeginPlay()
{
    Super::BeginPlay();
    OnLevelLoaded.AddDynamic(this, &ASokobanMvpBoard::Rebuild);
    OnMoveCommitted.AddDynamic(this, &ASokobanMvpBoard::UpdatePieces);
    Restart();
    GetWorldTimerManager().SetTimerForNextTick(this, &ASokobanMvpBoard::StartControls);
}

void ASokobanMvpBoard::StartControls()
{
    APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0);
    if (!Controller) return;
    Controller->SetViewTarget(this);
    EnableInput(Controller);
    InputComponent->BindKey(EKeys::W, IE_Pressed, this, &ASokobanMvpBoard::MoveUp);
    InputComponent->BindKey(EKeys::S, IE_Pressed, this, &ASokobanMvpBoard::MoveDown);
    InputComponent->BindKey(EKeys::A, IE_Pressed, this, &ASokobanMvpBoard::MoveLeft);
    InputComponent->BindKey(EKeys::D, IE_Pressed, this, &ASokobanMvpBoard::MoveRight);
    InputComponent->BindKey(EKeys::Up, IE_Pressed, this, &ASokobanMvpBoard::MoveUp);
    InputComponent->BindKey(EKeys::Down, IE_Pressed, this, &ASokobanMvpBoard::MoveDown);
    InputComponent->BindKey(EKeys::Left, IE_Pressed, this, &ASokobanMvpBoard::MoveLeft);
    InputComponent->BindKey(EKeys::Right, IE_Pressed, this, &ASokobanMvpBoard::MoveRight);
    InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ASokobanMvpBoard::Restart);
}

void ASokobanMvpBoard::Restart()
{
    ResetLevel(LoadError);
}

FVector ASokobanMvpBoard::CellCenter(FIntPoint Cell, double Height) const
{
    return FVector(Cell.X, Cell.Y, Height) * CellSize;
}

UStaticMeshComponent* ASokobanMvpBoard::AddShape(const FSokobanVisualStyle& Style, UStaticMesh* DefaultMesh, FVector Position, FVector Scale, FLinearColor Color)
{
    auto* Component = NewObject<UStaticMeshComponent>(this);
    Component->SetupAttachment(GetRootComponent());
    Component->SetStaticMesh(Style.Mesh ? Style.Mesh.Get() : DefaultMesh);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->SetRelativeLocation(Position + Style.OffsetInCells * CellSize);
    Component->SetRelativeRotation(Style.Rotation);
    Component->SetRelativeScale3D(Scale * Style.ScaleMultiplier * (CellSize / 100.0));
    UMaterialInterface* BaseMaterial = Style.Material ? Style.Material.Get() :
        (Style.Mesh ? Component->GetMaterial(0) : ShapeMaterial.Get());
    if (BaseMaterial) Component->SetMaterial(0, BaseMaterial);
    if (Style.bApplyTint && BaseMaterial)
    {
        if (auto* Material = Component->CreateDynamicMaterialInstance(0, BaseMaterial))
            Material->SetVectorParameterValue(Style.TintParameter, Color);
    }
    Component->RegisterComponent();
    Shapes.Add(Component);
    return Component;
}

void ASokobanMvpBoard::Rebuild()
{
    TGuardValue<bool> Guard(bRebuilding, true);
    bPresentationBusy = false;
    BoxMeshes.Reset();
    for (UStaticMeshComponent* Shape : Shapes) Shape->DestroyComponent();
    Shapes.Reset();
    const FSokobanLevel& Level = LevelAsset->Level;
    // The board's actor origin is a corner. Keep the projection centered on the camera.
    BoardCamera->SetAutoCalculateOrthoPlanes(false);
    BoardCamera->SetUpdateOrthoPlanes(false);
    BoardCamera->SetOrthoNearClipPlane(1.f);
    BoardCamera->SetOrthoFarClipPlane(25.f * CellSize);
    BoardCamera->SetRelativeLocation(FVector((Level.Size.X - 1) * .5, (Level.Size.Y - 1) * .5, 12) * CellSize);
    BoardCamera->OrthoWidth = 1.15f * CellSize * FMath::Max(float(Level.Size.X), Level.Size.Y * (16.f / 9.f));
    for (int32 Y = 0; Y < Level.Size.Y; ++Y)
    {
        for (int32 X = 0; X < Level.Size.X; ++X)
        {
            const FIntPoint Cell(X, Y);
            if (Level.Voids.Contains(Cell)) continue;
            const FLinearColor Tile = (X + Y) % 2 ? FLinearColor(.22f, .26f, .3f) : FLinearColor(.30f, .34f, .38f);
            AddShape(FloorStyle, Cube, CellCenter(Cell, -.065), FVector(.98, .98, .12), Tile);
            if (Level.Walls.Contains(Cell))
                AddShape(WallStyle, Cube, CellCenter(Cell, .2), FVector(.95, .95, .4), FLinearColor(.08f, .11f, .15f));
            if (Level.Goals.Contains(Cell))
                AddShape(GoalStyle, Cube, CellCenter(Cell, .02), FVector(.85, .85, .04), FLinearColor(.03f, .7f, .32f));
        }
    }
    PlayerMesh = AddShape(PlayerStyle, Sphere, FVector::ZeroVector, FVector(.59), PlayerColor);
    ShadowMesh = AddShape(ShadowStyle, Sphere, FVector::ZeroVector, FVector(.52), ShadowColor);
    for (int32 Id = 0; Id < Level.Boxes.Num(); ++Id)
    {
        auto& Parts = BoxMeshes.AddDefaulted_GetRef();
        Parts.Add(AddShape(BoxStyle, Cube, FVector::ZeroVector, FVector(.68, .68, .48), FLinearColor(.32f, .21f, .12f)));
        for (int32 Side = 0; Side < 4; ++Side)
        {
            const FVector Scale = Side % 2 ? FVector(.10, .44, .045) : FVector(.44, .10, .045);
            const ESokobanFace Face = Level.BoxFaces.IsValidIndex(Id)
                ? Level.BoxFaces[Id].Face(static_cast<ESokobanDirection>(Side)) : ESokobanFace::Both;
            const FLinearColor Color = Face == ESokobanFace::Gold ? PlayerColor : Face == ESokobanFace::Black ? ShadowColor : BothFaceColor;
            Parts.Add(AddShape(BoxFaceStyle, Cube, FVector::ZeroVector, Scale, Color));
        }
    }
    UpdatePieces(FSokobanMove());
    OnVisualsReady(VisualState);
}

void ASokobanMvpBoard::UpdatePieces(FSokobanMove Move)
{
    const FSokobanState State = GetState();
    PlayerMesh->SetRelativeLocation(CellCenter(State.Player, .31) + PlayerStyle.OffsetInCells * CellSize);
    ShadowMesh->SetVisibility(State.bShadowActive);
    FVector ShadowLocation = CellCenter(State.Shadow, .27) + ShadowStyle.OffsetInCells * CellSize;
    if (State.Shadow == State.Player) ShadowLocation.X += CellSize * .27;
    ShadowMesh->SetRelativeLocation(ShadowLocation);
    for (int32 Id = 0; Id < State.Boxes.Num(); ++Id)
    {
        BoxMeshes[Id][0]->SetRelativeLocation(CellCenter(State.Boxes[Id], .25) + BoxStyle.OffsetInCells * CellSize);
        for (int32 Side = 0; Side < 4; ++Side)
            BoxMeshes[Id][Side + 1]->SetRelativeLocation(CellCenter(State.Boxes[Id], .50) + (FaceOffsets[Side] + BoxFaceStyle.OffsetInCells) * CellSize);
    }
    const FSokobanState PreviousState = VisualState;
    VisualState = State;
    if (!bRebuilding) OnVisualsUpdated(Move, PreviousState, State);
}

UStaticMeshComponent* ASokobanMvpBoard::GetBoxVisual(int32 BoxId) const
{
    return BoxMeshes.IsValidIndex(BoxId) ? BoxMeshes[BoxId][0] : nullptr;
}

UStaticMeshComponent* ASokobanMvpBoard::GetBoxFaceVisual(int32 BoxId, ESokobanDirection Side) const
{
    const int32 Index = static_cast<uint8>(Side) + 1;
    return BoxMeshes.IsValidIndex(BoxId) && BoxMeshes[BoxId].IsValidIndex(Index) ? BoxMeshes[BoxId][Index] : nullptr;
}

FSokobanMove ASokobanMvpBoard::TryMove(ESokobanDirection Direction)
{
    if (!bPresentationBusy) return Super::TryMove(Direction);
    FSokobanMove Result;
    Result.Direction = Direction;
    Result.PlayerFrom = Result.PlayerTo = GetState().Player;
    Result.bWon = GetState().bWon;
    return Result;
}

FString ASokobanMvpBoard::GetStatus() const
{
    if (!LoadError.IsEmpty()) return LoadError;
    const FSokobanState State = GetState();
    if (State.bWon) return TEXT("Solved!  R to restart");
    const int32 Delay = LevelAsset ? LevelAsset->Level.ShadowDelay : 0;
    if (Delay <= 0) return FString::Printf(TEXT("Steps: %d"), State.Steps);
    return State.bShadowActive
        ? FString::Printf(TEXT("Steps: %d  |  Shadow replay: %d/%d"), State.Steps, State.ShadowSteps, Delay)
        : FString::Printf(TEXT("Steps: %d  |  Recording: %d/%d"), State.Steps, State.Steps, Delay);
}

void ASokobanMvpHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Board.IsValid())
    {
        for (TActorIterator<ASokobanMvpBoard> It(GetWorld()); It; ++It) { Board = *It; break; }
    }
    if (Board.IsValid())
    {
        DrawText(Board->GetStatus(), FLinearColor::White, 24, 24, nullptr, 1.4f);
        DrawText(TEXT("WASD / Arrows: move    R: restart    Gold/black edges: push permissions"), FLinearColor::White, 24, 52);
    }
}

ASokobanMvpGameMode::ASokobanMvpGameMode()
{
    DefaultPawnClass = nullptr;
    SpectatorClass = nullptr;
    HUDClass = ASokobanMvpHUD::StaticClass();
}

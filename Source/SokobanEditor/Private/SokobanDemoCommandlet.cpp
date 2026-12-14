#include "SokobanDemoCommandlet.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/DirectionalLightComponent.h"
#include "FileHelpers.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "SokobanMvpBoard.h"
#include "UObject/SavePackage.h"

int32 USokobanDemoCommandlet::Main(const FString& Params)
{
    const FString MapPath = TEXT("/Game/SokobanMVP/L_SokobanMVP");
    const FString LevelPath = TEXT("/Game/SokobanMVP/Levels/DA_ShadowDemo");
    if (FPackageName::DoesPackageExist(MapPath) || FPackageName::DoesPackageExist(LevelPath))
    {
        UE_LOG(LogTemp, Error, TEXT("Demo map or level already exists. Existing assets were preserved."));
        return 1;
    }
    UPackage* LevelPackage = CreatePackage(*LevelPath);
    auto* Asset = NewObject<USokobanLevelAsset>(LevelPackage, TEXT("DA_ShadowDemo"), RF_Public | RF_Standalone | RF_Transactional);
    FSokobanLevel& Level = Asset->Level;
    Level.Size = FIntPoint(6, 5);
    Level.PlayerStart = FIntPoint(1, 1);
    Level.Boxes = {FIntPoint(3, 2)};
    Level.Goals = {FIntPoint(2, 3)};
    Level.Voids = {FIntPoint(0, 0), FIntPoint(5, 0), FIntPoint(0, 4), FIntPoint(5, 4)};
    Level.ShadowDelay = 6;
    FSokobanBoxFaces& Faces = Level.BoxFaces.AddDefaulted_GetRef();
    Faces.North = Faces.West = Faces.South = ESokobanFace::Black;
    Faces.East = ESokobanFace::Gold;

    FSokobanRules Rules;
    FString Error;
    if (!Rules.Initialize(Level, Error))
    {
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 1;
    }
    using D = ESokobanDirection;
    for (const D Direction : {D::East, D::North, D::North, D::East, D::East, D::South, D::West, D::South})
    {
        if (!Rules.TryMove(Direction).bMoved) return 1;
    }
    if (!Rules.GetState().bWon) return 1;

    const FString LevelFilename = FPackageName::LongPackageNameToFilename(LevelPath, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(LevelFilename), true);
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(LevelPackage, Asset, *LevelFilename, Args)) return 1;
    FAssetRegistryModule::AssetCreated(Asset);

    UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!World) return 1;
    World->GetWorldSettings()->DefaultGameMode = ASokobanMvpGameMode::StaticClass();
    World->SpawnActor<APlayerStart>(FVector(250, 200, 1200), FRotator(-90, 0, 0));
    auto* Board = World->SpawnActor<ASokobanMvpBoard>();
    Board->LevelAsset = Asset;
    Board->SetActorLabel(TEXT("SokobanBoard"));
    auto* Light = World->SpawnActor<ADirectionalLight>(FVector(100, 100, 700), FRotator(-65, -40, 0));
    Light->GetLightComponent()->SetIntensity(5.f);
    if (!UEditorLoadingAndSavingUtils::SaveMap(World, MapPath)) return 1;
    UE_LOG(LogTemp, Display, TEXT("Created %s with a verified eight-move solution."), *MapPath);
    return 0;
}

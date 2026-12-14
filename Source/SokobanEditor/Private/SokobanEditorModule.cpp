#include "Modules/ModuleManager.h"

#include "Framework/Docking/TabManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/AutomationTest.h"
#include "PropertyCustomizationHelpers.h"
#include "SokobanLevelAsset.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SokobanEditor"

namespace
{
    const FName TabName(TEXT("SokobanLevelEditor"));
    constexpr float CellPitch = 42.f;
    enum class EBrush { Floor, Wall, Void, Goal, Player, Box, Faces };

    FLinearColor GridColor(uint8 R, uint8 G, uint8 B)
    {
        return FLinearColor::FromSRGBColor(FColor(R, G, B));
    }

    const FLinearColor WallColor = GridColor(49, 57, 70);
    const FLinearColor FloorColor = GridColor(217, 228, 238);
    const FLinearColor VoidColor = GridColor(20, 25, 34);

    FString LocalizeValidationError(const FString& Error)
    {
        static const TMap<FString, FString> Messages = {
            {TEXT("Grid dimensions must be positive."), TEXT("地图的宽和高都必须大于零。")},
            {TEXT("Provide at least one box and exactly one goal per box."), TEXT("请至少放置一个箱子，并让终点数量与箱子数量相同。")},
            {TEXT("Use a nonnegative shadow delay and one face configuration per box."), TEXT("影子录制步数不能为负，每个箱子需要一份四面配置。")},
            {TEXT("Walls must be unique and inside the grid."), TEXT("墙体必须在网格内，且不能重复。")},
            {TEXT("Voids must be unique, inside the grid, and separate from walls."), TEXT("空地块必须在网格内，且不能重复或与墙体重叠。")},
            {TEXT("Player must start on floor."), TEXT("请把玩家出生点放在可通行地块上。")},
            {TEXT("Boxes must occupy unique floor cells without the player."), TEXT("箱子必须分别放在不同的可通行地块上，且不能与玩家出生点重叠。")},
            {TEXT("Goals must occupy unique floor cells."), TEXT("终点必须分别放在不同的可通行地块上。")}
        };
        if (const FString* Message = Messages.Find(Error)) return *Message;
        return TEXT("关卡校验未通过，请检查地图尺寸与地块配置。");
    }

    class SSokobanGrid : public SUniformGridPanel
    {
    public:
        TFunction<bool()> IsTerrainBrush;
        TFunction<FIntPoint()> GridSize;
        TFunction<void(FIntPoint)> BeginStroke;
        TFunction<void(FIntPoint)> ContinueStroke;
        TFunction<void(bool)> EndStroke;

    private:
        TOptional<FIntPoint> CellAt(const FGeometry& Geometry, const FPointerEvent& Event) const
        {
            const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
            const FVector2D Extent = Geometry.GetLocalSize();
            if (Local.X < 0 || Local.Y < 0 || Local.X >= Extent.X || Local.Y >= Extent.Y) return {};
            const FIntPoint Size = GridSize();
            return FIntPoint(FMath::FloorToInt(Local.X * Size.X / Extent.X), FMath::FloorToInt(Local.Y * Size.Y / Extent.Y));
        }

        FReply OnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !IsTerrainBrush()) return FReply::Unhandled();
            LastCell = CellAt(Geometry, Event);
            if (!LastCell.IsSet()) return FReply::Unhandled();
            StartCell = LastCell.GetValue();
            BeginStroke(StartCell);
            return FReply::Handled().CaptureMouse(SharedThis(this));
        }

        FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            if (!HasMouseCapture() || !Event.IsMouseButtonDown(EKeys::LeftMouseButton)) return FReply::Unhandled();
            const TOptional<FIntPoint> Cell = CellAt(Geometry, Event);
            if (Cell.IsSet() && Cell != LastCell)
            {
                const FIntPoint End = Cell.GetValue();
                const FIntPoint Start = LastCell.Get(End);
                const FIntPoint Delta = End - Start;
                const int32 Steps = FMath::Max(1, FMath::Max(FMath::Abs(Delta.X), FMath::Abs(Delta.Y)));
                for (int32 Step = 1; Step <= Steps; ++Step)
                {
                    ContinueStroke(Start + FIntPoint(FMath::RoundToInt(double(Delta.X) * Step / Steps),
                        FMath::RoundToInt(double(Delta.Y) * Step / Steps)));
                }
            }
            LastCell = Cell;
            return FReply::Handled();
        }

        FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !HasMouseCapture()) return FReply::Unhandled();
            const TOptional<FIntPoint> Cell = CellAt(Geometry, Event);
            EndStroke(Cell.IsSet() && Cell.GetValue() == StartCell);
            LastCell.Reset();
            return FReply::Handled().ReleaseMouseCapture();
        }

        void OnMouseCaptureLost(const FCaptureLostEvent&) override { LastCell.Reset(); }

        TOptional<FIntPoint> LastCell;
        FIntPoint StartCell = FIntPoint::ZeroValue;
    };

    bool SaveAsset(USokobanLevelAsset* Asset, const FString& Filename)
    {
        UPackage* Package = Asset->GetOutermost();
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package, Asset, *Filename, Args);
    }

    class SSokobanEditor : public SCompoundWidget
    {
        friend class FSokobanEditorAuthoringTest;
    public:
        SLATE_BEGIN_ARGS(SSokobanEditor) {}
        SLATE_END_ARGS()

        void Construct(const FArguments&)
        {
            NewDraft();
            const auto Row = SNew(SHorizontalBox);
            const FText Tools[] = {
                LOCTEXT("FloorBrush", "可通行地块"), LOCTEXT("WallBrush", "墙体"), LOCTEXT("VoidBrush", "空地块"),
                LOCTEXT("GoalBrush", "终点"), LOCTEXT("PlayerBrush", "玩家出生点"), LOCTEXT("BoxBrush", "箱子"),
                LOCTEXT("FacesBrush", "箱子四面")
            };
            const FText ToolTips[] = {
                LOCTEXT("FloorTip", "按住左键连续铺地，单击已有地块可恢复成墙体。"),
                LOCTEXT("WallTip", "按住左键连续刷墙；从墙体开始拖动可以擦墙。"),
                LOCTEXT("VoidTip", "设置无地板、不可进入的空地块。"),
                LOCTEXT("GoalTip", "单击放置或移除终点。"),
                LOCTEXT("PlayerTip", "单击设置玩家出生点。"),
                LOCTEXT("BoxTip", "单击放置或移除箱子。"),
                LOCTEXT("FacesTip", "选中箱子后，在网格下方编辑各面的可推动颜色。")
            };
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Tools); ++Index)
            {
                Row->AddSlot().AutoWidth().Padding(2)
                [
                    SNew(SButton).Text(Tools[Index]).ToolTipText(ToolTips[Index])
                    .ButtonColorAndOpacity_Lambda([this, Index] { return int32(Brush) == Index ? FLinearColor(.3f, .7f, 1.f) : FLinearColor::White; })
                    .OnClicked_Lambda([this, Index] { Brush = static_cast<EBrush>(Index); return FReply::Handled(); })
                ];
            }

            const auto Legend = SNew(SHorizontalBox);
            const FLinearColor TerrainColors[] = {FloorColor, WallColor, VoidColor};
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(TerrainColors); ++Index)
            {
                Legend->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0, 4, 0)
                [
                    SNew(SBox).WidthOverride(12).HeightOverride(12)
                    [SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).BorderBackgroundColor(TerrainColors[Index])]
                ];
                Legend->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
                [SNew(STextBlock).Text(Tools[Index]).Font(FAppStyle::GetFontStyle("SmallFont"))];
            }

            const auto Grid = SNew(SSokobanGrid).SlotPadding(FMargin(2)).MinDesiredSlotWidth(CellPitch).MinDesiredSlotHeight(CellPitch);
            Grid->IsTerrainBrush = [this] { return Brush == EBrush::Wall || Brush == EBrush::Floor; };
            Grid->GridSize = [this] { return Draft.Size; };
            Grid->BeginStroke = [this](FIntPoint Cell) { BeginTerrainStroke(Cell); };
            Grid->ContinueStroke = [this](FIntPoint Cell) { ContinueTerrainStroke(Cell); };
            Grid->EndStroke = [this](bool bClick) { EndTerrainStroke(bClick); };
            for (int32 Y = 0; Y < 10; ++Y)
            {
                for (int32 X = 0; X < 10; ++X)
                {
                    const FIntPoint Cell(X, Y);
                    Grid->AddSlot(X, Y)
                    [
                        SNew(SButton).ButtonStyle(FAppStyle::Get(), "NoBorder").ContentPadding(FMargin(0))
                        .HAlign(HAlign_Fill).VAlign(VAlign_Fill)
                        .Visibility_Lambda([this, Cell] { return Cell.X < Draft.Size.X && Cell.Y < Draft.Size.Y ? EVisibility::Visible : EVisibility::Collapsed; })
                        .ToolTipText_Lambda([this, Cell] { return CellTooltip(Cell); })
                        .OnHovered_Lambda([this, Cell] { HoveredCell = Cell; })
                        .OnUnhovered_Lambda([this, Cell] { if (HoveredCell.IsSet() && HoveredCell.GetValue() == Cell) HoveredCell.Reset(); })
                        .OnClicked_Lambda([this, Cell] { Paint(Cell); return FReply::Handled(); })
                        [
                            SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).Padding(2)
                            .BorderBackgroundColor_Lambda([this, Cell]
                            {
                                if (Draft.Boxes.IsValidIndex(SelectedBox) && Draft.Boxes[SelectedBox] == Cell)
                                    return GridColor(63, 167, 255);
                                return HoveredCell.IsSet() && HoveredCell.GetValue() == Cell ? GridColor(103, 181, 232) : CellColor(Cell);
                            })
                            [
                                SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).Padding(0)
                                .BorderBackgroundColor_Lambda([this, Cell] { return CellColor(Cell); })
                                [
                                    SNew(SOverlay)
                                    + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                                    [
                                        SNew(STextBlock).Font(FAppStyle::GetFontStyle("SmallFont"))
                                        .Text_Lambda([this, Cell] { return CellText(Cell); })
                                        .ColorAndOpacity_Lambda([this, Cell] { return FSlateColor(Draft.Voids.Contains(Cell) ? GridColor(157, 171, 188) : GridColor(25, 32, 41)); })
                                    ]
                                    + SOverlay::Slot().VAlign(VAlign_Top).Padding(FMargin(5, 0))
                                    [FaceStrip(Cell, ESokobanDirection::South)]
                                    + SOverlay::Slot().HAlign(HAlign_Right).Padding(FMargin(0, 5))
                                    [FaceStrip(Cell, ESokobanDirection::East)]
                                    + SOverlay::Slot().VAlign(VAlign_Bottom).Padding(FMargin(5, 0))
                                    [FaceStrip(Cell, ESokobanDirection::North)]
                                    + SOverlay::Slot().HAlign(HAlign_Left).Padding(FMargin(0, 5))
                                    [FaceStrip(Cell, ESokobanDirection::West)]
                                ]
                            ]
                        ]
                    ];
                }
            }

            const auto Faces = SNew(SHorizontalBox);
            const FText Directions[] = {LOCTEXT("BoxTop", "箱子上"), LOCTEXT("BoxBottom", "箱子下"), LOCTEXT("BoxLeft", "箱子左"), LOCTEXT("BoxRight", "箱子右")};
            const ESokobanDirection Sides[] = {ESokobanDirection::South, ESokobanDirection::North, ESokobanDirection::West, ESokobanDirection::East};
            for (int32 Index = 0; Index < 4; ++Index)
            {
                const auto Side = Sides[Index];
                const FText Direction = Directions[Index];
                Faces->AddSlot().AutoWidth().Padding(2)
                [
                    SNew(SButton)
                    .IsEnabled_Lambda([this] { return Draft.BoxFaces.IsValidIndex(SelectedBox); })
                    .Text_Lambda([this, Side, Direction]
                    {
                        if (!Draft.BoxFaces.IsValidIndex(SelectedBox)) return Direction;
                        const ESokobanFace Face = Draft.BoxFaces[SelectedBox].Face(Side);
                        const FText Label = Face == ESokobanFace::Gold ? LOCTEXT("FaceGold", "金色") :
                            Face == ESokobanFace::Black ? LOCTEXT("FaceBlack", "黑色") : LOCTEXT("FaceBoth", "双方可推");
                        return FText::Format(LOCTEXT("FaceLabel", "{0} · {1}"), Direction, Label);
                    })
                    .OnClicked_Lambda([this, Side]
                    {
                        RememberDraft();
                        ESokobanFace& Face = Draft.BoxFaces[SelectedBox].Face(Side);
                        Face = static_cast<ESokobanFace>((int32(Face) + 1) % 3);
                        return FReply::Handled();
                    })
                ];
            }

            ChildSlot
            [
                SNew(SScrollBox)
                + SScrollBox::Slot().Padding(12)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().Padding(2)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                        [SNew(STextBlock).Text(LOCTEXT("EditorTitle", "推箱子关卡编辑器")).Font(FAppStyle::GetFontStyle("HeadingMedium"))]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                        [
                            SNew(SButton).Text(LOCTEXT("Undo", "撤销"))
                            .ToolTipText(LOCTEXT("UndoTip", "撤销最近一次编辑。一次连续拖刷算一步。"))
                            .IsEnabled_Lambda([this] { return !UndoHistory.IsEmpty(); })
                            .OnClicked_Lambda([this] { Undo(); return FReply::Handled(); })
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(2)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0, 6, 0)
                        [SNew(STextBlock).Text(LOCTEXT("AssetLabel", "关卡资产"))]
                        + SHorizontalBox::Slot().AutoWidth().Padding(2)
                        [
                            SNew(SObjectPropertyEntryBox)
                            .AllowedClass(USokobanLevelAsset::StaticClass())
                            .ObjectPath_Lambda([this] { return Selected.IsValid() ? Selected->GetPathName() : FString(); })
                            .OnObjectChanged(this, &SSokobanEditor::Load)
                        ]
                        + SHorizontalBox::Slot().AutoWidth().Padding(2)
                        [
                            SNew(SButton).Text(LOCTEXT("New", "新建草稿")).OnClicked_Lambda([this]
                            {
                                NewDraft();
                                return FReply::Handled();
                            })
                        ]
                        + SHorizontalBox::Slot().AutoWidth().Padding(2)
                        [
                            SNew(SButton).Text(LOCTEXT("Save", "保存当前关卡")).IsEnabled_Lambda([this] { return Selected.IsValid(); })
                            .OnClicked_Lambda([this] { Save(false); return FReply::Handled(); })
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(2)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().Padding(2)
                        [
                            SNew(SBox).WidthOverride(210)
                            [SAssignNew(NewName, SEditableTextBox).HintText(LOCTEXT("Name", "新资产名称（DA_…）"))]
                        ]
                        + SHorizontalBox::Slot().AutoWidth().Padding(2)
                        [
                            SNew(SButton).Text(LOCTEXT("SaveNew", "另存为新关卡")).OnClicked_Lambda([this] { Save(true); return FReply::Handled(); })
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(2)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4)[SNew(STextBlock).Text(LOCTEXT("Width", "列数"))]
                        + SHorizontalBox::Slot().AutoWidth()[SNew(SSpinBox<int32>).MinValue(1).MaxValue(10).MinDesiredWidth(65)
                            .Value_Lambda([this] { return Draft.Size.X; }).OnValueChanged_Lambda([this](int32 Value) { Resize(FIntPoint(Value, Draft.Size.Y)); })]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4)[SNew(STextBlock).Text(LOCTEXT("Height", "行数"))]
                        + SHorizontalBox::Slot().AutoWidth()[SNew(SSpinBox<int32>).MinValue(1).MaxValue(10).MinDesiredWidth(65)
                            .Value_Lambda([this] { return Draft.Size.Y; }).OnValueChanged_Lambda([this](int32 Value) { Resize(FIntPoint(Draft.Size.X, Value)); })]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4)[SNew(STextBlock).Text(LOCTEXT("Delay", "影子录制步数（0 为关闭）"))]
                        + SHorizontalBox::Slot().AutoWidth()[SNew(SSpinBox<int32>).MinValue(0).MaxSliderValue(30).MinDesiredWidth(65)
                            .Value_Lambda([this] { return Draft.ShadowDelay; }).OnValueChanged_Lambda([this](int32 Value)
                            {
                                if (Value == Draft.ShadowDelay) return;
                                RememberDraft();
                                Draft.ShadowDelay = Value;
                            })]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 3)[Row]
                    + SVerticalBox::Slot().AutoHeight().Padding(2, 4)[Legend]
                    + SVerticalBox::Slot().AutoHeight().Padding(2).HAlign(HAlign_Left)
                    [
                        SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                        .HAlign(HAlign_Left).VAlign(VAlign_Top)
                        [
                            SNew(SBox)
                            .WidthOverride_Lambda([this] { return FOptionalSize(CellPitch * Draft.Size.X); })
                            .HeightOverride_Lambda([this] { return FOptionalSize(CellPitch * Draft.Size.Y); })
                            [Grid]
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 4)[Faces]
                    + SVerticalBox::Slot().AutoHeight().Padding(4)
                    [
                        SNew(STextBlock).AutoWrapText(true)
                        .Text_Lambda([this] { return FText::FromString(Status); })
                    ]
                ]
            ];
        }

    private:
        void NewDraft()
        {
            Selected.Reset();
            Draft = FSokobanLevel();
            Draft.Size = FIntPoint(10, 10);
            Draft.PlayerStart = FIntPoint(INDEX_NONE, INDEX_NONE);
            for (int32 Y = 0; Y < Draft.Size.Y; ++Y)
                for (int32 X = 0; X < Draft.Size.X; ++X)
                    Draft.Walls.Emplace(X, Y);
            SelectedBox = INDEX_NONE;
            Brush = EBrush::Floor;
            UndoHistory.Reset();
            Status = TEXT("已新建草稿。先用「可通行地块」拖出路线，再放置玩家出生点、箱子和终点。");
        }

        void RememberDraft()
        {
            UndoHistory.Add({Draft, SelectedBox});
        }

        void Undo()
        {
            if (UndoHistory.IsEmpty()) return;
            FDraftEdit Previous = UndoHistory.Pop();
            Draft = MoveTemp(Previous.Level);
            SelectedBox = Previous.Box;
            Status = TEXT("已撤销上一次编辑。");
        }

        void Resize(FIntPoint Size)
        {
            if (Size == Draft.Size) return;
            auto IsOutside = [Size](FIntPoint Cell) { return Cell.X >= Size.X || Cell.Y >= Size.Y; };
            if (IsOutside(Draft.PlayerStart) || Draft.Boxes.ContainsByPredicate(IsOutside) || Draft.Goals.ContainsByPredicate(IsOutside))
            {
                Status = TEXT("请先把玩家出生点、箱子和终点移到新范围内，再缩小地图。");
                return;
            }

            RememberDraft();
            Draft.Walls.RemoveAll(IsOutside);
            Draft.Voids.RemoveAll(IsOutside);
            for (int32 Y = 0; Y < Size.Y; ++Y)
                for (int32 X = 0; X < Size.X; ++X)
                    if (X >= Draft.Size.X || Y >= Draft.Size.Y) Draft.Walls.Emplace(X, Y);
            Draft.Size = Size;
        }

        TSharedRef<SWidget> FaceStrip(FIntPoint Cell, ESokobanDirection Side)
        {
            const bool bHorizontal = Side == ESokobanDirection::North || Side == ESokobanDirection::South;
            return SNew(SBox)
                .HeightOverride(bHorizontal ? FOptionalSize(5.f) : FOptionalSize())
                .WidthOverride(bHorizontal ? FOptionalSize() : FOptionalSize(5.f))
                .Visibility_Lambda([this, Cell] { return Draft.Boxes.Contains(Cell) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
                [
                    SNew(SBorder)
                    .BorderImage(FAppStyle::GetBrush("WhiteBrush"))
                    .BorderBackgroundColor_Lambda([this, Cell, Side] { return FaceColor(Cell, Side); })
                ];
        }

        FLinearColor FaceColor(FIntPoint Cell, ESokobanDirection Side) const
        {
            const int32 Index = Draft.Boxes.IndexOfByKey(Cell);
            const ESokobanFace Face = Draft.BoxFaces.IsValidIndex(Index) ? Draft.BoxFaces[Index].Face(Side) : ESokobanFace::Both;
            if (Face == ESokobanFace::Gold) return FLinearColor::FromSRGBColor(FColor(255, 197, 55));
            if (Face == ESokobanFace::Black) return FLinearColor::FromSRGBColor(FColor(19, 21, 28));
            return FLinearColor::FromSRGBColor(FColor(158, 164, 174));
        }

        void Load(const FAssetData& Data)
        {
            auto* Asset = Cast<USokobanLevelAsset>(Data.GetAsset());
            if (!Asset) return;
            if (Asset->Level.Size.X > 10 || Asset->Level.Size.Y > 10)
            {
                Status = TEXT("关卡编辑器最大支持 10 × 10 的地图。");
                return;
            }
            Selected.Reset(Asset);
            Draft = Asset->Level;
            Draft.BoxFaces.SetNum(Draft.Boxes.Num());
            SelectedBox = INDEX_NONE;
            UndoHistory.Reset();
            Status = TEXT("已载入关卡。编辑完成后点击「保存当前关卡」。");
        }

        void Save(bool bNew)
        {
            FSokobanRules Validation;
            FString Error;
            if (!Validation.Initialize(Draft, Error))
            {
                Status = LocalizeValidationError(Error);
                return;
            }
            USokobanLevelAsset* Asset = Selected.Get();
            if (bNew)
            {
                FString Name = NewName->GetText().ToString().TrimStartAndEnd();
                if (Name.IsEmpty() || Name.Contains(TEXT("/")) || Name.Contains(TEXT(".")))
                {
                    Status = TEXT("请输入资产名称，例如 DA_Level02。");
                    return;
                }
                const FString Path = TEXT("/Game/SokobanMVP/Levels/") + Name;
                if (!FPackageName::IsValidLongPackageName(Path) || FPackageName::DoesPackageExist(Path) || FindPackage(nullptr, *Path))
                {
                    Status = TEXT("资产名称无效，或该文件夹里已有同名资产。");
                    return;
                }
                Asset = NewObject<USokobanLevelAsset>(CreatePackage(*Path), *Name, RF_Public | RF_Standalone | RF_Transactional);
            }
            const FSokobanLevel Previous = Asset->Level;
            Asset->Modify();
            Asset->Level = Draft;
            const FString Filename = FPackageName::LongPackageNameToFilename(Asset->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
            if (!SaveAsset(Asset, Filename))
            {
                Asset->Level = Previous;
                if (bNew)
                {
                    UPackage* FailedPackage = Asset->GetOutermost();
                    Asset->ClearFlags(RF_Public | RF_Standalone);
                    Asset->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
                    FailedPackage->SetDirtyFlag(false);
                }
                Status = TEXT("保存失败，请在输出日志中查看原因。");
                return;
            }
            if (bNew) FAssetRegistryModule::AssetCreated(Asset);
            Selected.Reset(Asset);
            Status = FString::Printf(TEXT("已保存 %s。在 L_SokobanMVP 中选中 SokobanBoard，将关卡资产（Level Asset）设为此资产后即可试玩。"), *Asset->GetName());
        }

        FText CellText(FIntPoint Cell) const
        {
            const bool bGoal = Draft.Goals.Contains(Cell);
            if (Cell == Draft.PlayerStart) return bGoal ? LOCTEXT("StartOnGoal", "生·终") : LOCTEXT("StartCell", "出生");
            if (Draft.Boxes.Contains(Cell)) return bGoal ? LOCTEXT("BoxOnGoal", "箱·终") : LOCTEXT("BoxCell", "箱子");
            if (bGoal) return LOCTEXT("GoalCell", "终点");
            if (Draft.Voids.Contains(Cell)) return LOCTEXT("VoidCell", "空");
            return FText::GetEmpty();
        }

        FText CellTooltip(FIntPoint Cell) const
        {
            FText Name = CellText(Cell);
            if (Draft.Walls.Contains(Cell)) Name = LOCTEXT("WallCellTip", "墙体");
            else if (Draft.Voids.Contains(Cell)) Name = LOCTEXT("VoidCellTip", "空地块");
            else if (Name.IsEmpty()) Name = LOCTEXT("FloorCellTip", "可通行地块");
            return FText::Format(LOCTEXT("CellTip", "{0}（列 {1}，行 {2}）"), Name, Cell.X, Cell.Y);
        }

        FLinearColor CellColor(FIntPoint Cell) const
        {
            if (Draft.Voids.Contains(Cell)) return VoidColor;
            if (Draft.Walls.Contains(Cell)) return WallColor;
            if (Cell == Draft.PlayerStart) return GridColor(152, 204, 249);
            if (Draft.Boxes.Contains(Cell)) return GridColor(228, 192, 148);
            if (Draft.Goals.Contains(Cell)) return GridColor(135, 211, 170);
            return FloorColor;
        }

        void RemoveBox(FIntPoint Cell)
        {
            const int32 Index = Draft.Boxes.IndexOfByKey(Cell);
            if (Index == INDEX_NONE) return;
            Draft.Boxes.RemoveAt(Index);
            Draft.BoxFaces.RemoveAt(Index);
            SelectedBox = INDEX_NONE;
        }

        void Paint(FIntPoint Cell)
        {
            switch (Brush)
            {
            case EBrush::Faces:
                SelectedBox = Draft.Boxes.IndexOfByKey(Cell);
                Status = SelectedBox == INDEX_NONE ? TEXT("请在网格中选中一个箱子。") : TEXT("点击下方的箱子上、下、左、右，切换双方可推、金色、黑色。");
                return;
            case EBrush::Wall:
            case EBrush::Floor:
                BeginTerrainStroke(Cell);
                EndTerrainStroke(true);
                return;
            case EBrush::Void:
                if (Cell == Draft.PlayerStart) { Status = TEXT("请先移走玩家出生点，再封闭这个地块。"); return; }
                if (Draft.Voids.Contains(Cell)) return;
                RememberDraft();
                RemoveBox(Cell);
                Draft.Goals.Remove(Cell);
                Draft.Walls.Remove(Cell);
                Draft.Voids.Add(Cell);
                break;
            case EBrush::Goal:
                RememberDraft();
                Draft.Walls.Remove(Cell);
                Draft.Voids.Remove(Cell);
                if (Draft.Goals.Remove(Cell) == 0) Draft.Goals.Add(Cell);
                break;
            case EBrush::Player:
                if (Draft.Boxes.Contains(Cell)) { Status = TEXT("请先移除箱子，再在这里放置玩家出生点。"); return; }
                if (Cell == Draft.PlayerStart) return;
                RememberDraft();
                Draft.Walls.Remove(Cell);
                Draft.Voids.Remove(Cell);
                Draft.PlayerStart = Cell;
                break;
            case EBrush::Box:
                if (Cell == Draft.PlayerStart) { Status = TEXT("请先移走玩家出生点，再在这里放箱子。"); return; }
                RememberDraft();
                Draft.Walls.Remove(Cell);
                Draft.Voids.Remove(Cell);
                if (Draft.Boxes.Contains(Cell)) RemoveBox(Cell);
                else
                {
                    SelectedBox = Draft.Boxes.Add(Cell);
                    Draft.BoxFaces.AddDefaulted();
                }
                break;
            }
            Status = TEXT("草稿已修改，记得保存。");
        }

        void BeginTerrainStroke(FIntPoint Cell)
        {
            bTerrainUndoRecorded = false;
            bPaintWall = Brush == EBrush::Wall && !Draft.Walls.Contains(Cell);
            PendingFloorRemoval.Reset();
            if (Brush == EBrush::Floor && !Draft.Walls.Contains(Cell) && !Draft.Voids.Contains(Cell))
            {
                PendingFloorRemoval = Cell;
                return;
            }
            PaintTerrainCell(Cell, bPaintWall);
        }

        void ContinueTerrainStroke(FIntPoint Cell)
        {
            PendingFloorRemoval.Reset();
            PaintTerrainCell(Cell, bPaintWall);
        }

        void EndTerrainStroke(bool bClick)
        {
            if (bClick && PendingFloorRemoval.IsSet()) PaintTerrainCell(PendingFloorRemoval.GetValue(), true);
            PendingFloorRemoval.Reset();
        }

        void PaintTerrainCell(FIntPoint Cell, bool bWall)
        {
            const bool bHasWall = Draft.Walls.Contains(Cell);
            const bool bClearVoid = Brush == EBrush::Floor && Draft.Voids.Contains(Cell);
            if (bWall == bHasWall && !bClearVoid) return;
            if (bWall && Cell == Draft.PlayerStart)
            {
                Status = TEXT("请先移走玩家出生点，再封闭这个地块。");
                return;
            }

            if (!bTerrainUndoRecorded)
            {
                RememberDraft();
                bTerrainUndoRecorded = true;
            }
            if (bWall)
            {
                RemoveBox(Cell);
                Draft.Goals.Remove(Cell);
                Draft.Voids.Remove(Cell);
                Draft.Walls.Add(Cell);
            }
            else
            {
                Draft.Walls.Remove(Cell);
                if (bClearVoid) Draft.Voids.Remove(Cell);
            }
            Status = TEXT("草稿已修改，记得保存。");
        }

        struct FDraftEdit
        {
            FSokobanLevel Level;
            int32 Box;
        };

        FSokobanLevel Draft;
        TArray<FDraftEdit> UndoHistory;
        TStrongObjectPtr<USokobanLevelAsset> Selected;
        TSharedPtr<SEditableTextBox> NewName;
        FString Status;
        EBrush Brush = EBrush::Floor;
        TOptional<FIntPoint> HoveredCell;
        TOptional<FIntPoint> PendingFloorRemoval;
        bool bTerrainUndoRecorded = false;
        bool bPaintWall = false;
        int32 SelectedBox = INDEX_NONE;
    };

#if WITH_DEV_AUTOMATION_TESTS
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSokobanEditorAuthoringTest, "Sokoban.MVP.EditorAuthoring",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FSokobanEditorAuthoringTest::RunTest(const FString&)
    {
        const TSharedRef<SSokobanEditor> Widget = SNew(SSokobanEditor);
        TestEqual(TEXT("New draft starts fully walled"), Widget->Draft.Walls.Num(), 100);
        Widget->Resize(FIntPoint(5, 5));
        TestEqual(TEXT("Resize keeps only walls inside the grid"), Widget->Draft.Walls.Num(), 25);
        const auto CarveRow = [&Widget](int32 Y)
        {
            Widget->Brush = EBrush::Floor;
            Widget->BeginTerrainStroke(FIntPoint(1, Y));
            for (int32 X = 2; X <= 4; ++X) Widget->ContinueTerrainStroke(FIntPoint(X, Y));
            Widget->EndTerrainStroke(false);
        };
        CarveRow(1);
        TestEqual(TEXT("Floor drag opens four cells"), Widget->Draft.Walls.Num(), 21);
        Widget->Undo();
        TestEqual(TEXT("One Undo restores the whole floor stroke"), Widget->Draft.Walls.Num(), 25);
        CarveRow(1);
        Widget->Paint(FIntPoint(2, 1));
        TestTrue(TEXT("Clicking a floor cell restores the wall"), Widget->Draft.Walls.Contains(FIntPoint(2, 1)));
        Widget->Undo();
        TestFalse(TEXT("Undo restores the clicked floor cell"), Widget->Draft.Walls.Contains(FIntPoint(2, 1)));
        Widget->BeginTerrainStroke(FIntPoint(4, 1));
        Widget->ContinueTerrainStroke(FIntPoint(4, 2));
        Widget->EndTerrainStroke(false);
        TestFalse(TEXT("Dragging from existing floor keeps the starting cell open"), Widget->Draft.Walls.Contains(FIntPoint(4, 1)));
        TestFalse(TEXT("Dragging from existing floor opens the next cell"), Widget->Draft.Walls.Contains(FIntPoint(4, 2)));
        CarveRow(2);
        Widget->Brush = EBrush::Player;
        Widget->Paint(FIntPoint(1, 1));
        Widget->Brush = EBrush::Box;
        Widget->Paint(FIntPoint(2, 1));
        Widget->Brush = EBrush::Goal;
        Widget->Paint(FIntPoint(4, 1));
        Widget->Brush = EBrush::Wall;
        Widget->BeginTerrainStroke(FIntPoint(1, 2));
        Widget->ContinueTerrainStroke(FIntPoint(2, 2));
        Widget->ContinueTerrainStroke(FIntPoint(1, 2));
        Widget->EndTerrainStroke(false);
        TestTrue(TEXT("Revisiting a cell while adding keeps both walls"),
            Widget->Draft.Walls.Contains(FIntPoint(1, 2)) && Widget->Draft.Walls.Contains(FIntPoint(2, 2)));
        Widget->BeginTerrainStroke(FIntPoint(2, 2));
        Widget->ContinueTerrainStroke(FIntPoint(3, 2));
        Widget->EndTerrainStroke(false);
        TestFalse(TEXT("Clicking a wall removes it"), Widget->Draft.Walls.Contains(FIntPoint(2, 2)));
        TestFalse(TEXT("Dragging from a wall never adds walls"), Widget->Draft.Walls.Contains(FIntPoint(3, 2)));
        Widget->Brush = EBrush::Void;
        Widget->Paint(FIntPoint(0, 0));
        FSokobanRules Rules;
        FString Error;
        if (!TestTrue(TEXT("Painted draft is a valid level"), Rules.Initialize(Widget->Draft, Error))) return false;
        TestFalse(TEXT("Painted wall blocks"), Rules.TryMove(ESokobanDirection::North).bMoved);
        Rules.TryMove(ESokobanDirection::East);
        TestTrue(TEXT("Painted level can be solved"), Rules.TryMove(ESokobanDirection::East).bWon);
        UPackage* Package = CreatePackage(TEXT("/Game/SokobanAutomationDraft"));
        auto* Asset = NewObject<USokobanLevelAsset>(Package, TEXT("SokobanAutomationDraft"), RF_Public | RF_Standalone);
        Asset->Level = Widget->Draft;
        const FString Filename = FPaths::ProjectSavedDir() / TEXT("Automation/SokobanAutomationDraft.uasset");
        TestTrue(TEXT("Editor can save a painted Data Asset"), SaveAsset(Asset, Filename));
        Asset->ClearFlags(RF_Public | RF_Standalone);
        Package->SetDirtyFlag(false);
        return true;
    }
#endif
}

class FSokobanEditorModule : public IModuleInterface
{
    void StartupModule() override
    {
        if (IsRunningCommandlet()) return;
        FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabName, FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
        {
            return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(SSokobanEditor)];
        })).SetDisplayName(LOCTEXT("TabName", "推箱子关卡编辑器"));
        UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FSokobanEditorModule::RegisterMenu));
    }

    void ShutdownModule() override
    {
        UToolMenus::UnRegisterStartupCallback(this);
        UToolMenus::UnregisterOwner(this);
        FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabName);
    }

    void RegisterMenu()
    {
        FToolMenuOwnerScoped Owner(this);
        UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
        Menu->FindOrAddSection("Sokoban").AddMenuEntry(TabName, LOCTEXT("OpenEditor", "推箱子关卡编辑器"),
            LOCTEXT("OpenTip", "绘制和保存推箱子关卡"), FSlateIcon(),
            FUIAction(FExecuteAction::CreateLambda([] { FGlobalTabmanager::Get()->TryInvokeTab(TabName); })));
    }
};

IMPLEMENT_MODULE(FSokobanEditorModule, SokobanEditor)
#undef LOCTEXT_NAMESPACE

#include "RamHUD.h"
#include "RamArsenal.h"
#include "RamArt.h"
#include "RamBuildComponent.h"
#include "RamItems.h"
#include "RamCharacter.h"
#include "RamGameMode.h"
#include "SRamDisplay.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace RamStyle;

ARamGameMode* ARamHUD::GetMode() const { return GetWorld()->GetAuthGameMode<ARamGameMode>(); }
ARamCharacter* ARamHUD::GetFighter() const { return Cast<ARamCharacter>(GetOwningPawn()); }

void ARamHUD::BeginPlay()
{
	Super::BeginPlay();
	MapTexture = FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / TEXT("Ramshackle/Data/map.png"));
	for (FSlateBrush* Brush : { &BigMap, &MiniMap })
	{
		Brush->SetResourceObject(MapTexture);
		Brush->ImageSize = FVector2D(1009.0, 1009.0);
		Brush->DrawAs = ESlateBrushDrawType::Image;
	}
	for (int32 Index = 0; Index < int32(ERamItem::Count); ++Index)
	{
		const FString File = FPaths::ProjectContentDir() / FString::Printf(TEXT("Ramshackle/Data/icons/%s.png"), RamArt::NameOf(ERamItem(Index)));
		UTexture2D* Picture = FImageUtils::ImportFileAsTexture2D(File);
		IconTextures.Add(Picture);
		Icons[Index].SetResourceObject(Picture);
		Icons[Index].ImageSize = FVector2D(256.0, 160.0);
		Icons[Index].DrawAs = Picture ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
	}
	Display = SNew(SRamDisplay, this);
	GetWorld()->GetGameViewport()->AddViewportWidgetContent(Display.ToSharedRef(), 0);
}

void ARamHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameViewportClient* View = GetWorld()->GetGameViewport())
	{
		for (const TSharedPtr<SWidget>& Widget : { Display, Screen }) { if (Widget) { View->RemoveViewportWidgetContent(Widget.ToSharedRef()); } }
	}
	Display.Reset();
	Screen.Reset();
	Super::EndPlay(Reason);
}

void ARamHUD::OnHit(const FRamHitNote& Note)
{
	const double Now = GetWorld()->GetTimeSeconds();
	HitAt = Now;
	bHitKilled = Note.bKill;
	if (!Note.bStructure) { RamArt::Play(this, Note.bKill ? TEXT("Knockout") : Note.bHead ? TEXT("Hit_Head") : TEXT("Hit"), 0.8f); }
	const FLinearColor Colour = Note.bStructure ? FLinearColor(0.75f, 0.72f, 0.68f) : Note.bHead ? FLinearColor(1.f, 0.42f, 0.05f) : FLinearColor::White;
	Pops.Add({ Note.Where, FString::FromInt(FMath::RoundToInt32(Note.Amount)), Colour, Now, FMath::FRandRange(-40.f, 40.f), Note.bHead ? 27.f : Note.bStructure ? 14.f : 21.f });
}

static TSharedRef<SWidget> Words(const FString& Text, const ANSICHAR* Face, float Size, FLinearColor Colour)
{
	return SNew(STextBlock).Text(FText::FromString(Text)).Font(Font(Face, Size)).ColorAndOpacity(Colour).ShadowOffset(FVector2D(2.0, 2.0)).ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.5f));
}

static TSharedRef<SWidget> Plate(const UObject* Context, const FString& Text, float Size, FLinearColor Colour, TFunction<void()> Action)
{
	return SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(FMargin(0.f)).OnClicked_Lambda([Action, Context]() { RamArt::Play(Context, TEXT("Button")); Action(); return FReply::Handled(); })
	[
		SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Colour).Padding(FMargin(44.f, 14.f))[ Words(Text, "Black", Size, FLinearColor::White) ]
	];
}

TSharedRef<SWidget> ARamHUD::MakeLobby()
{
	TSharedRef<SVerticalBox> Keys = SNew(SVerticalBox);
	const TPair<const TCHAR*, const TCHAR*> List[] = {
		{ TEXT("W A S D"), TEXT("Move") }, { TEXT("SHIFT / CTRL / SPACE"), TEXT("Sprint / Crouch / Jump") }, { TEXT("LEFT / RIGHT CLICK"), TEXT("Fire / Aim") },
		{ TEXT("1"), TEXT("Salvage hook") }, { TEXT("2 - 6"), TEXT("Carry slots") }, { TEXT("Q  C  F  X"), TEXT("Wall, Floor, Ramp, Roof") }, { TEXT("RIGHT CLICK"), TEXT("Change material while building") },
		{ TEXT("G"), TEXT("Edit a piece") }, { TEXT("R"), TEXT("Reload / Rotate piece") }, { TEXT("E"), TEXT("Open or take") }, { TEXT("M  /  TAB"), TEXT("Map / Pack") } };
	for (const auto& Row : List)
	{
		Keys->AddSlot().AutoHeight().Padding(0.f, 4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(230.f)[ Words(Row.Key, "Bold", 13.f, Brass) ] ]
			+ SHorizontalBox::Slot().AutoWidth()[ Words(Row.Value, "Regular", 13.f, Cream) ]
		];
	}
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	return SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill)
		[
			SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.018f, 0.015f, 0.022f, 0.82f)).Padding(FMargin(64.f, 72.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ Words(TEXT("RAMSHACKLE"), "Black", 62.f, Cream) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 0.f, 0.f)[ Words(TEXT("Forty drop in. Build something that holds."), "Regular", 16.f, Dim) ]
				+ SVerticalBox::Slot().FillHeight(1.f).VAlign(VAlign_Center)[ Keys ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[ Plate(this, TEXT("PLAY"), 38.f, Rust, [this]() { if (GetMode()) { GetMode()->PressPlay(); } }) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 14.f, 0.f, 0.f)[ Plate(this, TEXT("QUIT"), 15.f, FLinearColor(0.08f, 0.07f, 0.08f), [this]() { UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, false); }) ]
			]
		];
}

TSharedRef<SWidget> ARamHUD::MakeEnding()
{
	const ARamGameMode* Mode = GetMode();
	const bool bWon = Mode->GetPlacement() == 1;
	return SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.018f, 0.015f, 0.022f, 0.86f)).Padding(FMargin(80.f, 50.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Words(bWon ? TEXT("STILL STANDING") : TEXT("KNOCKED DOWN"), "Black", 52.f, bWon ? Brass : Cream) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 8.f, 0.f, 30.f)[ Words(FString::Printf(TEXT("Placed %d of %d   -   %d taken out"), Mode->GetPlacement(), ARamGameMode::NumFighters, Mode->GetKills()), "Regular", 18.f, Cream) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Plate(this, TEXT("BACK TO LOBBY"), 22.f, Rust, [this]() { if (GetMode()) { GetMode()->BackToLobby(); } }) ]
			]
		];
}

TSharedRef<SWidget> ARamHUD::MakePack()
{
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const auto Stack = [this](int32 Slot) { const ARamCharacter* Me = GetFighter(); return Me ? Me->GetArsenal()->GetSlot(Slot) : FRamStack(); };
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 Slot = 0; Slot < URamArsenal::NumSlots; ++Slot)
	{
		Row->AddSlot().AutoWidth().Padding(7.f, 0.f)
		[
			SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(FMargin(0.f)).OnClicked_Lambda([this, Slot]()
			{
				RamArt::Play(this, TEXT("Button"), 0.6f);
				if (Picked < 0) { Picked = Slot; }
				else { if (ARamCharacter* Me = GetFighter()) { Me->GetArsenal()->Swap(Picked, Slot); } Picked = -1; }
				return FReply::Handled();
			})
			[
				SNew(SBorder).BorderImage(White).Padding(FMargin(3.f)).BorderBackgroundColor_Lambda([this, Slot, Stack]() -> FSlateColor
				{
					const FRamStack Held = Stack(Slot);
					return Picked == Slot ? FLinearColor::White : Held.IsEmpty() ? FLinearColor(0.09f, 0.08f, 0.09f) : RamItems::RarityColour(Held.Rarity);
				})
				[
					SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.035f, 0.03f, 0.04f)).Padding(FMargin(12.f))
					[
						SNew(SBox).WidthOverride(148.f).HeightOverride(150.f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().FillHeight(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
							[
								SNew(SBox).WidthOverride(140.f).HeightOverride(88.f)
								[ SNew(SImage).Image_Lambda([this, Slot, Stack]() { return &Icons[int32(Stack(Slot).Item)]; }).Visibility_Lambda([Slot, Stack]() { return Stack(Slot).IsEmpty() ? EVisibility::Hidden : EVisibility::Visible; }) ]
							]
							+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Font(Font("Bold", 14.f)).ColorAndOpacity(Cream).Text_Lambda([Slot, Stack]() { const FRamStack Held = Stack(Slot); return FText::FromString(Held.IsEmpty() ? TEXT("Empty") : Held.Def().Name); }) ]
							+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Font(Font("Regular", 11.f)).ColorAndOpacity(Dim).Text_Lambda([Slot, Stack]()
							{
								const FRamStack Held = Stack(Slot);
								if (Held.IsEmpty()) { return FText::GetEmpty(); }
								return FText::FromString(Held.Def().bGun ? FString::Printf(TEXT("%.0f damage, %d loaded"), Held.Def().Damage * RamItems::RarityScale(Held.Rarity), Held.Loaded) : FString::Printf(TEXT("%d carried"), Held.Count));
							}) ]
						]
					]
				]
			]
		];
	}
	const auto Carried = [this]()
	{
		const ARamCharacter* Me = GetFighter();
		if (!Me) { return FText::GetEmpty(); }
		const URamArsenal& Arms = *Me->GetArsenal();
		const URamBuildComponent& Build = *Me->GetBuild();
		return FText::FromString(FString::Printf(TEXT("Rounds   light %d    heavy %d    shells %d          Materials   wood %d    stone %d    metal %d"),
			Arms.GetReserve(ERamAmmo(0)), Arms.GetReserve(ERamAmmo(1)), Arms.GetReserve(ERamAmmo(2)), Build.GetStock(ERamMaterial::Wood), Build.GetStock(ERamMaterial::Stone), Build.GetStock(ERamMaterial::Metal)));
	};
	return SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.018f, 0.015f, 0.022f, 0.9f)).Padding(FMargin(40.f, 30.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ Words(TEXT("PACK"), "Black", 34.f, Cream) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 18.f)[ Words(TEXT("Pick one slot, then another, to trade them. TAB closes."), "Regular", 13.f, Dim) ]
				+ SVerticalBox::Slot().AutoHeight()[ Row ]
				+ SVerticalBox::Slot().AutoHeight().Padding(8.f, 18.f)[ SNew(STextBlock).Font(Font("Regular", 14.f)).ColorAndOpacity(Cream).Text_Lambda(Carried) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(8.f, 0.f)[ Plate(this, TEXT("DROP PICKED"), 14.f, Rust, [this]() { if (ARamCharacter* Me = GetFighter()) { Me->GetArsenal()->Drop(Picked); } Picked = -1; }) ]
			]
		];
}

void ARamHUD::ShowScreen(int32 Wanted)
{
	if (Wanted == ShownScreen) { return; }
	ShownScreen = Wanted;
	UGameViewportClient* View = GetWorld()->GetGameViewport();
	if (Screen) { View->RemoveViewportWidgetContent(Screen.ToSharedRef()); Screen.Reset(); }
	if (Wanted == 1) { Screen = MakeLobby(); }
	if (Wanted == 2) { Screen = MakeEnding(); }
	if (Wanted == 3) { Picked = -1; Screen = MakePack(); }

	APlayerController* PC = GetOwningPlayerController();
	PC->SetShowMouseCursor(Screen.IsValid());
	PC->SetIgnoreLookInput(Wanted == 3);
	if (Screen)
	{
		View->AddViewportWidgetContent(Screen.ToSharedRef(), 10);
		// The pack leaves the legs free, so you can keep running while you sort it.
		if (Wanted == 3) { PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)); }
		else { PC->SetInputMode(FInputModeUIOnly()); }
	}
	else { PC->SetInputMode(FInputModeGameOnly()); }
}

void ARamHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ARamGameMode* Mode = GetMode();
	if (!Mode) { return; }
	ShowScreen(Mode->GetMatch() == ERamMatch::Lobby ? 1 : Mode->GetMatch() == ERamMatch::Over ? 2 : bPack && GetFighter() && !GetFighter()->IsAboard() ? 3 : 0);

	if (ARamCharacter* Fighter = GetFighter(); Fighter && Bound.Get() != Fighter)
	{
		Bound = Fighter;
		Fighter->GetArsenal()->OnHitLanded.AddUObject(this, &ARamHUD::OnHit);
	}
	const double Now = GetWorld()->GetTimeSeconds();
	Pops.RemoveAll([Now](const FPop& Pop) { return Now - Pop.At > 0.9; });
	if (GetOwningPlayerController()->WasInputKeyJustPressed(EKeys::M)) { bBigMap = !bBigMap; }
	if (GetOwningPlayerController()->WasInputKeyJustPressed(EKeys::Tab)) { bPack = !bPack; }
}

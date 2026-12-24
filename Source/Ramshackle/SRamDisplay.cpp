#include "SRamDisplay.h"
#include "RamArsenal.h"
#include "RamBuildComponent.h"
#include "RamCharacter.h"
#include "RamDrum.h"
#include "RamGameMode.h"
#include "RamHUD.h"
#include "RamMagpie.h"
#include "RamMovementComponent.h"
#include "RamPickup.h"
#include "RamPiece.h"
#include "RamStorm.h"
#include "RamVitals.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

using namespace RamStyle;

FSlateFontInfo RamStyle::Font(const ANSICHAR* Face, float Size) { return FCoreStyle::GetDefaultFontStyle(Face, Size); }

namespace
{
	/** Drawing helpers that remember where they are painting. */
	struct FPen
	{
		const FGeometry& Geometry;
		FSlateWindowElementList& Out;
		int32 Layer;

		void Brush(const FSlateBrush* Image, FVector2f At, FVector2f Size, FLinearColor Colour) const
		{
			FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(At)), Image, ESlateDrawEffect::None, Colour);
		}
		void Box(FVector2f At, FVector2f Size, FLinearColor Colour) const { Brush(FCoreStyle::Get().GetBrush("WhiteBrush"), At, Size, Colour); }
		void Line(const TArray<FVector2f>& Points, FLinearColor Colour, float Thickness = 2.f) const
		{
			FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Colour, true, Thickness);
		}
		void Ring(FVector2f Centre, float Radius, FLinearColor Colour, float Thickness = 2.f, float From = 0.f, float To = 1.f) const
		{
			TArray<FVector2f> Points;
			for (int32 i = 0; i <= 48; ++i)
			{
				const float Angle = (FMath::Lerp(From, To, i / 48.f) - 0.25f) * UE_TWO_PI;
				Points.Add(Centre + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
			}
			Line(Points, Colour, Thickness);
		}
		/** Align: 0 left, 0.5 centre, 1 right. */
		void Text(const FString& Words, FVector2f At, float Size, FLinearColor Colour, float Align = 0.f, const ANSICHAR* Face = "Bold") const
		{
			const FSlateFontInfo Info = Font(Face, Size);
			const FVector2f Extent(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Words, Info));
			const FVector2f Where(At.X - Extent.X * Align, At.Y);
			FSlateDrawElement::MakeText(Out, Layer, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Where + FVector2f(1.5f, 1.5f))), Words, Info, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.6f * Colour.A));
			FSlateDrawElement::MakeText(Out, Layer, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Where)), Words, Info, ESlateDrawEffect::None, Colour);
		}
	};

	FString Clock(float Seconds) { const int32 Whole = FMath::CeilToInt32(Seconds); return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60); }
	constexpr float MapHalf = 100800.f; // the map picture covers this far from the middle, cm
}

void SRamDisplay::Construct(const FArguments& Args, ARamHUD* InOwner)
{
	Owner = InOwner;
	SetCanTick(false);
	SetVisibility(EVisibility::HitTestInvisible);
}

static void PaintMap(const FPen& Pen, FSlateBrush& Image, const ARamGameMode& Mode, const APlayerController& PC, FVector2f At, float Size, FVector2f Middle, float Span, bool bNames)
{
	// Middle and Span are in map fractions: the part of the island shown.
	const FVector2f Low = Middle - Span * 0.5f;
	Image.SetUVRegion(FBox2f(Low, Low + Span));
	auto Place = [&](const FVector2D& World) { return At + ((FVector2f(World) / MapHalf + 1.f) * 0.5f - Low) / Span * Size; };

	Pen.Box(At - 5.f, FVector2f(Size + 10.f), Ink);
	Pen.Out.PushClip(FSlateClippingZone(Pen.Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(At))));
	Pen.Brush(&Image, At, FVector2f(Size), FLinearColor::White);
	const float PerWorld = Size / (Span * 2.f * MapHalf);
	if (const ARamStorm* Storm = Mode.GetStorm(); Storm && Storm->IsActive())
	{
		Pen.Ring(Place(Storm->GetCentre()), Storm->GetRadius() * PerWorld, Rust, 4.f);
		Pen.Ring(Place(Storm->GetNextCentre()), Storm->GetNextRadius() * PerWorld, FLinearColor::White, 2.f);
	}
	if (const ARamMagpie* Craft = Mode.GetCraft())
	{
		Pen.Line({ Place(FVector2D(Craft->GetStart())), Place(FVector2D(Craft->GetStart() + Craft->GetHeading() * Craft->GetLength())) }, Brass, 3.f);
	}
	if (bNames)
	{
		for (const FRamPlace& Entry : Mode.GetPlaces()) { Pen.Text(Entry.Name, Place(FVector2D(Entry.Where)) - FVector2f(0.f, 9.f), 13.f, FLinearColor(1.f, 0.96f, 0.86f), 0.5f); }
	}
	if (const APawn* Pawn = PC.GetPawn())
	{
		const FVector2f Here = Place(FVector2D(Pawn->GetActorLocation()));
		const FVector2f Ahead(FVector2D(FRotator(0.f, PC.GetControlRotation().Yaw, 0.f).Vector()));
		const FVector2f Across(-Ahead.Y, Ahead.X);
		Pen.Line({ Here + Ahead * 10.f, Here - Ahead * 7.f + Across * 7.f, Here - Ahead * 3.f, Here - Ahead * 7.f - Across * 7.f, Here + Ahead * 10.f }, FLinearColor::White, 3.f);
	}
	Pen.Out.PopClip();
}

static void PaintHands(const FPen& Pen, const ARamHUD& Hud, const ARamCharacter& Me, FVector2f Screen)
{
	const URamArsenal& Arsenal = *Me.GetArsenal();
	const URamBuildComponent& Build = *Me.GetBuild();
	const URamVitals& Vitals = *Me.GetVitals();
	const float Middle = Screen.X * 0.5f;

	// Ten enamel cells each for shield and health.
	auto Gauge = [&](float Y, float Height, float Value, FLinearColor Colour)
	{
		for (int32 Cell = 0; Cell < 10; ++Cell)
		{
			const FVector2f At(Middle - 230.f + Cell * 46.f, Y);
			Pen.Box(At, FVector2f(43.f, Height), Ink);
			const float Full = FMath::Clamp(Value / 10.f - Cell, 0.f, 1.f);
			if (Full > 0.f) { Pen.Box(At, FVector2f(43.f * Full, Height), Colour); }
		}
		Pen.Text(FString::FromInt(FMath::CeilToInt32(Value)), FVector2f(Middle + 242.f, Y + Height * 0.5f - 13.f), 17.f, Colour);
	};
	Gauge(Screen.Y - 146.f, 9.f, Vitals.GetShield(), FLinearColor(0.05f, 0.62f, 0.56f));
	Gauge(Screen.Y - 130.f, 18.f, Vitals.GetHealth(), Vitals.GetHealth() < 30.f ? FLinearColor(0.9f, 0.12f, 0.03f) : Cream);
	Pen.Box(FVector2f(Middle - 230.f, Screen.Y - 106.f), FVector2f(457.f * Me.GetEnergy() / 100.f, 3.f), Brass);

	// Tool and five carry slots, or the four pieces while building.
	const bool bBuilding = Build.IsBuilding();
	const int32 Count = bBuilding ? 4 : 6;
	const float Wide = 96.f, Left = Middle - Count * (Wide + 6.f) * 0.5f, Top = Screen.Y - 92.f;
	static const TCHAR* PieceNames[] = { TEXT("Wall"), TEXT("Floor"), TEXT("Ramp"), TEXT("Roof") };
	static const TCHAR* PieceKeys[] = { TEXT("Q"), TEXT("C"), TEXT("F"), TEXT("X") };
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FRamStack* Stack = !bBuilding && Index > 0 && !Arsenal.GetSlot(Index - 1).IsEmpty() ? &Arsenal.GetSlot(Index - 1) : nullptr;
		const bool bActive = bBuilding ? int32(Build.GetPiece()) == Index : Arsenal.GetActive() == Index - 1;
		const FVector2f At(Left + Index * (Wide + 6.f), Top - (bActive ? 7.f : 0.f));
		Pen.Box(At, FVector2f(Wide, 66.f), bActive ? FLinearColor(0.10f, 0.075f, 0.05f, 0.92f) : Ink);
		Pen.Box(At + FVector2f(0.f, 62.f), FVector2f(Wide, 4.f), Stack ? RamItems::RarityColour(Stack->Rarity) : bActive ? Brass : FLinearColor(1.f, 1.f, 1.f, 0.1f));
		Pen.Text(bBuilding ? PieceKeys[Index] : *FString::FromInt(Index + 1), At + FVector2f(6.f, 3.f), 10.f, Dim);
		const FString Name = bBuilding ? PieceNames[Index] : Index == 0 ? FString(TEXT("Hook")) : Stack ? FString(Stack->Def().Name) : FString();
		if (bBuilding) { Pen.Text(Name, At + FVector2f(Wide * 0.5f, 22.f), 13.f, bActive ? FLinearColor::White : Cream, 0.5f); }
		else if (Index == 0 || Stack)
		{
			Pen.Brush(&Hud.Icons[Stack ? int32(Stack->Item) : 0], At + FVector2f(14.f, 4.f), FVector2f(68.f, 42.f), FLinearColor::White);
			Pen.Text(Name, At + FVector2f(6.f, 46.f), 9.f, bActive ? FLinearColor::White : Dim);
		}
		if (Stack) { Pen.Text(FString::FromInt(Stack->Def().bGun ? Stack->Loaded : Stack->Count), At + FVector2f(Wide - 7.f, 41.f), 11.f, Cream, 1.f); }
	}
	if (const FRamStack* Held = Arsenal.GetHeld(); Held && Held->Def().bGun && !bBuilding)
	{
		Pen.Text(FString::FromInt(Held->Loaded), FVector2f(Middle + 385.f, Screen.Y - 96.f), 32.f, Cream, 1.f, "Black");
		Pen.Text(FString::Printf(TEXT("/ %d"), Arsenal.GetReserve(Held->Def().Ammo)), FVector2f(Middle + 392.f, Screen.Y - 78.f), 15.f, Dim);
	}

	// Materials carried.
	static const TCHAR* Kinds[] = { TEXT("WOOD"), TEXT("STONE"), TEXT("METAL") };
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FVector2f At(Middle - 520.f, Screen.Y - 104.f + Index * 28.f);
		const bool bChosen = bBuilding && int32(Build.GetMaterialKind()) == Index;
		Pen.Box(At, FVector2f(136.f, 24.f), bChosen ? FLinearColor(0.10f, 0.075f, 0.05f, 0.92f) : Ink);
		Pen.Box(At, FVector2f(5.f, 24.f), ARamPiece::ColourOf(ERamMaterial(Index)) * 2.f);
		Pen.Text(Kinds[Index], At + FVector2f(13.f, 4.f), 10.f, bChosen ? FLinearColor::White : Dim);
		Pen.Text(FString::FromInt(Build.GetStock(ERamMaterial(Index))), At + FVector2f(128.f, 2.f), 13.f, Cream, 1.f);
		if (const float Age = float(Me.GetWorld()->GetTimeSeconds() - Build.GetGainAt(ERamMaterial(Index))); Age < 1.4f)
		{
			FLinearColor Colour = Brass * 1.4f;
			Colour.A = FMath::Clamp((1.4f - Age) * 3.f, 0.f, 1.f);
			Pen.Text(FString::Printf(TEXT("+%d"), Build.GetGain(ERamMaterial(Index))), At + FVector2f(-10.f - 14.f * FMath::Max(0.f, 0.15f - Age) / 0.15f, 1.f), 15.f, Colour, 1.f, "Black");
		}
	}
}

static void PaintAim(const FPen& Pen, const ARamHUD& Hud, const ARamCharacter& Me, FVector2f Centre, double Now)
{
	const URamArsenal& Arsenal = *Me.GetArsenal();
	if (!Me.GetBuild()->IsBuilding() && !Me.IsAboard())
	{
		// Three ticks that spread with the gun's cone.
		const float Gap = 6.f + Arsenal.GetSpread() * 7.f;
		for (int32 Tick = 0; Tick < 3; ++Tick)
		{
			const float Angle = (Tick / 3.f - 0.25f) * UE_TWO_PI + UE_PI;
			const FVector2f Way(FMath::Cos(Angle), FMath::Sin(Angle));
			Pen.Line({ Centre + Way * Gap, Centre + Way * (Gap + 9.f) }, FLinearColor::White, 2.5f);
		}
	}
	if (Now - Hud.HitAt < 0.18)
	{
		const FLinearColor Colour = Hud.bHitKilled ? Rust * 1.4f : FLinearColor::White;
		for (const FVector2f& Way : { FVector2f(1, 1), FVector2f(-1, 1), FVector2f(1, -1), FVector2f(-1, -1) }) { Pen.Line({ Centre + Way * 8.f, Centre + Way * 16.f }, Colour, 3.f); }
	}
	if (const float Busy = Arsenal.GetBusyFraction(); Busy >= 0.f)
	{
		Pen.Ring(Centre + FVector2f(0.f, 58.f), 22.f, Ink, 7.f);
		Pen.Ring(Centre + FVector2f(0.f, 58.f), 22.f, Brass, 5.f, 0.f, Busy);
		Pen.Text(FString::Printf(TEXT("%.1f"), Arsenal.GetBusySeconds()), Centre + FVector2f(0.f, 48.f), 12.f, FLinearColor::White, 0.5f);
	}

	// One prompt at a time, for whatever is closest to hand.
	FString Prompt, Detail;
	FLinearColor Accent = Brass;
	const ARamPiece* Piece = Me.GetBuild()->GetLookedAt();
	if (Me.GetBuild()->IsEditing()) { Prompt = TEXT("G  finish    RIGHT CLICK  reset"); }
	else
	{
		for (TActorIterator<ARamDrum> It(Me.GetWorld()); It && Prompt.IsEmpty(); ++It) { if (FVector::Dist(It->GetActorLocation(), Me.GetActorLocation()) < 260.f) { Prompt = TEXT("E  open supply drum"); } }
		if (Prompt.IsEmpty())
		{
			if (const ARamPickup* Pickup = Arsenal.NearestPickup())
			{
				Prompt = FString::Printf(TEXT("E  take %s%s"), Pickup->GetStack().Def().Name, Pickup->GetStack().Count > 1 ? *FString::Printf(TEXT(" x%d"), Pickup->GetStack().Count) : TEXT(""));
				Accent = RamItems::RarityColour(Pickup->GetStack().Rarity);
			}
			else if (Piece) { Prompt = TEXT("G  edit"); }
		}
	}
	if (!Prompt.IsEmpty())
	{
		const FVector2f At = Centre + FVector2f(92.f, 18.f);
		Pen.Box(At, FVector2f(6.f, 30.f), Accent);
		Pen.Box(At + FVector2f(6.f, 0.f), FVector2f(22.f + Prompt.Len() * 8.2f, 30.f), Ink);
		Pen.Text(Prompt, At + FVector2f(16.f, 6.f), 12.f, Cream);
	}
	if (Piece)
	{
		const FVector2f At = Centre + FVector2f(-60.f, -64.f);
		Pen.Box(At, FVector2f(120.f, 8.f), Ink);
		Pen.Box(At, FVector2f(120.f * Piece->GetHealth() / Piece->GetMaxHealth(), 8.f), Brass);
		Pen.Text(FString::Printf(TEXT("%d / %d"), FMath::RoundToInt32(Piece->GetHealth()), FMath::RoundToInt32(Piece->GetMaxHealth())), At + FVector2f(60.f, -19.f), 10.f, Cream, 0.5f);
	}
}

int32 SRamDisplay::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	ARamHUD* Hud = Owner.Get();
	const ARamGameMode* Mode = Hud ? Hud->GetMode() : nullptr;
	const ARamCharacter* Me = Hud ? Hud->GetFighter() : nullptr;
	APlayerController* PC = Hud ? Hud->GetOwningPlayerController() : nullptr;
	if (!Mode || !PC || Mode->GetMatch() == ERamMatch::Lobby) { return Layer; }

	const FPen Pen{ Geometry, Out, Layer };
	const FPen Over{ Geometry, Out, Layer + 1 };
	const FVector2f Screen(Geometry.GetLocalSize());
	const double Now = Hud->GetWorld()->GetTimeSeconds();

	// Bearing tape. North is -Y in the world.
	const float Yaw = FRotator::ClampAxis(PC->GetControlRotation().Yaw + 90.f);
	Pen.Box(FVector2f(Screen.X * 0.5f - 280.f, 14.f), FVector2f(560.f, 30.f), Ink);
	for (int32 Mark = 0; Mark < 24; ++Mark)
	{
		const float Off = FMath::FindDeltaAngleDegrees(Yaw, Mark * 15.f);
		if (FMath::Abs(Off) > 66.f) { continue; }
		static const TCHAR* Points[] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
		const bool bMain = Mark % 3 == 0;
		FLinearColor Colour = bMain ? Cream : Dim;
		Colour.A *= 1.f - FMath::Square(Off / 70.f);
		Over.Text(bMain ? Points[Mark / 3] : *FString::FromInt(Mark * 15), FVector2f(Screen.X * 0.5f + Off * 4.f, bMain ? 17.f : 21.f), bMain ? 15.f : 10.f, Colour, 0.5f);
	}
	Over.Box(FVector2f(Screen.X * 0.5f - 1.5f, 44.f), FVector2f(3.f, 8.f), Brass);

	// Map, with match facts beneath it.
	const APawn* Pawn = PC->GetPawn();
	const FVector2f Here = Pawn ? (FVector2f(FVector2D(Pawn->GetActorLocation())) / MapHalf + 1.f) * 0.5f : FVector2f(0.5f);
	const float MiniSpan = Me && (Me->IsAboard() || Me->GetRamMovement()->GetAirState() != ERamAirState::Grounded) ? 0.8f : 0.24f;
	PaintMap(Pen, Hud->MiniMap, *Mode, *PC, FVector2f(24.f, 24.f), 250.f, Here, MiniSpan, false);
	FString Status;
	FLinearColor StatusColour = Cream;
	const ARamStorm* Storm = Mode->GetStorm();
	if (Mode->GetMatch() == ERamMatch::Waiting) { Status = TEXT("BOARDING IN ") + Clock(Mode->GetTimeLeft()); }
	else if (Storm && Storm->IsActive()) { Status = (Storm->IsClosing() ? TEXT("ASH CLOSING ") : TEXT("ASH MOVES IN ")) + Clock(Storm->GetTimeLeft()); StatusColour = Storm->IsClosing() ? Rust * 1.4f : Cream; }
	else { Status = TEXT("SKIES CLEAR"); }
	Pen.Box(FVector2f(19.f, 284.f), FVector2f(260.f, 54.f), Ink);
	Over.Text(Status, FVector2f(30.f, 288.f), 14.f, StatusColour);
	Over.Text(Mode->GetMatch() == ERamMatch::Waiting ? FString(TEXT("Warm up on The Stub")) : FString::Printf(TEXT("%d standing     %d taken out"), Mode->GetAlive(), Mode->GetKills()), FVector2f(30.f, 312.f), 11.f, Dim);

	// Who beat whom.
	float FeedY = 24.f;
	for (const FRamFeedLine& Entry : Mode->GetFeed())
	{
		const float Age = float(Now - Entry.At);
		if (Age > 7.f) { continue; }
		FLinearColor Colour = Entry.bMine ? Brass * 1.3f : Cream;
		Colour.A = FMath::Clamp(7.f - Age, 0.f, 1.f);
		Over.Text(Entry.Text, FVector2f(Screen.X - 24.f, FeedY), 12.f, Colour, 1.f);
		FeedY += 22.f;
	}

	if (Me && Me->GetVitals()->IsAlive() && Mode->GetMatch() != ERamMatch::Over)
	{
		if (Me->IsAboard()) { Over.Text(Mode->GetCraft() && Mode->GetCraft()->CanJump() ? TEXT("SPACE  jump") : TEXT("Doors locked"), FVector2f(Screen.X * 0.5f, Screen.Y * 0.72f), 22.f, Cream, 0.5f); }
		else
		{
			const ERamAirState Air = Me->GetRamMovement()->GetAirState();
			if (Air != ERamAirState::Grounded) { Over.Text(Air == ERamAirState::Skydiving ? TEXT("SPACE  open glider     look down to dive faster") : TEXT("SPACE  fold glider"), FVector2f(Screen.X * 0.5f, Screen.Y * 0.72f), 16.f, Cream, 0.5f); }
			PaintHands(Over, *Hud, *Me, Screen);
			PaintAim(Over, *Hud, *Me, Screen * 0.5f, Now);
		}
		if (const float Age = float(Now - Me->HurtAt); Age < 1.1f)
		{
			// Red at the edges for any hurt, and an arc towards whoever fired.
			const float Fade = 1.f - Age / 1.1f, Deep = 46.f * Fade;
			const FLinearColor Red(0.8f, 0.05f, 0.01f, 0.42f * Fade);
			Pen.Box(FVector2f::ZeroVector, FVector2f(Screen.X, Deep), Red);
			Pen.Box(FVector2f(0.f, Screen.Y - Deep), FVector2f(Screen.X, Deep), Red);
			Pen.Box(FVector2f(0.f, Deep), FVector2f(Deep, Screen.Y - Deep * 2.f), Red);
			Pen.Box(FVector2f(Screen.X - Deep, Deep), FVector2f(Deep, Screen.Y - Deep * 2.f), Red);
			if (Me->bHurtAimed)
			{
				const float Bearing = FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(PC->GetControlRotation().Yaw, (Me->HurtFrom - Me->GetActorLocation()).Rotation().Yaw));
				TArray<FVector2f> Arc;
				for (int32 Step = -5; Step <= 5; ++Step)
				{
					const float Angle = Bearing + Step * 0.05f;
					Arc.Add(Screen * 0.5f + FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)) * 170.f);
				}
				Over.Line(Arc, FLinearColor(1.f, 0.16f, 0.04f, Fade), 7.f);
			}
		}
		if (Storm && Storm->IsActive() && Storm->IsOutside(Me->GetActorLocation()))
		{
			Pen.Box(FVector2f::ZeroVector, Screen, FLinearColor(0.35f, 0.07f, 0.02f, 0.13f));
			Over.Text(TEXT("ASHFALL: get to the circle"), FVector2f(Screen.X * 0.5f, 70.f), 18.f, Rust * 1.5f, 0.5f);
		}
	}

	for (const ARamHUD::FPop& Pop : Hud->Pops)
	{
		FVector2D At;
		const float Age = float(Now - Pop.At);
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Pop.Where, At, false)) { continue; }
		FLinearColor Colour = Pop.Colour;
		Colour.A = FMath::Clamp((0.9f - Age) * 4.f, 0.f, 1.f);
		Over.Text(Pop.Text, FVector2f(At) + FVector2f(Pop.Drift * Age + 18.f, -58.f * Age - 24.f), Pop.Size, Colour, 0.f, "Black");
	}

	if (Hud->bBigMap)
	{
		const FPen Top{ Geometry, Out, Layer + 3 };
		const float Size = FMath::Min(Screen.X, Screen.Y) - 110.f;
		PaintMap(Top, Hud->BigMap, *Mode, *PC, (Screen - Size) * 0.5f, Size, FVector2f(0.5f), 1.f, true);
	}
	return Layer + 4;
}

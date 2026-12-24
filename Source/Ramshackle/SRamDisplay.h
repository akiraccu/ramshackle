#pragma once
#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class ARamHUD;

namespace RamStyle
{
	inline const FLinearColor Cream(0.90f, 0.78f, 0.58f), Rust(0.70f, 0.17f, 0.04f), Teal(0.03f, 0.42f, 0.38f), Brass(0.80f, 0.45f, 0.10f), Ink(0.018f, 0.015f, 0.022f, 0.74f), Dim(0.90f, 0.78f, 0.58f, 0.55f);
	FSlateFontInfo Font(const ANSICHAR* Face, float Size);
}

/** The in-match display, painted directly. Positions are in slate units from the screen edges. */
class SRamDisplay : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SRamDisplay) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& Args, ARamHUD* InOwner);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920.0, 1080.0); }

private:
	TWeakObjectPtr<ARamHUD> Owner;
};

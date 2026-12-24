#pragma once
#include "CoreMinimal.h"
#include "RamTypes.generated.h"

/** How the character is travelling through the air. Ordinary jumps count as Grounded. */
UENUM(BlueprintType)
enum class ERamAirState : uint8 { Grounded, Skydiving, Gliding };

UENUM(BlueprintType)
enum class ERamMaterial : uint8 { Wood, Stone, Metal };

UENUM(BlueprintType)
enum class ERamPiece : uint8 { Wall, Floor, Ramp, Roof };

UENUM(BlueprintType)
enum class ERamRarity : uint8 { Common, Uncommon, Rare, Epic, Legendary };

UENUM(BlueprintType)
enum class ERamItem : uint8 { None, Rattler, Stitcher, Boiler, Longcase, PatchKit, FizzTonic, Count UMETA(Hidden) };

UENUM(BlueprintType)
enum class ERamAmmo : uint8 { Light, Heavy, Shells };

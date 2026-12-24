#pragma once
#include "CoreMinimal.h"
#include "RamTypes.h"
class UAudioComponent;
class USoundBase;
class UStaticMesh;

namespace RamArt
{
	/** A prop by name, or a plain cube if it has not been imported. */
	UStaticMesh* Mesh(const TCHAR* Name);
	const TCHAR* NameOf(ERamItem Item);
	const TCHAR* NameOf(ERamMaterial Kind);
	USoundBase* Sound(const TCHAR* Name);
	/** Loads every prop and sound and keeps them, so nothing is read from disk in the middle of a fight. */
	void Preload();
	/** A sound for the player's ears only, with no position. */
	void Play(const UObject* Context, const TCHAR* Name, float Volume = 1.f);
	/** Keeps a repeating sound at a volume, starting it the first time it is heard and stopping it at silence. */
	void Hum(AActor* Owner, TObjectPtr<UAudioComponent>& Loop, const TCHAR* Name, float Volume, float Pitch = 1.f);
	/** A sound out in the world that fades over Reach centimetres. */
	void PlayAt(const UObject* Context, const TCHAR* Name, const FVector& Where, float Reach = 5000.f, float Volume = 1.f);
}

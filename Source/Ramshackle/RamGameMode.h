#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RamGameMode.generated.h"

class ARamCharacter;
class ARamMagpie;
class ACameraActor;
class ARamScenery;
class ARamSparks;
class ARamStorm;

UENUM(BlueprintType)
enum class ERamMatch : uint8 { Lobby, Waiting, Flight, Fight, Over };

struct FRamPlace { FString Name; FVector Where = FVector::ZeroVector; float Radius = 0.f; };
struct FRamFeedLine { FString Text; double At = 0.0; bool bMine = false; };

/** Runs a match from lobby to last one standing. */
UCLASS()
class RAMSHACKLE_API ARamGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ARamGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	/** Fighters are created by the match itself, not on login. */
	virtual void RestartPlayer(AController* NewPlayer) override {}

	void PressPlay();
	void BackToLobby();
	void LeaveCraft(ARamCharacter* Who);
	void NotifyDeath(ARamCharacter* Who, AController* Killer);

	bool CanHurt() const { return Match == ERamMatch::Flight || Match == ERamMatch::Fight; }
	ERamMatch GetMatch() const { return Match; }
	float GetTimeLeft() const { return TimeLeft; }
	int32 GetAlive() const { return Alive; }
	int32 GetKills() const { return Kills; }
	int32 GetPlacement() const { return Placement; }
	ARamStorm* GetStorm() const { return Storm; }
	ARamMagpie* GetCraft() const { return Craft; }
	ARamSparks* GetSparks() const { return Sparks; }
	const TArray<FRamPlace>& GetPlaces() const { return Places; }
	const TArray<FRamFeedLine>& GetFeed() const { return Feed; }

	static constexpr int32 NumFighters = 40;

private:
	void LoadPlaces();
	void Enter(ERamMatch Next);
	void DressLobby(ACameraActor* Shot);
	void StartWaiting();
	void StartFlight();
	/** Puts the next few fighters aboard. Spread over frames so that take-off does not stall. */
	void BoardSome(int32 Most);
	void ScatterLoot();
	ARamCharacter* SpawnFighter(const FVector& Where, bool bPlayer);

	UPROPERTY(Transient) TObjectPtr<ARamScenery> Scenery;
	UPROPERTY(Transient) TObjectPtr<ARamSparks> Sparks;
	UPROPERTY(Transient) TObjectPtr<ARamStorm> Storm;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> LobbyProps;
	UPROPERTY(Transient) TObjectPtr<ARamMagpie> Craft;
	UPROPERTY(Transient) TArray<TObjectPtr<ARamCharacter>> Fighters;
	TArray<FRamPlace> Places;
	TArray<FRamFeedLine> Feed;
	ERamMatch Match = ERamMatch::Lobby;
	float TimeLeft = 0.f;
	float StormIn = 0.f;
	int32 Alive = 0;
	int32 Boarded = 0;
	int32 Kills = 0;
	int32 Placement = 0;
	/** Test runs only: every fighter is a bot and the game closes when one is left. */
	bool bBotsOnly = false;
};

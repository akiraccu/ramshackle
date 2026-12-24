#include "RamVitals.h"

float URamVitals::Hurt(float Amount, bool bIgnoreShield, AController* From)
{
	if (!IsAlive() || Amount <= 0.f) { return 0.f; }
	const float Soaked = bIgnoreShield ? 0.f : FMath::Min(Shield, Amount);
	const float Taken = FMath::Min(Health, Amount - Soaked);
	Shield -= Soaked;
	Health -= Taken;
	if (Health <= 0.f) { OnDied.Broadcast(From); }
	return Soaked + Taken;
}

void URamVitals::Restore(float AddHealth, float HealthCap, float AddShield, float ShieldCap)
{
	if (!IsAlive()) { return; }
	Health = FMath::Max(Health, FMath::Min(Health + AddHealth, HealthCap));
	Shield = FMath::Max(Shield, FMath::Min(Shield + AddShield, ShieldCap));
}

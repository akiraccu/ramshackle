using UnrealBuildTool;

public class Ramshackle : ModuleRules
{
	public Ramshackle(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"UMG", "Slate", "SlateCore", "AIModule", "NavigationSystem", "ProceduralMeshComponent", "Json", "AnimationCore", "AudioMixer"
		});
		PublicIncludePaths.Add(ModuleDirectory);
	}
}

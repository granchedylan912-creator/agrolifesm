// Module de la ferme : champs, cultures, outils et véhicules agricoles.

using UnrealBuildTool;

public class AgroFarming : ModuleRules
{
	public AgroFarming(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Fichiers à plat dans le dossier du module (et Tests/)
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"ChaosVehicles"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "DeveloperSettings" });
	}
}

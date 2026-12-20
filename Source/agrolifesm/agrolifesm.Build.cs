// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

using UnrealBuildTool;

public class agrolifesm : ModuleRules
{
	public agrolifesm(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "DeveloperSettings" });

		PublicIncludePaths.AddRange(new string[] {
			"agrolifesm",
			"agrolifesm/Farming",
			"agrolifesm/Variant_Platforming",
			"agrolifesm/Variant_Platforming/Animation",
			"agrolifesm/Variant_Combat",
			"agrolifesm/Variant_Combat/AI",
			"agrolifesm/Variant_Combat/Animation",
			"agrolifesm/Variant_Combat/Gameplay",
			"agrolifesm/Variant_Combat/Interfaces",
			"agrolifesm/Variant_Combat/UI",
			"agrolifesm/Variant_SideScrolling",
			"agrolifesm/Variant_SideScrolling/AI",
			"agrolifesm/Variant_SideScrolling/Gameplay",
			"agrolifesm/Variant_SideScrolling/Interfaces",
			"agrolifesm/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}

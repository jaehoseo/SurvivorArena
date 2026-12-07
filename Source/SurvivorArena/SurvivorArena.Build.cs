// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class SurvivorArena : ModuleRules
{
	public SurvivorArena(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		// Allow includes relative to the module root, e.g. #include "UI/TitleMenuWidget.h"
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "UMG", "DeveloperSettings" });

		// Landscape: monster spawn points are checked to be on the terrain (ALandscapeProxy)
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "EngineSettings", "Landscape" });

		// Weapons: skill FX (Niagara), weapon data file (Content/Data/SurvivorSkills.json)
		PrivateDependencyModuleNames.AddRange(new string[] { "Niagara", "Json", "JsonUtilities" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}

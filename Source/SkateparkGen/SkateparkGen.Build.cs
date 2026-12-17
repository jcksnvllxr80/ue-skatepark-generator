using UnrealBuildTool;

public class SkateparkGen : ModuleRules
{
	public SkateparkGen(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.Add("ProceduralMeshComponent");
		// The buttons that change parks in the editor
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "AssetRegistry" });
		}
	}
}

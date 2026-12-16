using UnrealBuildTool;

public class SkateparkGen : ModuleRules
{
	public SkateparkGen(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.Add("ProceduralMeshComponent");
	}
}

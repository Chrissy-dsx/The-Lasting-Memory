using UnrealBuildTool;
public class MemoryAI : ModuleRules
{
    public MemoryAI(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "AIModule", "NavigationSystem", "PCG", "Niagara", "ProceduralMeshComponent" });
        PrivateDependencyModuleNames.AddRange(new string[] { "PhysicsCore", "ClothingSystemRuntimeInterface", "InputCore", "Slate", "SlateCore", "Json", "UMG" });
        if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "AssetRegistry", "BlueprintGraph", "KismetCompiler", "BehaviorTreeEditor", "AIGraph" });
    }
}
// Memory-item runtime checks are compiled with this module.


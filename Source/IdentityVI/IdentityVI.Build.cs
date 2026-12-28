using UnrealBuildTool;

public class IdentityVI : ModuleRules
{
	public IdentityVI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"UMG", "ApplicationCore", "Slate", "SlateCore", "Sockets", "EOSShared", "EOSSDK", "SocketSubsystemEOS", "OnlineSubsystem", "OnlineSubsystemUtils"
		});

		// 允许 #include "Core/IVTypes.h" 这种从模块根目录开始的写法
		PublicIncludePaths.Add(ModuleDirectory);
	}
}

// Copyright Epic Games, Inc. All Rights Reserved.

using System.IO;
using UnrealBuildTool;

public class ARCoreCameraCapture : ModuleRules
{
	public ARCoreCameraCapture(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		
		PublicIncludePaths.AddRange(
			new string[] {
				// ... add public include paths required here ...
			}
			);
				
		
		PrivateIncludePaths.AddRange(
			new string[] {
				// ... add other private include paths required here ...
			}
			);
			
		
		PublicDependencyModuleNames.AddRange(
			new string[]
			{
                "Core",
                "CoreUObject",
                "Engine",
                "AugmentedReality",
            }
			);
			
		
		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"CoreUObject",
				"Engine",
				"Slate",
				"SlateCore",
				// ... add private dependencies that you statically link with here ...	
			}
			);
		
		
		DynamicallyLoadedModuleNames.AddRange(
			new string[]
			{
				// ... add any modules that your module loads dynamically here ...
			}
			);


        if (Target.Platform == UnrealTargetPlatform.Android)
        {
            PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "Launch",
                "GoogleARCoreBase",
                "GoogleARCoreRendering"
            }
            );

            // Add private include path for GoogleARCoreDevice.h
            PrivateIncludePaths.AddRange(
            new string[] {
                Path.Combine(EngineDirectory,
                    "Plugins/Runtime/AR/Google/GoogleARCore/Source/GoogleARCoreBase/Private"),
                Path.Combine(EngineDirectory,
                    "Plugins/Runtime/AR/Google/GoogleARCore/Source/GoogleARCoreRendering/Private")
                }
            );

            PublicDependencyModuleNames.AddRange(new string[] { "ImageWrapper" }); // debug: save the image

            // CRITICAL: Add ARCore SDK include paths
            // This provides access to arcore_c_api.h
            string ARCoreSDKPath = Path.Combine(EngineDirectory,
                "Source/ThirdParty/GoogleARCore");

            PublicIncludePaths.Add(Path.Combine(ARCoreSDKPath, "include"));

            // Also try the alternative location in case of different UE versions
            /*string AltARCoreSDKPath = Path.Combine(ModuleDirectory, "..", "..", "..", "..",
                "Engine/Source/ThirdParty/GoogleARCore");
            if (Directory.Exists(Path.Combine(AltARCoreSDKPath, "include")))
            {
                PublicIncludePaths.Add(Path.Combine(AltARCoreSDKPath, "include"));
            }*/

            // FIXED: Correct path to APL file
            // APL file is in plugin root, not in Source folder
            // Path structure: Plugins/ARCoreCameraCapture/ARCoreCameraCapture_APL.xml
            string PluginDir = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", ".."));
            string APLFile = Path.Combine(PluginDir, "ARCoreCameraCapture_APL.xml");

            AdditionalPropertiesForReceipt.Add("AndroidPlugin", APLFile);
            System.Console.WriteLine("ARCoreCameraCapture: Using APL file at: " + APLFile);
        }
    }
}

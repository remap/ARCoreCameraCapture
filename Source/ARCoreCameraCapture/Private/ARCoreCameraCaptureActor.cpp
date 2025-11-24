// ARCoreCameraCaptureActor.cpp
// Pure camera capture actor - generates RGB data for Blueprint consumption

#include "ARCoreCameraCaptureActor.h"
#include "DrawDebugHelpers.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformFilemanager.h"

AARCoreCameraCaptureActor::AARCoreCameraCaptureActor()
{
    PrimaryActorTick.bCanEverTick = true;

    // Configuration defaults
    bEnableCameraCapture = true;
    TargetFPS = 15;

    // Image saving settings
    bEnableImageSaving = false;  // Disable by default for performance
    SaveImageEveryNFrames = 30;
    SavedImageCounter = 0;

    // Internal state
    TimeSinceLastCapture = 0.0f;
    FrameCounter = 0;
    TotalProcessingTime = 0.0f;

    // Frame storage
    LastFrameWidth = 0;
    LastFrameHeight = 0;
    LastFrameTimestamp = 0;
    bHasValidFrame = false;
}

void AARCoreCameraCaptureActor::BeginPlay()
{
    Super::BeginPlay();

    // Create output directory for saved images if enabled
    if (bEnableImageSaving)
    {
        FString SavePath = FPaths::ProjectSavedDir() / TEXT("ARCoreFrames");
        IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();

        if (!PlatformFile.DirectoryExists(*SavePath))
        {
            PlatformFile.CreateDirectory(*SavePath);
            UE_LOG(LogTemp, Log, TEXT("Created directory for frame saving: %s"), *SavePath);
        }
    }

    // Wait a moment for ARCore to initialize
    FTimerHandle InitTimerHandle;
    GetWorld()->GetTimerManager().SetTimer(InitTimerHandle, [this]()
        {
            bool bSuccess = UARCoreCameraCaptureBPLibrary::InitializeARCoreCapture();

            if (bSuccess)
            {
                UE_LOG(LogTemp, Log, TEXT("ARCore camera capture initialized successfully"));
                CaptureInterval = 1.0f / static_cast<float>(TargetFPS);

                int32 ExpectedWidth, ExpectedHeight;
                UARCoreCameraCaptureBPLibrary::GetExpectedFrameDimensions(ExpectedWidth, ExpectedHeight);
                UE_LOG(LogTemp, Log, TEXT("Expected frame size: %dx%d"), ExpectedWidth, ExpectedHeight);
            }
            else
            {
                UE_LOG(LogTemp, Error, TEXT("Failed to initialize ARCore camera capture"));
                bEnableCameraCapture = false;
            }
        }, 1.0f, false);
}

void AARCoreCameraCaptureActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Super::EndPlay(EndPlayReason);

    UARCoreCameraCaptureBPLibrary::ShutdownARCoreCapture();

    if (FrameCounter > 0)
    {
        float AvgProcessingTime = TotalProcessingTime / FrameCounter;
        UE_LOG(LogTemp, Log, TEXT("Camera Capture Stats: %d frames, avg %.2f ms per frame, %d images saved"),
            FrameCounter, AvgProcessingTime * 1000.0f, SavedImageCounter);
    }
}

void AARCoreCameraCaptureActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (!bEnableCameraCapture)
    {
        return;
    }

    TimeSinceLastCapture += DeltaTime;

    if (TimeSinceLastCapture >= CaptureInterval)
    {
        TimeSinceLastCapture = 0.0f;

        double StartTime = FPlatformTime::Seconds();

        FARCoreCameraFrame CapturedFrame;
        bool bSuccess = UARCoreCameraCaptureBPLibrary::CaptureARCoreFrame(CapturedFrame);

        if (bSuccess)
        {
            FrameCounter++;

            // Store frame data for Blueprint access
            LastCapturedRGBData = CapturedFrame.RGBData;
            LastFrameWidth = CapturedFrame.Width;
            LastFrameHeight = CapturedFrame.Height;
            LastFrameTimestamp = CapturedFrame.Timestamp;
            bHasValidFrame = true;

            // Save image to disk for verification (every N frames)
            if (bEnableImageSaving && (FrameCounter % SaveImageEveryNFrames == 0))
            {
                SaveFrameToDisk(CapturedFrame);
            }

            // Update performance metrics
            double ProcessingTime = FPlatformTime::Seconds() - StartTime;
            TotalProcessingTime += ProcessingTime;

            // Notify Blueprint - simple event with metadata
            OnFrameCaptured(CapturedFrame.Width, CapturedFrame.Height, CapturedFrame.Timestamp);

            // Process frame (for future extensions)
            ProcessCapturedFrame(CapturedFrame);

            // Notify Blueprint - event with actual data (use sparingly, can be expensive)
            // Blueprints can also call GetLastCapturedFrameData() when needed instead
            // OnFrameDataReady(LastCapturedRGBData, LastFrameWidth, LastFrameHeight);

            if (FrameCounter % 30 == 0)
            {
                UE_LOG(LogTemp, Log, TEXT("Captured frame %d: %dx%d, processing time: %.2f ms"),
                    FrameCounter, CapturedFrame.Width, CapturedFrame.Height,
                    ProcessingTime * 1000.0f);
            }
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("Failed to capture ARCore frame at frame %d"), FrameCounter);
        }
    }
}

void AARCoreCameraCaptureActor::ProcessCapturedFrame(const FARCoreCameraFrame& Frame)
{
    // This is a hook for future extensions or custom processing
    // For now, data is just stored in member variables for Blueprint access

    // Example: You could add frame preprocessing, filtering, etc. here
}

bool AARCoreCameraCaptureActor::SaveFrameToDisk(const FARCoreCameraFrame& Frame)
{
    if (Frame.RGBData.Num() == 0)
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot save frame: RGBData is empty!"));
        return false;
    }

    int32 ExpectedRGBSize = Frame.Width * Frame.Height * 3;

    if (Frame.RGBData.Num() != ExpectedRGBSize)
    {
        UE_LOG(LogTemp, Error, TEXT("Frame data size mismatch! Expected %d bytes for RGB, got %d bytes"),
            ExpectedRGBSize, Frame.RGBData.Num());
        return false;
    }

    // Convert RGB to RGBA for ImageWrapper compatibility
    TArray<uint8> RGBAData;
    RGBAData.SetNumUninitialized(Frame.Width * Frame.Height * 4);

    const uint8* SrcPtr = Frame.RGBData.GetData();
    uint8* DstPtr = RGBAData.GetData();

    for (int32 i = 0; i < Frame.Width * Frame.Height; ++i)
    {
        DstPtr[i * 4 + 0] = SrcPtr[i * 3 + 0]; // R
        DstPtr[i * 4 + 1] = SrcPtr[i * 3 + 1]; // G
        DstPtr[i * 4 + 2] = SrcPtr[i * 3 + 2]; // B
        DstPtr[i * 4 + 3] = 255;                // A
    }

    FString Filename = FString::Printf(TEXT("ARCoreFrame_%04d_%dx%d_T%lld.png"),
        SavedImageCounter,
        Frame.Width,
        Frame.Height,
        Frame.Timestamp);

    FString FullPath = FPaths::ProjectSavedDir() / TEXT("ARCoreFrames") / Filename;

    IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName("ImageWrapper"));
    TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);

    if (!ImageWrapper.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to create image wrapper"));
        return false;
    }

    bool bSetRawSuccess = ImageWrapper->SetRaw(
        RGBAData.GetData(),
        RGBAData.Num(),
        Frame.Width,
        Frame.Height,
        ERGBFormat::RGBA,
        8
    );

    if (!bSetRawSuccess)
    {
        UE_LOG(LogTemp, Error, TEXT("SetRaw failed!"));
        return false;
    }

    TArray64<uint8> CompressedData = ImageWrapper->GetCompressed(100);

    if (CompressedData.Num() == 0)
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to compress image data"));
        return false;
    }

    bool bSaveSuccess = FFileHelper::SaveArrayToFile(CompressedData, *FullPath);

    if (bSaveSuccess)
    {
        SavedImageCounter++;
        UE_LOG(LogTemp, Log, TEXT("Saved frame to: %s (Size: %d KB)"),
            *FullPath, CompressedData.Num() / 1024);
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to save frame to: %s"), *FullPath);
    }

    return bSaveSuccess;
}

// === Blueprint-Accessible Functions ===

TArray<uint8> AARCoreCameraCaptureActor::GetLastCapturedFrameData() const
{
    return LastCapturedRGBData;
}

void AARCoreCameraCaptureActor::GetLastFrameDimensions(int32& OutWidth, int32& OutHeight) const
{
    OutWidth = LastFrameWidth;
    OutHeight = LastFrameHeight;
}

int64 AARCoreCameraCaptureActor::GetLastFrameTimestamp() const
{
    return LastFrameTimestamp;
}

bool AARCoreCameraCaptureActor::HasValidFrameData() const
{
    return bHasValidFrame && LastCapturedRGBData.Num() > 0;
}

void AARCoreCameraCaptureActor::GetCaptureStatistics(int32& OutFramesCaptured, float& OutAvgProcessingTimeMS) const
{
    OutFramesCaptured = FrameCounter;
    OutAvgProcessingTimeMS = (FrameCounter > 0) ? (TotalProcessingTime / FrameCounter) * 1000.0f : 0.0f;
}
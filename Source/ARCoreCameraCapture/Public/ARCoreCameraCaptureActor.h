// ARCoreCameraCaptureActor.h
// Pure camera capture actor - generates RGB data for Blueprint consumption

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ARCoreCameraCaptureBPLibrary.h"
#include "ARCoreCameraCaptureActor.generated.h"

UCLASS()
class ARCORECAMERACAPTURE_API AARCoreCameraCaptureActor : public AActor
{
    GENERATED_BODY()

public:
    AARCoreCameraCaptureActor();

    virtual void Tick(float DeltaTime) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // === Configuration ===

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera Capture")
    bool bEnableCameraCapture;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera Capture", meta = (ClampMin = "1", ClampMax = "30"))
    int32 TargetFPS;

    // === Image Saving Configuration ===

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera Capture|Debug")
    bool bEnableImageSaving;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera Capture|Debug", meta = (ClampMin = "1", ClampMax = "300"))
    int32 SaveImageEveryNFrames;

    // === Blueprint-Accessible Functions ===

    /** Get the last captured frame's RGB data */
    UFUNCTION(BlueprintCallable, Category = "Camera Capture")
    TArray<uint8> GetLastCapturedFrameData() const;

    /** Get the last captured frame dimensions */
    UFUNCTION(BlueprintCallable, Category = "Camera Capture")
    void GetLastFrameDimensions(int32& OutWidth, int32& OutHeight) const;

    /** Get the last frame timestamp */
    UFUNCTION(BlueprintCallable, Category = "Camera Capture")
    int64 GetLastFrameTimestamp() const;

    /** Check if a frame is available */
    UFUNCTION(BlueprintCallable, Category = "Camera Capture")
    bool HasValidFrameData() const;

    /** Get capture statistics */
    UFUNCTION(BlueprintCallable, Category = "Camera Capture")
    void GetCaptureStatistics(int32& OutFramesCaptured, float& OutAvgProcessingTimeMS) const;

    // === Blueprint Events ===

    /** Called when a new frame is captured and ready */
    UFUNCTION(BlueprintImplementableEvent, Category = "Camera Capture")
    void OnFrameCaptured(int32 Width, int32 Height, int64 Timestamp);

    /** Called when frame data is updated (after processing) */
    UFUNCTION(BlueprintImplementableEvent, Category = "Camera Capture")
    void OnFrameDataReady(const TArray<uint8>& RGBData, int32 Width, int32 Height);

protected:
    /** Internal frame processing */
    void ProcessCapturedFrame(const FARCoreCameraFrame& Frame);

    /** Save frame to disk for debugging */
    bool SaveFrameToDisk(const FARCoreCameraFrame& Frame);

private:
    float TimeSinceLastCapture;
    float CaptureInterval;
    int32 FrameCounter;
    int32 SavedImageCounter;

    // Performance tracking
    double TotalProcessingTime;

    // Store last captured frame
    TArray<uint8> LastCapturedRGBData;
    int32 LastFrameWidth;
    int32 LastFrameHeight;
    int64 LastFrameTimestamp;
    bool bHasValidFrame;
};
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ARCoreCameraCaptureBPLibrary.generated.h"

/**
 * FINAL VERSION - All issues fixed
 * - Platform-specific compilation
 * - Bounds checking to prevent crashes
 * - Proper YPixelStride handling
 */

USTRUCT(BlueprintType)
struct FARCoreCameraFrame
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "ARCore Camera")
    TArray<uint8> RGBData;

    UPROPERTY(BlueprintReadOnly, Category = "ARCore Camera")
    int32 Width;

    UPROPERTY(BlueprintReadOnly, Category = "ARCore Camera")
    int32 Height;

    UPROPERTY(BlueprintReadOnly, Category = "ARCore Camera")
    int64 Timestamp;

    FARCoreCameraFrame()
        : Width(0)
        , Height(0)
        , Timestamp(0)
    {
    }
};

class FARCoreCameraCaptureImpl
{
public:
    FARCoreCameraCaptureImpl();
    ~FARCoreCameraCaptureImpl();

    bool Initialize();
    void Shutdown();
    bool CaptureFrame(FARCoreCameraFrame& OutFrame);
    bool IsInitialized() const { return bIsInitialized; }

private:
    bool bIsInitialized;

#if PLATFORM_ANDROID
    void* ARCoreDevicePtr;

    bool ConvertYUV420ToRGB(const uint8* YPlane, const uint8* UPlane, const uint8* VPlane,
        int32 Width, int32 Height,
        int32 YRowStride, int32 YPixelStride,
        int32 UVRowStride, int32 UVPixelStride,
        int32 YDataLength, int32 UDataLength, int32 VDataLength,
        TArray<uint8>& OutRGB);

    static inline uint8 ClampToByte(int32 Value)
    {
        return (uint8)FMath::Clamp(Value, 0, 255);
    }
#endif
};

UCLASS()
class ARCORECAMERACAPTURE_API UARCoreCameraCaptureBPLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "ARCore Camera", meta = (DisplayName = "Initialize ARCore Capture"))
    static bool InitializeARCoreCapture();

    UFUNCTION(BlueprintCallable, Category = "ARCore Camera", meta = (DisplayName = "Capture ARCore Frame"))
    static bool CaptureARCoreFrame(FARCoreCameraFrame& OutFrame);

    UFUNCTION(BlueprintCallable, Category = "ARCore Camera", meta = (DisplayName = "Shutdown ARCore Capture"))
    static void ShutdownARCoreCapture();

    UFUNCTION(BlueprintPure, Category = "ARCore Camera", meta = (DisplayName = "Is ARCore Capture Initialized"))
    static bool IsARCoreCaptureInitialized();

    UFUNCTION(BlueprintPure, Category = "ARCore Camera", meta = (DisplayName = "Get Expected Frame Dimensions"))
    static void GetExpectedFrameDimensions(int32& OutWidth, int32& OutHeight);

private:
    static TSharedPtr<FARCoreCameraCaptureImpl> CaptureImpl;
};
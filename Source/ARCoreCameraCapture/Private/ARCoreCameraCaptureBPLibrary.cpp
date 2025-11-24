#include "ARCoreCameraCaptureBPLibrary.h"

#if PLATFORM_ANDROID
#include "GoogleARCoreCameraImage.h"
#include "GoogleARCoreTypes.h"
#include "GoogleARCoreDevice.h"
#endif

TSharedPtr<FARCoreCameraCaptureImpl> UARCoreCameraCaptureBPLibrary::CaptureImpl = nullptr;

FARCoreCameraCaptureImpl::FARCoreCameraCaptureImpl()
    : bIsInitialized(false)
#if PLATFORM_ANDROID
    , ARCoreDevicePtr(nullptr)
#endif
{
}

FARCoreCameraCaptureImpl::~FARCoreCameraCaptureImpl()
{
    Shutdown();
}

bool FARCoreCameraCaptureImpl::Initialize()
{
#if PLATFORM_ANDROID
    if (bIsInitialized)
    {
        UE_LOG(LogTemp, Warning, TEXT("ARCore capture already initialized"));
        return true;
    }

    UE_LOG(LogTemp, Log, TEXT("Initializing ARCore camera capture..."));

    FGoogleARCoreDevice* ARCoreDevice = FGoogleARCoreDevice::GetInstance();
    if (!ARCoreDevice)
    {
        UE_LOG(LogTemp, Error, TEXT("FGoogleARCoreDevice instance not available"));
        return false;
    }

    if (!ARCoreDevice->GetIsARCoreSessionRunning())
    {
        UE_LOG(LogTemp, Error, TEXT("ARCore session is not running - please start AR session first"));
        return false;
    }

    bIsInitialized = true;
    UE_LOG(LogTemp, Log, TEXT("ARCore camera capture initialized successfully!"));
    return true;

#else
    UE_LOG(LogTemp, Error, TEXT("ARCore camera capture is only supported on Android"));
    return false;
#endif
}

void FARCoreCameraCaptureImpl::Shutdown()
{
    bIsInitialized = false;
}

bool FARCoreCameraCaptureImpl::CaptureFrame(FARCoreCameraFrame& OutFrame)
{
#if PLATFORM_ANDROID
    if (!bIsInitialized)
    {
        return false;
    }

    FGoogleARCoreDevice* ARCoreDevice = FGoogleARCoreDevice::GetInstance();
    if (!ARCoreDevice)
    {
        return false;
    }

    UGoogleARCoreCameraImage* CameraImage = nullptr;
    EGoogleARCoreFunctionStatus Status = ARCoreDevice->AcquireCameraImage(CameraImage);

    if (Status != EGoogleARCoreFunctionStatus::Success)
    {
        return false;
    }

    if (!CameraImage)
    {
        return false;
    }

    OutFrame.Width = CameraImage->GetWidth();
    OutFrame.Height = CameraImage->GetHeight();

    int32 PlaneCount = CameraImage->GetPlaneCount();
    if (PlaneCount != 3)
    {
        UE_LOG(LogTemp, Error, TEXT("Unexpected plane count: %d"), PlaneCount);
        CameraImage->Release();
        return false;
    }

    // CRITICAL FIX: The parameter order from GetPlaneData is:
    // GetPlaneData(PlaneIndex, OUT DataLength, OUT PixelStride, OUT RowStride)
    // But the values we're getting suggest the order might actually be:
    // GetPlaneData(PlaneIndex, OUT PixelStride, OUT RowStride, OUT DataLength)
    // OR the reference parameters are in wrong order in the call

    // Let's fix by using the correct order based on what we observe:
    // The API signature is: GetPlaneData(int32 PlaneIndex, int32& DataLength, int32& PixelStride, int32& RowStride)

    int32 YDataLength = 0;
    int32 YPixelStride = 0;
    int32 YRowStride = 0;
    const uint8* YPlane = CameraImage->GetPlaneData(0, YDataLength, YPixelStride, YRowStride);

    int32 UDataLength = 0;
    int32 UPixelStride = 0;
    int32 URowStride = 0;
    const uint8* UPlane = CameraImage->GetPlaneData(1, UDataLength, UPixelStride, URowStride);

    int32 VDataLength = 0;
    int32 VPixelStride = 0;
    int32 VRowStride = 0;
    const uint8* VPlane = CameraImage->GetPlaneData(2, VDataLength, VPixelStride, VRowStride);

    if (!YPlane || !UPlane || !VPlane)
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to get plane data pointers"));
        CameraImage->Release();
        return false;
    }

    // Debug: Log what we actually got
    UE_LOG(LogTemp, Log, TEXT("RAW Y: DataLength=%d, PixelStride=%d, RowStride=%d"),
        YDataLength, YPixelStride, YRowStride);
    UE_LOG(LogTemp, Log, TEXT("RAW U: DataLength=%d, PixelStride=%d, RowStride=%d"),
        UDataLength, UPixelStride, URowStride);
    UE_LOG(LogTemp, Log, TEXT("RAW V: DataLength=%d, PixelStride=%d, RowStride=%d"),
        VDataLength, VPixelStride, VRowStride);

    // Based on the log output, the values are clearly wrong
    // Y plane should have: DataLength=307200 (640x480), PixelStride=1, RowStride=640
    // But we're getting: DataLength=1, PixelStride=640, RowStride=307200

    // This means the parameters are being assigned in the wrong order!
    // The actual order seems to be: RowStride, PixelStride, DataLength

    // So let's swap them:
    int32 YDataLength_Actual = YRowStride;      // 307200
    int32 YPixelStride_Actual = YDataLength;    // 1
    int32 YRowStride_Actual = YPixelStride;     // 640

    int32 UDataLength_Actual = URowStride;
    int32 UPixelStride_Actual = UDataLength;
    int32 URowStride_Actual = UPixelStride;

    int32 VDataLength_Actual = VRowStride;
    int32 VPixelStride_Actual = VDataLength;
    int32 VRowStride_Actual = VPixelStride;

    UE_LOG(LogTemp, Log, TEXT("CORRECTED Y: DataLength=%d, PixelStride=%d, RowStride=%d"),
        YDataLength_Actual, YPixelStride_Actual, YRowStride_Actual);

    bool bSuccess = ConvertYUV420ToRGB(
        YPlane, UPlane, VPlane,
        OutFrame.Width, OutFrame.Height,
        YRowStride_Actual, YPixelStride_Actual,
        URowStride_Actual, UPixelStride_Actual,
        YDataLength_Actual, UDataLength_Actual, VDataLength_Actual,
        OutFrame.RGBData
    );

    CameraImage->Release();

    if (bSuccess)
    {
        UE_LOG(LogTemp, Log, TEXT("Successfully captured frame: %dx%d (%d bytes)"),
            OutFrame.Width, OutFrame.Height, OutFrame.RGBData.Num());
    }

    return bSuccess;
#else
    return false;
#endif
}

#if PLATFORM_ANDROID
bool FARCoreCameraCaptureImpl::ConvertYUV420ToRGB(
    const uint8* YPlane, const uint8* UPlane, const uint8* VPlane,
    int32 Width, int32 Height,
    int32 YRowStride, int32 YPixelStride,
    int32 UVRowStride, int32 UVPixelStride,
    int32 YDataLength, int32 UDataLength, int32 VDataLength,
    TArray<uint8>& OutRGB)
{
    if (!YPlane || !UPlane || !VPlane)
    {
        return false;
    }

    const int32 TotalPixels = Width * Height;
    OutRGB.SetNumUninitialized(TotalPixels * 3);
    uint8* RGBPtr = OutRGB.GetData();

    for (int32 Y = 0; Y < Height; ++Y)
    {
        for (int32 X = 0; X < Width; ++X)
        {
            const int32 YIndex = Y * YRowStride + X * YPixelStride;
            if (YIndex >= YDataLength)
            {
                UE_LOG(LogTemp, Error, TEXT("Y index out of bounds: %d >= %d"), YIndex, YDataLength);
                return false;
            }
            const int32 YValue = YPlane[YIndex];

            const int32 UVX = X / 2;
            const int32 UVY = Y / 2;
            const int32 UVIndex = UVY * UVRowStride + UVX * UVPixelStride;

            if (UVIndex >= UDataLength || UVIndex >= VDataLength)
            {
                UE_LOG(LogTemp, Error, TEXT("UV index out of bounds: %d >= U:%d or V:%d"),
                    UVIndex, UDataLength, VDataLength);
                return false;
            }

            const int32 UValue = UPlane[UVIndex] - 128;
            const int32 VValue = VPlane[UVIndex] - 128;

            const int32 R = YValue + ((91881 * VValue) >> 16);
            const int32 G = YValue - ((22553 * UValue + 46801 * VValue) >> 16);
            const int32 B = YValue + ((116129 * UValue) >> 16);

            const int32 PixelIndex = (Y * Width + X) * 3;
            RGBPtr[PixelIndex + 0] = ClampToByte(R);
            RGBPtr[PixelIndex + 1] = ClampToByte(G);
            RGBPtr[PixelIndex + 2] = ClampToByte(B);
        }
    }

    return true;
}
#endif

bool UARCoreCameraCaptureBPLibrary::InitializeARCoreCapture()
{
    if (!CaptureImpl.IsValid())
    {
        CaptureImpl = MakeShared<FARCoreCameraCaptureImpl>();
    }
    return CaptureImpl->Initialize();
}

bool UARCoreCameraCaptureBPLibrary::CaptureARCoreFrame(FARCoreCameraFrame& OutFrame)
{
    if (!CaptureImpl.IsValid() || !CaptureImpl->IsInitialized())
    {
        return false;
    }
    return CaptureImpl->CaptureFrame(OutFrame);
}

void UARCoreCameraCaptureBPLibrary::ShutdownARCoreCapture()
{
    if (CaptureImpl.IsValid())
    {
        CaptureImpl->Shutdown();
        CaptureImpl.Reset();
    }
}

bool UARCoreCameraCaptureBPLibrary::IsARCoreCaptureInitialized()
{
    return CaptureImpl.IsValid() && CaptureImpl->IsInitialized();
}

void UARCoreCameraCaptureBPLibrary::GetExpectedFrameDimensions(int32& OutWidth, int32& OutHeight)
{
    OutWidth = 640;
    OutHeight = 480;

#if PLATFORM_ANDROID
    FGoogleARCoreDevice* ARCoreDevice = FGoogleARCoreDevice::GetInstance();
    if (ARCoreDevice)
    {
        FGoogleARCoreCameraConfig CurrentConfig;
        if (ARCoreDevice->GetARCameraConfig(CurrentConfig))
        {
            OutWidth = CurrentConfig.CameraImageResolution.X;
            OutHeight = CurrentConfig.CameraImageResolution.Y;
        }
    }
#endif
}
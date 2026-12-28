#include "WorldMemoSettings.h"

UWorldMemoSettings::UWorldMemoSettings()
    : QuickKey(EKeys::F8), ListKey(EKeys::F7), MarkerKey(EKeys::F6), InspectKey(EKeys::F5)
{
    Categories = { TEXT("General"), TEXT("Bug"), TEXT("Terrain"), TEXT("Architecture"),
        TEXT("Vegetation"), TEXT("Collision"), TEXT("Lighting"), TEXT("Material"),
        TEXT("Animation"), TEXT("NPC-AI"), TEXT("UI"), TEXT("Sound"), TEXT("Performance"),
        TEXT("Suggestion"), TEXT("Other") };
}

bool UWorldMemoSettings::Active() const
{
    return bEnabled && (!UE_BUILD_SHIPPING || bShippingNotes) && !IsRunningDedicatedServer();
}

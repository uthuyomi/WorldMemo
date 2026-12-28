#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"
#include "WorldMemoTypes.h"

class SWidget;

/** Editor-only integration. Release embedded panels before unloading the module. */
class WORLDMEMOEDITOR_API IWorldMemoEditorModule : public IModuleInterface
{
public:
    virtual TSharedRef<SWidget> CreateNotebook(TFunction<void()> OnClose) = 0;
    virtual bool FocusMemo(const FWorldMemo& Note) = 0;
    virtual void ReleaseRegion() = 0;
};

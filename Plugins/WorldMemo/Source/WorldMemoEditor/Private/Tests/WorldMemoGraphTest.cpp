#if WITH_DEV_AUTOMATION_TESTS
#include "WorldMemoSettings.h"
#include "WorldMemoStore.h"
#include "WorldMemoSubsystem.h"
#include "Engine/Blueprint.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_CallFunction.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/StructOnScope.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldMemoBlueprintExecution, "WorldMemo.API.CompiledBlueprint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWorldMemoBlueprintExecution::RunTest(const FString&)
{
    // Create a disposable event graph with a real target pin and an observable side effect.
    if (!GEngine) return false;
    const FString Run = FWorldMemoStore::NewId();
    const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Automation/Blueprint")/Run);
    auto* Settings = GetMutableDefault<UWorldMemoSettings>();
    TGuardValue<FString> Storage(Settings->StorageRoot.Path,Root);
    TGuardValue<FString> Project(Settings->ProjectKey,TEXT("GraphTest"));
    FWorldMemo N;
    N.Id = Run; N.Project = TEXT("GraphTest"); N.Revision = 1;
    N.Body = TEXT("Blueprint · グラフから取込");
    N.CreatedUtc = N.UpdatedUtc = FDateTime::UtcNow().ToIso8601();
    FString File = Root / TEXT("fixture.json");
    const FString Json = TEXT("{\"schemaVersion\":1,\"notes\":[") + FWorldMemoStore::Encode(N) + TEXT("]}");
    if (!FFileHelper::SaveStringToFile(Json, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
    UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(UObject::StaticClass(),GetTransientPackage(),
        FName(*(TEXT("BP_Memo_")+Run)),BPTYPE_Normal);
    if (!TestNotNull(TEXT("Blueprint"),BP)) return false;
    UEdGraph* Graph = FBlueprintEditorUtils::FindEventGraph(BP);
    if (!TestNotNull(TEXT("Event graph"),Graph)) return false;
    FGraphNodeCreator<UK2Node_CustomEvent> NewEvent(*Graph);
    auto* Event = NewEvent.CreateNode();
    Event->CustomFunctionName = TEXT("ImportObservation");
    NewEvent.Finalize();
    FEdGraphPinType Type;
    Type.PinCategory = UEdGraphSchema_K2::PC_Object;
    Type.PinSubCategoryObject = UWorldMemoSubsystem::StaticClass();
    auto* Source = Event->CreateUserDefinedPin(TEXT("Notebook"), Type, EGPD_Output);
    FGraphNodeCreator<UK2Node_CallFunction> NewCall(*Graph);
    auto* Call = NewCall.CreateNode();
    Call->SetFromFunction(UWorldMemoSubsystem::StaticClass()->FindFunctionByName(
        GET_FUNCTION_NAME_CHECKED(UWorldMemoSubsystem, ImportMemos)));
    Call->NodePosX = 350;
    NewCall.Finalize();
    const auto* K2 = GetDefault<UEdGraphSchema_K2>();
    if (!Source || !K2->TryCreateConnection(Source,Call->FindPin(UEdGraphSchema_K2::PN_Self))
        || !K2->TryCreateConnection(Event->FindPin(UEdGraphSchema_K2::PN_Then), Call->FindPin(UEdGraphSchema_K2::PN_Execute)))
        { AddError(TEXT("Cannot connect Import Memos")); return false; }
    auto* Input = Call->FindPin(TEXT("JsonFile"));
    if (!Input) return false;
    K2->TrySetDefaultValue(*Input,File);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP,EBlueprintCompileOptions::SkipGarbageCollection);
    if (!TestTrue(TEXT("Compiled"),BP->GeneratedClass && BP->Status != BS_Error)) return false;
    auto* Receiver = NewObject<UObject>(GetTransientPackage(), BP->GeneratedClass);
    auto* Fn = Receiver->FindFunction(TEXT("ImportObservation"));
    if (!Fn) return false;
    FStructOnScope Args(Fn);
    auto* Target = FindFProperty<FObjectPropertyBase>(Fn, TEXT("Notebook"));
    if (!Target) return false;
    auto* Player = NewObject<ULocalPlayer>(GEngine);
    auto* Notebook = NewObject<UWorldMemoSubsystem>(Player);
    Target->SetObjectPropertyValue_InContainer(Args.GetStructMemory(),Notebook);
    Receiver->ProcessEvent(Fn,Args.GetStructMemory());
    FWorldMemo Read;
    TestTrue(TEXT("Compiled graph imported note"),Notebook->ReadMemo(N.Id,Read));
    TestEqual(TEXT("Graph preserved Unicode"),Read.Body,N.Body);
    return true;
}
#endif

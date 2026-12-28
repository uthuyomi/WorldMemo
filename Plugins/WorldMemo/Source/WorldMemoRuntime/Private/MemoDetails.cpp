#include "SMemoPanel.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SMemoPanel::ShowDetails()
{
    if (!Expanded || Current.Id.IsEmpty()) return;
    const auto& N = Current;
    auto List = SNew(SVerticalBox);
    auto Header = [&](const FString& Word)
    {
        List->AddSlot().AutoHeight().Padding(0,12,12,4)
            [ SNew(SBorder).BorderImage(&Round).BorderBackgroundColor(Mid).Padding(12,6)
                [Text(Word,11,Accent,true)] ];
    };
    auto Value = [&](const FString& Key, const FString& Data)
    {
        List->AddSlot().AutoHeight().Padding(12,4,24,4)
            [ SNew(SHorizontalBox)
              + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)
              [ SNew(SBox).WidthOverride(180)[Text(Key,10,Muted,true)] ]
              + SHorizontalBox::Slot().FillWidth(1)
              [ SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Primary)
                .WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping).AutoWrapText(true)
                .Text(FText::FromString(Data.IsEmpty()?FString(TEXT("—")):Data)) ] ];
    };
    auto Position = [](const FVector& P)
    {
        return FString::Printf(TEXT("X=%.3f   Y=%.3f   Z=%.3f   cm"),P.X,P.Y,P.Z);
    };
    auto Rotation = [](const FRotator& R)
    {
        return FString::Printf(TEXT("Pitch %.3f°   Yaw %.3f°   Roll %.3f°"),R.Pitch,R.Yaw,R.Roll);
    };
    Header(L(TEXT("Location and view"),TEXT("記録地点と視点")));
    Value(L(TEXT("Map"),TEXT("マップ")),N.Map);
    if (N.IsPreviewRecord()) Value(L(TEXT("Preview of"),TEXT("再現元のメモ")),N.Metadata.FindRef(TEXT("worldmemo.previewOf")));
    if (N.bHasCamera)
    {
        Value(L(TEXT("Camera"),TEXT("カメラ位置")),Position(N.Camera));
        Value(L(TEXT("View rotation"),TEXT("カメラ回転")),Rotation(N.CameraRotation));
        Value(L(TEXT("Field of view"),TEXT("視野角")),N.Fov>0.?FString::Printf(TEXT("%.2f°"),N.Fov):FString());
    }
    if (N.bHasPlayer)
    {
        Value(L(TEXT("Player"),TEXT("プレイヤー位置")),Position(N.Player));
        Value(L(TEXT("Player rotation"),TEXT("プレイヤー回転")),Rotation(N.PlayerRotation));
    }
    Header(L(TEXT("Centre trace"),TEXT("画面中央の判定")));
    Value(L(TEXT("Hit position"),TEXT("注視点")),N.bHasHit ? Position(N.Hit) : L(TEXT("No recorded hit"),TEXT("命中記録なし")));
    Value(TEXT("Actor"),N.Actor);
    Value(L(TEXT("Component"),TEXT("コンポーネント")),N.Component);
    Value(L(TEXT("Asset"),TEXT("アセット")),N.Asset);
    Value(L(TEXT("Level"),TEXT("レベル")),N.Level);
    Header(L(TEXT("Record and build"),TEXT("メモとビルド")));
    Value(L(TEXT("Note ID"),TEXT("メモ ID")),N.Id);
    Value(L(TEXT("Revision"),TEXT("版番号")),FString::FromInt(N.Revision));
    Value(L(TEXT("Created · UTC"),TEXT("作成 · UTC")),N.CreatedUtc);
    Value(L(TEXT("Updated · UTC"),TEXT("更新 · UTC")),N.UpdatedUtc);
    Value(L(TEXT("Project"),TEXT("プロジェクト")),N.Project);
    Value(L(TEXT("Build"),TEXT("ビルド")),N.Build);
    Value(L(TEXT("Project version"),TEXT("プロジェクトの版")),N.ProjectVersion);
    Value(L(TEXT("Engine version"),TEXT("エンジンの版")),N.EngineVersion);
    if (!N.IssueUrl.IsEmpty()) Value(TEXT("GitHub Issue"),N.IssueUrl);
    if (!N.Images.IsEmpty()) Value(L(TEXT("Images"),TEXT("画像")),FString::Join(N.Images,TEXT("\n")));
    TArray<FString> Keys;
    N.Metadata.GetKeys(Keys);
    Keys.Remove(TEXT("worldmemo.previewOf"));
    if (!Keys.IsEmpty())
    {
        Header(L(TEXT("Metadata"),TEXT("追加情報")));
        Keys.Sort();
        for (const auto& K : Keys) Value(K,N.Metadata.FindRef(K));
    }

    auto Top = SNew(SHorizontalBox);
    Top->AddSlot().FillWidth(1).VAlign(VAlign_Center)
        [Text(L(TEXT("Record details"),TEXT("記録情報")),17,Accent,true)];
    TSharedPtr<STextBlock> StatusText;
    Top->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)
        [SAssignNew(StatusText,STextBlock).Font(Font(10,true)).ColorAndOpacity(Accent)];
    auto Copy = [&](const FString& Caption, FString Content)
    {
        Top->AddSlot().AutoWidth().Padding(0,0,8,0)[Button(Caption,[this,Content=MoveTemp(Content),StatusText]()
        {
            FPlatformApplicationMisc::ClipboardCopy(*Content);
            StatusText->SetText(FText::FromString(L(TEXT("Copied"),TEXT("コピーしました"))));
        })];
    };
    Copy(L(TEXT("Copy ID"),TEXT("ID をコピー")),N.Id);
    if (N.HasInspectionOrigin())
    {
        const auto P=N.InspectionOrigin();
        Copy(L(TEXT("Copy XYZ"),TEXT("座標をコピー")),FString::Printf(TEXT("(X=%.6f,Y=%.6f,Z=%.6f)"),P.X,P.Y,P.Z));
    }
    Top->AddSlot().AutoWidth()[Button(L(TEXT("Back   Esc"),TEXT("戻る   Esc")),[this](){CloseExpanded();},true)];
    if (Sheet) Sheet->SetEnabled(false);
    bPresented=false;
    Expanded->SetContent(SNew(SBorder).BorderImage(&Frame).BorderBackgroundColor(Surface)
        .HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(12)
        .OnMouseButtonDown_Lambda([this](const FGeometry&,const FPointerEvent&)
            {return FReply::Handled().SetUserFocus(AsShared());})
        [ SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
          [ SNew(SDPIScaler).DPIScale(Actions.bEditor ? 1.f : 1.32f)
            [ SNew(SBox).WidthOverride(930).HeightOverride(732)
              [ SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0,0,12,2)[Top]
                + SVerticalBox::Slot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[List]] ] ] ] ]);
    Expanded->SetVisibility(EVisibility::Visible);
    FSlateApplication::Get().SetKeyboardFocus(AsShared());
}

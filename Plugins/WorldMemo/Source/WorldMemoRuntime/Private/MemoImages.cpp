#include "SMemoPanel.h"
#include "WorldMemoStore.h"
#include "MemoTasks.h"
#include "Engine/Texture2D.h"
#include "IImageWrapperModule.h"
#include "IImageWrapper.h"
#include "ImageCore.h"
#include "Misc/FileHelper.h"
#include "Modules/ModuleManager.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Layout/SBorder.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Text/STextBlock.h"
#include "UObject/StrongObjectPtr.h"

namespace WorldMemoImages
{
struct FThumbnail
{
    FIntPoint Size = FIntPoint::ZeroValue;
    TArray64<uint8> Bgra;
};

class SThumbnail : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SThumbnail) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&, const FString& Path, const TSharedPtr<int32>& Pending, int32 MaxEdge)
    {
        ChildSlot[SNew(STextBlock).Text(FText::FromString(TEXT("…")))];
        if (!FWorldMemoStore::ValidImage(Path)) return;
        auto* Codec = FModuleManager::Get().LoadModulePtr<IImageWrapperModule>(TEXT("ImageWrapper"));
        if (!Codec) return;
        ++*Pending;
        auto Image = MakeShared<FThumbnail>();
        MemoTasks::Run([Image,File=FWorldMemoStore::DefaultRoot()/Path,Codec,MaxEdge]()
        {
            const int64 Length = IFileManager::Get().FileSize(*File);
            TArray64<uint8> Bytes;
            if (Length < 16 || Length > 32*1024*1024 || !FFileHelper::LoadFileToArray(Bytes,*File)) return;
            const auto Format = Codec->DetectImageFormat(Bytes.GetData(),Bytes.Num());
            if (Format != EImageFormat::PNG && Format != EImageFormat::JPEG) return;
            auto Decoder = Codec->CreateImageWrapper(Format);
            if (!Decoder || !Decoder->SetCompressed(Bytes.GetData(),Bytes.Num())) return;
            const int64 X = Decoder->GetWidth(), Y = Decoder->GetHeight();
            if (X < 1 || Y < 1 || X > 16384 || Y > 16384 || X*Y > 35840000) return;
            FImage Raw;
            if (!Codec->DecompressImage(Bytes.GetData(),Bytes.Num(),Raw) || Raw.SizeX != X || Raw.SizeY != Y || Raw.NumSlices != 1) return;
            const double Factor = FMath::Min(1., double(MaxEdge)/FMath::Max(X,Y));
            Image->Size = { FMath::Max(1,int32(FMath::RoundToInt(X*Factor))), FMath::Max(1,int32(FMath::RoundToInt(Y*Factor))) };
            FImage Small(Image->Size.X, Image->Size.Y, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
            FImageCore::ResizeImage(Raw,Small);
            Image->Bgra = MoveTemp(Small.RawData);
        },[Image,Pending,Weak=SharedThis(this).ToWeakPtr()]()
        {
            --*Pending;
            const auto Self = Weak.Pin();
            if (!Self) return;
            if (Image->Bgra.IsEmpty())
            {
                Self->ChildSlot[SNew(STextBlock).Text(FText::FromString(WorldMemoWidgets::Japanese()
                    ? TEXT("画像なし") : TEXT("Image unavailable")))];
                return;
            }
            auto* T = UTexture2D::CreateTransient(Image->Size.X,Image->Size.Y,PF_B8G8R8A8,NAME_None,Image->Bgra);
            if (!T) return;
            Self->Texture.Reset(T);
            T->UpdateResource();
            Self->Brush.SetResourceObject(T);
            Self->Brush.ImageSize = FVector2f(Image->Size);
            Self->Brush.DrawAs = ESlateBrushDrawType::Image;
            Self->ChildSlot[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SImage).Image(&Self->Brush)]];
        });
    }
private:
    TStrongObjectPtr<UTexture2D> Texture;
    FSlateBrush Brush;
};
}

void SMemoPanel::CloseExpanded()
{
    if (!Expanded || Expanded->GetVisibility()==EVisibility::Collapsed) return;
    Expanded->SetVisibility(EVisibility::Collapsed);
    Expanded->SetContent(SNullWidget::NullWidget);
    if (Sheet) Sheet->SetEnabled(true);
    Images();
    Focus();
}

void SMemoPanel::ShowExpanded()
{
    if (!Expanded || Current.Images.IsEmpty()) return;
    const int32 Total=Current.Images.Num();
    ImageIndex = FMath::Clamp(ImageIndex,0,Total-1);
    if (bComparing && Total>1 && !ImageIndex) ImageIndex=Total-1;
    PendingImages = MakeShared<int32>(0);
    bPresented = false;
    if (Sheet) Sheet->SetEnabled(false);
    auto Bar=SNew(SHorizontalBox);
    Bar->AddSlot().FillWidth(1).VAlign(VAlign_Center)
        [Text(FString::Printf(TEXT("%s    %d / %d"),*L(TEXT("Capture"),TEXT("撮影画像")),ImageIndex+1,Total),14,Primary,true)];
    auto Control=[&](const FString& Label, TFunction<void()> Action)
    {
        Bar->AddSlot().AutoWidth().Padding(7,0,0,0)[Button(Label,MoveTemp(Action))];
    };
    if(Total>1)
    {
        Control(TEXT("<"),[this,Total]()
        {
            const int32 First = bComparing ? 1 : 0;
            ImageIndex = ImageIndex<=First ? Total-1 : ImageIndex-1;
            ShowExpanded();
        });
        Control(TEXT(">"),[this,Total]()
        {
            ImageIndex = ImageIndex+1>=Total ? (bComparing ? 1 : 0) : ImageIndex+1;
            ShowExpanded();
        });
        Control(bComparing ? L(TEXT("Single"),TEXT("単体")) : L(TEXT("Compare"),TEXT("比較")),
            [this](){bComparing=!bComparing; ShowExpanded();});
    }
    Control(L(TEXT("Back   Esc"),TEXT("戻る   Esc")),[this](){CloseExpanded();});
    auto Shots=SNew(SHorizontalBox);
    auto View=[&](int32 Index)
    {
        Shots->AddSlot().FillWidth(1).Padding(6,0)
        [SNew(SVerticalBox)
            + SVerticalBox::Slot().FillHeight(1)
            [ SNew(WorldMemoImages::SThumbnail, Current.Images[Index], PendingImages, 2048) ]
            + SVerticalBox::Slot().AutoHeight().Padding(0,7,0,0).HAlign(HAlign_Center)
            [Text(FString::Printf(TEXT("%s   %d"), *L(TEXT("Image"),TEXT("画像")),Index+1),11,Muted,true)] ];
    };
    if (bComparing && Total>1) View(0);
    View(ImageIndex);
    Expanded->SetContent(
        SNew(SBorder).BorderImage(&Frame).BorderBackgroundColor(Surface).Padding(24)
        .OnMouseButtonDown_Lambda([this](const FGeometry&,const FPointerEvent&)
            {return FReply::Handled().SetUserFocus(AsShared());})
        [SNew(SVerticalBox)
          + SVerticalBox::Slot().AutoHeight().Padding(6,0,6,12)[Bar]
          + SVerticalBox::Slot().FillHeight(1)[Shots] ]);
    Expanded->SetVisibility(EVisibility::Visible);
    FSlateApplication::Get().SetKeyboardFocus(AsShared());
}

void SMemoPanel::Images()
{
    if (!Preview) return;
    PendingImages = MakeShared<int32>(0);
    bPresented = false;
    auto Content = SNew(SVerticalBox);
    auto Bar = SNew(SHorizontalBox);
    const int32 Num = Current.Images.Num();
    ImageIndex = FMath::Clamp(ImageIndex,0,FMath::Max(0,Num-1));
    Bar->AddSlot().FillWidth(1).VAlign(VAlign_Center)
        [Text(FString::Printf(TEXT("%s   %d / %d"), *L(TEXT("Captures"),TEXT("画像")), Num ? ImageIndex+1 : 0,Num),10,Muted,true)];
    auto Add = [&](const FString& Word,TFunction<void()> Fn)
        { Bar->AddSlot().AutoWidth().Padding(4,0,0,0)[Button(Word,MoveTemp(Fn))]; };
    if (Num > 1)
    {
        Add(TEXT("<"),[this,Num](){ ImageIndex = (ImageIndex+Num-1)%Num; if (bComparing && ImageIndex==0) ImageIndex=Num-1; Images(); });
        Add(TEXT(">"),[this,Num](){ ImageIndex = (ImageIndex+1)%Num; if (bComparing && ImageIndex==0) ImageIndex=1; Images(); });
        Add(bComparing ? L(TEXT("Single"),TEXT("単体")) : L(TEXT("Compare"),TEXT("比較")), [this]()
            { bComparing = !bComparing; if (bComparing && ImageIndex==0) ImageIndex = Current.Images.Num()-1; Images(); });
    }
    if (Num) Add(L(TEXT("Expand"),TEXT("拡大")), [this](){ ShowExpanded(); });
    if (!Filter.bTrash && Actions.Attach && Num < 16) Add(L(TEXT("+ Capture"),TEXT("追加撮影")), [this](){Attach();});
    if (!Filter.bTrash && Num > 0)
        Add(L(TEXT("Detach"),TEXT("添付解除")), [this](){ Current.Images.RemoveAt(ImageIndex); Change(); Images(); });
    Content->AddSlot().AutoHeight()[Bar];
    if (Num)
    {
        auto Shots = SNew(SHorizontalBox);
        if (bComparing && Num>1)
            Shots->AddSlot().FillWidth(1).Padding(0,0,5,0)
                [SNew(WorldMemoImages::SThumbnail, Current.Images[0], PendingImages, 768)];
        Shots->AddSlot().FillWidth(1)[SNew(WorldMemoImages::SThumbnail, Current.Images[ImageIndex], PendingImages, 768)];
        Content->AddSlot().AutoHeight().Padding(0,7)[SNew(SBox).HeightOverride(186)[Shots]];
    }
    Preview->SetContent(Content);
}

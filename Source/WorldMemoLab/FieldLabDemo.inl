// 12 captured frames per second of the real Slate viewport. No desktop or audio capture.
bool FRun::Demo()
{
    constexpr int32 Rate=12;
    int32 F=MovieFrame;
    if (F==0)
    {
        Movie.Reset(IFileManager::Get().CreateFileWriter(*(Dir/TEXT("viewport.bgra")),FILEWRITE_NoReplaceExisting));
        if (!Movie) {Mark(TEXT("movie file"),false);return Finish();}
        GameFocus();
        Start=PC->GetPawn()->GetActorLocation();
    }
    if ((F==Rate*5 || F==Rate*15 || F==Rate*23 || F==Rate*27 || F==Rate*40) && !Memo->IsNotebookReady())
        return true;
    const FString One = TEXT("Review the gap below the brass sphere.");
    const FString Two = TEXT("柱の足元に段差あり  /  Check collision");
    if (F < Rate*4)
    {
        double T = double(F)/(Rate*4-1);
        T = T*T*(3.-2.*T);
        PC->SetControlRotation(FRotator(0,20*(1.-T),0));
        PC->GetPawn()->SetActorLocation(Start+FVector(T*185,0,0));
    }
    if (F==Rate*4) Key(EKeys::F8);
    if (F>=Rate*5 && F<Rate*5+One.Len()) Type(One.Mid(F-Rate*5,1));
    if (F==Rate*9) Key(EKeys::Enter,true);
    if (F==Rate*10 && Memo->IsNotebookOpen()) return true;
    if (F==Rate*10)
    {
        FWorldMemoQuery Q; TArray<FWorldMemo> Rows;int32 N=0;
        if (!Memo->SearchMemos(Q,Rows,N) || N!=1) {Mark(TEXT("demo save"),false);return Finish();}
        Focus=Rows[0];FirstId=Focus.Id;
        Focus.Category=TEXT("Architecture");Focus.Severity=2;Focus.Tags={TEXT("courtyard")};
        Memo->SaveMemo(Focus);
    }
    const FRotator Footing = (FVector(80.,790.,26.)-(Start+FVector(445.,95.,0))).Rotation();
    if (F>=Rate*10 && F<Rate*14)
    {
        double T = double(F-Rate*10)/(Rate*4-1);
        T=T*T*(3.-2.*T);
        PC->SetControlRotation(FRotator(Footing.Pitch*T,Footing.Yaw*T,0));
        PC->GetPawn()->SetActorLocation(Start+FVector(185+260*T,95*T,0));
    }
    if (F==Rate*14) {GameFocus();Key(EKeys::F8);}
    if (F>=Rate*15 && F<Rate*15+Two.Len()) Type(Two.Mid(F-Rate*15,1));
    if (F==Rate*19) Key(EKeys::Enter,true);
    if (F==Rate*20 && Memo->IsNotebookOpen()) return true;
    if (F==Rate*20) {GameFocus();Key(EKeys::F7);}
    const FString SearchWord = TEXT("sphere");
    if (F>=Rate*23 && F<Rate*23+SearchWord.Len()) Type(SearchWord.Mid(F-Rate*23,1));
    if (F==Rate*24) Key(EKeys::Enter);
    if (F==Rate*28) Memo->CloseNotebook();
    if (F==Rate*29) {Memo->NavigateToMemo(FirstId);Memo->SetMarkersVisible(true);}
    if (F>=Rate*29 && F<Rate*32)
    {
        double T = double(F-Rate*29)/(Rate*3-1);
        T=T*T*(3.-2.*T);
        PC->SetControlRotation(FRotator(FMath::Lerp(Footing.Pitch,-5.,T),FMath::Lerp(Footing.Yaw,-4.,T),0));
    }
    if (F==Rate*33) {Memo->ClearNavigation();Memo->SetMarkersVisible(false);Memo->Revisit(FirstId,true);}
    if (F==Rate*36) Memo->EndCameraPreview();
    if (F==Rate*37) Memo->OpenNotebook();
    if (F==Rate*41)
    {
        Mark(TEXT("demo"),Movie->Tell()==int64(1280)*720*4*F);
        return Finish();
    }
    TArray<FColor> Data;
    FIntVector Size(0);
    if (!Pixels(Data,Size) || Size.X!=1280 || Size.Y!=720)
    {
        Report+=Size.ToString();Mark(TEXT("resolution"),false);return Finish();
    }
    Movie->Serialize(Data.GetData(),Data.Num()*4);
    ++MovieFrame;
    Next = FPlatformTime::Seconds() + 1./Rate;
    return true;
}

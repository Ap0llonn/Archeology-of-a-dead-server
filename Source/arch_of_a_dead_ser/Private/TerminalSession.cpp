#include "TerminalSession.h"

#include "TerminalBroadcastSubsystem.h"

void UTerminalSession::Connect(FName InHost)
{
	Host = InHost;
	if (Host.IsNone())
	{
		StopListening();
		return;
	}
	if (UTerminalBroadcastSubsystem* Broadcasts = UTerminalBroadcastSubsystem::Get(this))
	{
		ListenTo(Broadcasts);
	}
}

void UTerminalSession::ListenTo(UTerminalBroadcastSubsystem* Broadcasts)
{
	if (ListenedBroadcasts.Get() == Broadcasts)
	{
		return;
	}
	StopListening();
	if (Broadcasts)
	{
		ListenedBroadcasts = Broadcasts;
		BroadcastHandle = Broadcasts->OnBroadcastNative.AddUObject(this, &UTerminalSession::HandleBroadcast);
	}
}

void UTerminalSession::StopListening()
{
	if (UTerminalBroadcastSubsystem* Broadcasts = ListenedBroadcasts.Get())
	{
		Broadcasts->OnBroadcastNative.Remove(BroadcastHandle);
	}
	ListenedBroadcasts.Reset();
	BroadcastHandle.Reset();
}

void UTerminalSession::BeginDestroy()
{
	StopListening();
	Super::BeginDestroy();
}

FString UTerminalSession::GetOutputText() const
{
	return FString::Join(Lines, TEXT("\n"));
}

void UTerminalSession::SetPendingInput(const FString& Text)
{
	if (PendingInput != Text)
	{
		PendingInput = Text;
		NotifyChanged();
	}
}

FString UTerminalSession::SubmitInput()
{
	FString Submitted = MoveTemp(PendingInput);
	PendingInput.Reset();
	AddLines(GetPrompt() + Submitted);
	NotifyChanged();
	return Submitted;
}

void UTerminalSession::AppendOutput(const FString& Text)
{
	AddLines(Text);
	NotifyChanged();
}

void UTerminalSession::ShowBroadcast(const FTerminalBroadcast& Broadcast)
{
	AddLines(FString());
	AddLines(FString::Printf(TEXT("Broadcast message from %s@%s:"), *Broadcast.Sender, *Broadcast.Host.ToString()));
	AddLines(Broadcast.Message);
	AddLines(FString());
	NotifyChanged();
}

void UTerminalSession::Clear()
{
	Lines.Reset();
	NotifyChanged();
}

void UTerminalSession::AddLines(const FString& Text)
{
	TArray<FString> Split;
	Text.ParseIntoArray(Split, TEXT("\n"), /*bCullEmpty*/ false);
	if (Split.IsEmpty())
	{
		Split.Add(FString());
	}
	Lines.Append(MoveTemp(Split));
	const int32 Excess = Lines.Num() - FMath::Max(MaxLines, 1);
	if (Excess > 0)
	{
		Lines.RemoveAt(0, Excess);
	}
}

void UTerminalSession::NotifyChanged()
{
	OnChangedNative.Broadcast();
	OnChanged.Broadcast();
}

void UTerminalSession::HandleBroadcast(const FTerminalBroadcast& Broadcast)
{
	if (!Host.IsNone() && Broadcast.Host == Host)
	{
		ShowBroadcast(Broadcast);
	}
}

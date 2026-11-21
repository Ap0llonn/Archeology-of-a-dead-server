#include "WikiAppWidgetBase.h"

#include "WikiApplication.h"

UWikiAppWidgetBase::UWikiAppWidgetBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UWikiAppWidgetBase::HandleWikiLink_Implementation(FName PageId)
{
	if (UWikiApplication* Wiki = Cast<UWikiApplication>(Application))
	{
		Wiki->OpenPage(PageId);
	}
}

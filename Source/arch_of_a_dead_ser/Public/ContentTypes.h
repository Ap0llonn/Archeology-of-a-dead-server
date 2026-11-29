#pragma once

#include "CoreMinimal.h"

/** Content type names used as the first half of a read-state key ("Type/Id"). */
namespace ContentTypes
{
	inline const FName Mail = TEXT("Mail");
	inline const FName Wiki = TEXT("Wiki");
	/** An app opened on a computer; the Id is its AppId. */
	inline const FName App = TEXT("App");
	/** A terminal command; the Id is its CommandId. Read means discovered. */
	inline const FName Command = TEXT("Command");
	/** A terminal command; the Id is its CommandId. Marks that the command has been run at least once, which clears its NEW badge in the notebook. */
	inline const FName TerminalUsed = TEXT("TerminalUsed");
}

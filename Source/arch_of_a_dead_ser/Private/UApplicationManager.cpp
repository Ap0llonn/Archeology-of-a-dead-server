// Fill out your copyright notice in the Description page of Project Settings.


#include "UApplicationManager.h"

UApplicationBase* UApplicationManager::FindApp(FName AppId) const
{
	for (UApplicationBase* App : Applications)
	{
		if (App && App->ApplicationId == AppId)
		{
			return App;
		}
	}
	return nullptr;
}

void UApplicationManager::RegisterApplication(UApplicationBase* Application)
{
	if (Application && !Applications.Contains(Application))
	{
		Applications.Add(Application);
	}
}

void UApplicationManager::Launch(FName AppId)
{
	UApplicationBase* App = FindApp(AppId);
	if (App && !App->bIsRunning)
	{
		App->Launch();
	}
}

void UApplicationManager::Close(FName AppId)
{
	UApplicationBase* App = FindApp(AppId);
	if (App && App->bIsRunning)
	{
		App->Terminate();
	}
}

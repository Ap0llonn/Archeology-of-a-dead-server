// Fill out your copyright notice in the Description page of Project Settings.


#include "OperatingSystemComponent.h"
#include "UApplicationManager.h"
#include "UTestApp.h"

// Sets default values for this component's properties
UOperatingSystemComponent::UOperatingSystemComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;

	// ...
}


// Called when the game starts
void UOperatingSystemComponent::BeginPlay()
{
	Super::BeginPlay();
	
	UTestApp* app = NewObject<UTestApp>(this);
	
	UApplicationManager* AppManager = NewObject<UApplicationManager>(this);

	AppManager->RegisterApplication(app);

	AppManager->Launch(app->ApplicationId);
	
	
}


// Called every frame
void UOperatingSystemComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}


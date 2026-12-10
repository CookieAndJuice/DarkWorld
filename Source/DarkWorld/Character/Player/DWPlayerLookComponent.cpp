// Fill out your copyright notice in the Description page of Project Settings.


#include "DWPlayerLookComponent.h"

#include "DWPlayerLockOnComponent.h"
#include "EnhancedInputComponent.h"
#include "Character/Base/DWCharacterBase.h"


// Sets default values for this component's properties
UDWPlayerLookComponent::UDWPlayerLookComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	
	ConstructorHelpers::FObjectFinder<UInputAction> LookActionRef(TEXT("/Script/EnhancedInput.InputAction'/Game/Dark_World/Input/IA_DWLook.IA_DWLook'"));
	
	if (LookActionRef.Succeeded())
	{
		LookAction = LookActionRef.Object;
	}
}

void UDWPlayerLookComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UDWPlayerLookComponent::SetInputBinding(class UEnhancedInputComponent* InputComponent)
{
	Super::SetInputBinding(InputComponent);
	
	InputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &UDWPlayerLookComponent::InputLook);
	InputComponent->BindAction(LookAction, ETriggerEvent::Completed, this, &UDWPlayerLookComponent::InputLookCompleted);
}

void UDWPlayerLookComponent::SetLockOnComponent(class UDWPlayerLockOnComponent* InLockOnComponent)
{
	checkf(InLockOnComponent != nullptr, TEXT("LockOnComponent must be assigned before BeginPlay."));
	LockOnComponent = InLockOnComponent;
}

void UDWPlayerLookComponent::InputLook(const FInputActionValue& Value)
{
	// IA_DWLook : X = Yaw 입력(+ 오른쪽), Y = Pitch 입력(+ 위)
	// 장치별 방향 보정(Negate 등)은 IMC에서 처리한다.
	FVector2D LookVector = Value.Get<FVector2D>();
	
	// 락온 관련 상태(락온 중, 정면 복귀 중)에서는 LockOn이 입력을 가져간다.
	if (LockOnComponent->TryConsumeLookInput(LookVector))
	{
		return;
	}
	
	Owner->AddControllerYawInput(LookVector.X);
	Owner->AddControllerPitchInput(LookVector.Y);
}

void UDWPlayerLookComponent::InputLookCompleted()
{
	LockOnComponent->ResetLookInput();
}
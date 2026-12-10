// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Character/Base/DWCharacterBaseComponent.h"
#include "InputActionValue.h"
#include "DWPlayerLookComponent.generated.h"


UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DARKWORLD_API UDWPlayerLookComponent : public UDWCharacterBaseComponent
{
	GENERATED_BODY()

public:
	UDWPlayerLookComponent();

protected:
	virtual void BeginPlay() override;

public:
	virtual void SetInputBinding(class UEnhancedInputComponent* InputComponent) override;
	
	void SetLockOnComponent(class UDWPlayerLockOnComponent* InLockOnComponent);
	
protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> LookAction;
	
protected:
	// 입력 함수
	void InputLook(const FInputActionValue& Value);
	void InputLookCompleted();

private:
	UPROPERTY(Transient)
	TObjectPtr<class UDWPlayerLockOnComponent> LockOnComponent;
};

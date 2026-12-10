// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Character/Base/DWCharacterBaseComponent.h"
#include "DWPlayerLockOnComponent.generated.h"


enum class EDWLockOnState : uint8 { Free, FacingForward, LockedOn };

// 락온 후보 : 화면에 보이는 락온 가능 액터와 그 화면 좌표
struct FDWLockOnCandidate
{
	AActor* Actor = nullptr;
	FVector2D ScreenPos = FVector2D::ZeroVector;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DARKWORLD_API UDWPlayerLockOnComponent : public UDWCharacterBaseComponent
{
	GENERATED_BODY()

public:
	UDWPlayerLockOnComponent();

protected:
	virtual void BeginPlay() override;

public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void SetInputBinding(class UEnhancedInputComponent* InputComponent) override;
	
	void SetLockOnWidgetComponent(class UWidgetComponent* InWidgetComponent);
	bool TryConsumeLookInput(FVector2D InLookVector);
	void ResetLookInput();
	bool GetIsLockOn() const { return LockOnState==EDWLockOnState::LockedOn; }
	
protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> LockOnAction;
	
protected:
	// 입력 함수
	void InputLockOn();
	void HandleLookInput(FVector2D InLookVector);
	
	// TickComponent 호출 함수
	void UpdateLockOn(float DeltaTime);
	void UpdateLockOnRotation(float DeltaTime, FVector AnchorLocation);
	void UpdateLockOnWidgetLocation(FVector AnchorLocation);
	void FaceToForward(float DeltaSeconds);
	
	// 락온 함수
	void StartLockOn(AActor* InTarget);
	void StopLockOn();
	void StartFacingForward();
	void StopFacingForward();
	void ApplyLockOnTarget(AActor* InTarget);
	
	// 헬퍼 함수
	void GatherVisibleCandidates(TArray<FDWLockOnCandidate>& OutCandidates) const;
	AActor* SelectCenterTarget(const TArray<FDWLockOnCandidate>& InCandidates) const;
	AActor* SelectSwitchTarget(const TArray<FDWLockOnCandidate>& InCandidates, float InSwitchDirection) const;
	static bool IsInCameraViewport(APlayerController* PC, const FVector& WorldLocation, FVector2D& OutScreenPos, const FVector2D& ViewportSize);
	bool IsTargetInLockOnDistance() const;
	
private:
	// LockOn 상태
	EDWLockOnState LockOnState = EDWLockOnState::Free;
	
	// 누적 및 유지되는 값
	float LookAccumulatedX = 0.f;
	float LockOnSwitchCooldownRemaining = 0.f;
	FVector DesiredFaceDir = FVector::ZeroVector;
	
	// 타겟 감지 최대 범위
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="LockOn", meta=(AllowPrivateAccess))
	float FindTargetMaxRange;
	
	// 타겟 전환 시 마우스 이동 임계값(누적값)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="LockOn", meta=(AllowPrivateAccess))
	float LockOnSwitchThreshold;

	// 타겟 전환 후 다음 전환까지 쿨타임 (초)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="LockOn", meta=(AllowPrivateAccess))
	float LockOnSwitchCooldown;
	
	// 회전 경계값 (도 단위) : 카메라 기준, 타겟이 이 각도를 벗어나면 카메라가 회전
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="LockOn", meta=(AllowPrivateAccess))
	float LockOnYawBoundary;
	
	// 객체 저장
	UPROPERTY(Transient)
	TObjectPtr<AActor> LockOnTarget;
	UPROPERTY(Transient)
	TObjectPtr<class UWidgetComponent> LockOnWidgetComponent;
};

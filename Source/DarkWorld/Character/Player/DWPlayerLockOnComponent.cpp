// Fill out your copyright notice in the Description page of Project Settings.


#include "DWPlayerLockOnComponent.h"

#include "EnhancedInputComponent.h"
#include "Character/Base/DWCharacterBase.h"
#include "Components/WidgetComponent.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Helper/DWCollisionName.h"
#include "Helper/LogDebugger.h"


// Sets default values for this component's properties
UDWPlayerLockOnComponent::UDWPlayerLockOnComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	ConstructorHelpers::FObjectFinder<UInputAction> LockOnActionRef(TEXT("/Script/EnhancedInput.InputAction'/Game/Dark_World/Input/IA_DWLockOn.IA_DWLockOn'"));
	
	if (LockOnActionRef.Succeeded())
	{
		LockOnAction = LockOnActionRef.Object;
	}
	
	FindTargetMaxRange = 2000.f;
	LockOnSwitchThreshold = 9.f;
	LockOnSwitchCooldown = 0.3f;
	LockOnYawBoundary = 10.f;
}

void UDWPlayerLockOnComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UDWPlayerLockOnComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                             FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (LockOnSwitchCooldownRemaining > 0.f)
	{
		LockOnSwitchCooldownRemaining -= DeltaTime;
	}
	
	if (LockOnState == EDWLockOnState::LockedOn)
	{
		// 타겟에게 플레이어 시야가 고정된다.
		UpdateLockOn(DeltaTime);
	}
	else if (LockOnState == EDWLockOnState::FacingForward)
	{
		FaceToForward(DeltaTime);
	}
}

void UDWPlayerLockOnComponent::SetInputBinding(class UEnhancedInputComponent* InputComponent)
{
	Super::SetInputBinding(InputComponent);
	
	InputComponent->BindAction(LockOnAction, ETriggerEvent::Triggered, this, &UDWPlayerLockOnComponent::InputLockOn);
}

void UDWPlayerLockOnComponent::SetLockOnWidgetComponent(class UWidgetComponent* InWidgetComponent)
{
	checkf(InWidgetComponent != nullptr, TEXT("LockOnWidgetComponent must be assigned before BeginPlay."));
	LockOnWidgetComponent = InWidgetComponent;
}

// LockOn : 입력을 처리(또는 차단)했으면 true
bool UDWPlayerLockOnComponent::TryConsumeLookInput(FVector2D InLookVector)
{
	switch (LockOnState)
	{
	case EDWLockOnState::LockedOn:
		HandleLookInput(InLookVector);   // 타겟 전환 누적
		return true;
	case EDWLockOnState::FacingForward:
		return true;                     // 정면 복귀 중에는 입력 차단
	case EDWLockOnState::Free:
	default:
		return false;                    // Look이 자유 시점 처리
	}
}

void UDWPlayerLockOnComponent::HandleLookInput(FVector2D InLookVector)
{
	// 0. 0에 근접한 입력값 제거
	// 1. 역방향 입력될 시 초기화 & 재누적
	// 2. 정방향 입력값 누적
	// 3. 입력값이 임계값 초과 시 락온 대상 변경
	if (FMath::IsNearlyZero(InLookVector.X)) return;
	
	const bool bIsReversed = LookAccumulatedX * InLookVector.X < 0.f;
	LookAccumulatedX = (bIsReversed ? 0.f : LookAccumulatedX) + InLookVector.X;
	
	// 임계값 미달
	if (FMath::Abs(LookAccumulatedX) <= LockOnSwitchThreshold)
	{
		// UESCREEN_L(FColor::Red, TEXT("LookAccumulatedX: %f"), LookAccumulatedX);
		return;
	}

	// 임계값 초과 -> 누적값을 초기화하기 전에 전환 방향 확정
	// (IA_DWLook의 X는 Yaw 입력 : + 오른쪽, - 왼쪽)
	const float SwitchDirection = FMath::Sign(LookAccumulatedX);
	LookAccumulatedX = 0.f;

	// 타겟 전환 쿨다운 중이면 전환 무시 (빠른 연속 전환 시 카메라가 좌우로 흔들리는 것 방지)
	if (LockOnSwitchCooldownRemaining > 0.f) return;
	LockOnSwitchCooldownRemaining = LockOnSwitchCooldown;
	
	TArray<FDWLockOnCandidate> Candidates;
	GatherVisibleCandidates(Candidates);
	AActor* NewTarget = SelectSwitchTarget(Candidates, SwitchDirection);
	if (NewTarget)
	{
		ApplyLockOnTarget(NewTarget);
	}
}

void UDWPlayerLockOnComponent::ResetLookInput()
{
	LookAccumulatedX = 0.f;
	// UESCREEN_L(FColor::Green, TEXT("LookAccumulatedX : 0!!!!!"));
}

void UDWPlayerLockOnComponent::InputLockOn()
{
	UESCREEN_L(FColor::Cyan, TEXT("LockOn : %s"), LockOnState == EDWLockOnState::LockedOn ? TEXT("true") : TEXT("false"));
	if (LockOnState == EDWLockOnState::Free)
	{
		/*
		 * 1. 플레이어 시야 내에서 가장 중심에 있는 타겟을 찾는다.
		 * 2. 타겟에게 플레이어 시야가 고정된다.
		 * 3. 플레이어 애니메이션도 전용으로 바뀐다.
		 * 4. 적에게 락온 UI 생성
		 */
	
		// 플레이어 시야 내에서 가장 중심에 있는 타겟을 찾는다.
		TArray<FDWLockOnCandidate> Candidates;
		GatherVisibleCandidates(Candidates);
		AActor* Target = SelectCenterTarget(Candidates);
		
		if (Target)
		{
			StartLockOn(Target);
		}
		else
		{
			StartFacingForward();
		}
		
		UESCREEN_L(FColor::White, TEXT("%s"), nullptr == LockOnTarget ? TEXT("No Target") : *LockOnTarget->GetName());
	}
	else if (LockOnState == EDWLockOnState::LockedOn)
	{
		StopLockOn();
	}
}

void UDWPlayerLockOnComponent::UpdateLockOn(float DeltaTime)
{
	if (!IsValid(LockOnTarget) || !IsTargetInLockOnDistance())
	{
		StopLockOn();
		return;
	}
	
	if (USceneComponent* Anchor = IDWLockOnInterface::ResolveLockOnAnchorComponent(LockOnTarget))
	{
		const FVector AnchorLocation = Anchor->GetComponentLocation();
		UpdateLockOnRotation(DeltaTime, AnchorLocation);
		UpdateLockOnWidgetLocation(AnchorLocation);
	}
}

void UDWPlayerLockOnComponent::UpdateLockOnRotation(float DeltaTime, FVector AnchorLocation)
{
	FVector DesiredLookDir = AnchorLocation - Owner->GetActorLocation();
	FRotator DesiredLookRot = DesiredLookDir.Rotation();
	FRotator ControlRot = Owner->GetControlRotation();

	// 허용 범위: 카메라 기준 ±LockOnYawBoundary 도 이내에 있으면 카메라 정지
	float YawDiff = FRotator::NormalizeAxis(DesiredLookRot.Yaw - ControlRot.Yaw);
	if (FMath::Abs(YawDiff) <= LockOnYawBoundary)
		return;

	// 경계를 벗어난 경우 : 중앙이 아니라 경계선으로 보간
	// 타겟이 경계선 위에 딱 걸치도록 카메라를 회전시킨다.
	float BoundaryYaw = DesiredLookRot.Yaw - FMath::Sign(YawDiff) * LockOnYawBoundary;
	FRotator BoundaryRot = FRotator(DesiredLookRot.Pitch, BoundaryYaw, DesiredLookRot.Roll);

	FRotator InterpRot = FMath::RInterpTo(ControlRot, BoundaryRot, DeltaTime, 10.f);
	AController* Controller = Owner->GetController();
	if (IsValid(Controller))
	{
		Controller->SetControlRotation(InterpRot);
	}
}

void UDWPlayerLockOnComponent::UpdateLockOnWidgetLocation(FVector AnchorLocation)
{
	LockOnWidgetComponent->SetWorldLocation(AnchorLocation);
}

void UDWPlayerLockOnComponent::FaceToForward(float DeltaSeconds)
{
	AController* Controller = Owner->GetController();
	if (!IsValid(Controller))
	{
		StopFacingForward();
		return;
	}
	
	// 플레이어 정면 방향으로 카메라 회전
	FRotator TargetRot = DesiredFaceDir.Rotation();
	
	FRotator InterpRot = FMath::RInterpTo(Owner->GetControlRotation(), TargetRot, DeltaSeconds, 10.f);
	Controller->SetControlRotation(InterpRot);
	
	FRotator DiffRot = FRotator(
	FRotator::NormalizeAxis(TargetRot.Pitch - InterpRot.Pitch),
	FRotator::NormalizeAxis(TargetRot.Yaw - InterpRot.Yaw),
	FRotator::NormalizeAxis(TargetRot.Roll - InterpRot.Roll)
	);
	
	// 도중에 마우스를 돌리면 0에 가까워지지 않아서 문제 발생.
	// 따라서 FacingForward 도중에는 마우스 입력 불가 처리.
	if (DiffRot.IsNearlyZero(1.f))
	{
		Controller->SetControlRotation(TargetRot);
		StopFacingForward();
	}
}

void UDWPlayerLockOnComponent::StartLockOn(AActor* InActor)
{
	LockOnState = EDWLockOnState::LockedOn;
	ApplyLockOnTarget(InActor);
	// Control 설정 변경
	Owner->GetCharacterMovement()->bOrientRotationToMovement = false;
	// 락온 UI 생성
	LockOnWidgetComponent->SetVisibility(true);
}

void UDWPlayerLockOnComponent::StopLockOn()
{
	// 락온 UI 해제
	LockOnWidgetComponent->SetVisibility(false);
	// 락온 해제
	LockOnTarget = nullptr;
	LockOnState = EDWLockOnState::Free;
	LookAccumulatedX = 0.f;
	Owner->GetCharacterMovement()->bOrientRotationToMovement = true;
}

void UDWPlayerLockOnComponent::StartFacingForward()
{
	LockOnState = EDWLockOnState::FacingForward;
	DesiredFaceDir = Owner->GetActorForwardVector();
}

void UDWPlayerLockOnComponent::StopFacingForward()
{
	LockOnState = EDWLockOnState::Free;
}

void UDWPlayerLockOnComponent::ApplyLockOnTarget(AActor* InTarget)
{
	if (!ensure(InTarget)) return;
	LockOnTarget = InTarget;
}

void UDWPlayerLockOnComponent::GatherVisibleCandidates(TArray<FDWLockOnCandidate>& OutCandidates) const
{
	UWorld* World = GetWorld();
	if (nullptr == World)
	{
		return;
	}
	
	APlayerController* PC = Owner->GetController<APlayerController>();
	if (!IsValid(PC))
	{
		return;
	}
	
	// LockOn 전용 CollisionProfile 만들고 OverlapMultiByProfile() 함수로 주변 후보 수집.
	TArray<FOverlapResult> EnemyResults;
	FCollisionQueryParams CollisionQueryParams(SCENE_QUERY_STAT(LockOnDetect), false, Owner);
	World->OverlapMultiByProfile(
		EnemyResults,
		Owner->GetActorLocation(),
		FQuat::Identity,
		FName(CPROFILE_DWLOCKON),
		FCollisionShape::MakeSphere(FindTargetMaxRange),
		CollisionQueryParams
	);
		
	FVector2D ViewportSize;
	GEngine->GameViewport->GetViewportSize(ViewportSize);
	
	for (const FOverlapResult& Result : EnemyResults)
	{
		AActor* Target = Result.GetActor();		
		USceneComponent* TargetAnchor = IDWLockOnInterface::ResolveLockOnAnchorComponent(Target);
		if (!IsValid(TargetAnchor))
		{
			continue;
		}
		
		FVector2D ScreenPos;
		if (!IsInCameraViewport(PC, TargetAnchor->GetComponentLocation(), ScreenPos, ViewportSize))
		{
			continue;
		}
		
		OutCandidates.Add({Target, ScreenPos});
	}
}

AActor* UDWPlayerLockOnComponent::SelectCenterTarget(const TArray<FDWLockOnCandidate>& InCandidates) const
{
	// 적합한 값을 저장할 변수들
	float BestDist = FLT_MAX;
	AActor* BestTarget = nullptr;
	
	FVector2D ViewportSize;
	GEngine->GameViewport->GetViewportSize(ViewportSize);
	FVector2D ScreenCenter(ViewportSize.X * 0.5f, ViewportSize.Y * 0.5f);
	
	for (const FDWLockOnCandidate& Candidate : InCandidates)
	{
		// 카메라 가운데에 가장 가까운 액터 정하기
		float ScreenDist = FVector2D::Distance(Candidate.ScreenPos, ScreenCenter);
		if (ScreenDist < BestDist)
		{
			BestDist = ScreenDist;
			BestTarget = Candidate.Actor;
		}
	}
	
	return BestTarget;
}

AActor* UDWPlayerLockOnComponent::SelectSwitchTarget(const TArray<FDWLockOnCandidate>& InCandidates, float InSwitchDirection) const
{
	// 적합한 값을 저장할 변수들
	float BestDist = FLT_MAX;
	AActor* BestTarget = nullptr;
	
	// 현재 타겟을 후보 목록에서 찾아 기준점으로 삼는다.
	const FDWLockOnCandidate* Current = InCandidates.FindByPredicate(
		[this](const FDWLockOnCandidate& C) { return C.Actor == LockOnTarget; });
	// 목록에 없다 = 화면에 보이지 않는다(또는 이미 사라졌다) → 전환하지 않는다.
	if (nullptr == Current)
	{
		return nullptr;
	}
	const FVector2D LockOnScreenPos = Current->ScreenPos;
	for (const FDWLockOnCandidate& Candidate : InCandidates)
	{
		if (&Candidate == Current) continue;
		
		// 전환 방향 쪽에 있는 대상 중, 화면상 현재 타겟과 가장 가까운 대상을 고른다.
		// ScreenPos.X는 오른쪽으로 갈수록 커지므로 Yaw 방향(+ 오른쪽)과 부호가 일치한다.
		const bool bIsInSwitchDirection = (Candidate.ScreenPos.X - LockOnScreenPos.X) * InSwitchDirection > 0.f;
		float ScreenDist = FVector2D::Distance(Candidate.ScreenPos, LockOnScreenPos);
		if (bIsInSwitchDirection && ScreenDist < BestDist)
		{
			BestDist = ScreenDist;
			BestTarget = Candidate.Actor;
		}
	}
	
	return BestTarget;
}

bool UDWPlayerLockOnComponent::IsInCameraViewport(APlayerController* PC, const FVector& WorldLocation, FVector2D& OutScreenPos, const FVector2D& ViewportSize)
{
	// 카메라 앞에 위치하고 있는가?
	bool bIsInScreen = PC->ProjectWorldLocationToScreen(WorldLocation, OutScreenPos);
	if (!bIsInScreen)
	{
		return false;
	}
		
	// 화면을 약간 벗어나도 인식된다. 카메라 내에 담을 수 있게 하자.
	// Viewport 내에 들어오는가?
	if (OutScreenPos.X < 0 || OutScreenPos.X > ViewportSize.X
	|| OutScreenPos.Y < 0 || OutScreenPos.Y > ViewportSize.Y)
	{
		return false;
	}
	
	return true;
}

bool UDWPlayerLockOnComponent::IsTargetInLockOnDistance() const
{
	return FVector::Dist(LockOnTarget->GetActorLocation(), Owner->GetActorLocation()) <= FindTargetMaxRange;
}

# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 작업 지침

- 모든 답변은 한국어로 작성한다.
- 코드 작성 전에 기존 코드의 구조를 분석한다.
- 사용자의 승인 없이 아키텍처를 변경하지 않는다.
- 버그 발생 시 구현 방식을 변경하기 전에 원인을 분석한다.
- 요청하지 않은 기능은 구현하지 않는다.
- 사용자가 지시하지 않은 행동(구현 방법만 상의했는데 코드 구현하는 행동 등)은 하지 않는다.
- 코드 리뷰는 15년차 시니어 프로그래머의 입장으로, 소프트웨어 공학적인 측면과 실용적인 측면에서 냉정하게 분석하며 진행한다.

## 프로젝트 배경

- **DarkWorld**: Dark Souls / Elden Ring / P의 거짓 류의 3D 3인칭 소울라이크 액션 어드벤처.
- 사용자가 **C++과 언리얼 엔진을 공부하기 위한 학습·포트폴리오 프로젝트**다. 바이브 코딩을 하지 않는다.
  사용자가 직접 구현하는 것이 기본이며, Claude는 구조 분석·설계 상의·원인 분석·리뷰로 돕는다.
- UE 5.8 (`DarkWorld.uproject`의 `EngineAssociation`).
- C++ 모듈 두 개: 런타임 `DarkWorld`(게임 코드 전부), 에디터 `DarkWorldEditor`(디테일 패널 커스터마이즈만).

## 빌드

에디터에서 빌드하거나, 에디터를 닫고 UBT로 빌드한다. 자동화 테스트는 없다 — 검증은 PIE로 한다.

```powershell
& "<UE 설치 경로>/Engine/Build/BatchFiles/Build.bat" DarkWorldEditor Win64 Development "D:/Unreal Projects/DarkWorld/DarkWorld.uproject"
& "<UE 설치 경로>/Engine/Build/BatchFiles/GenerateProjectFiles.bat" "D:/Unreal Projects/DarkWorld/DarkWorld.uproject" -game
```

## 아키텍처

### 캐릭터와 컴포넌트

```
ACharacter
└── ADWCharacterBase            (UDWCharacterAppearanceData: 캡슐/메시/AnimInstance)
    ├── ADWPlayerCharacter      (IDWCharacterCombatInterface, SpringArm+Camera, 무기 StaticMesh, LockOn 위젯,
    │                            UDWPlayerControlData: IMC/회전 설정, + SpringArm 외형)
    └── ADWKhaimeraEnemy        (IDWEnemyAIInterface, IDWLockOnInterface, HpBar 위젯, 무기 Capsule, LockOn 앵커)
```

- 외형/조작 데이터 적용 방식이 플레이어와 적이 다르다.
  - 플레이어: 에디터 전용(`WITH_EDITOR`). BP에서 데이터 에셋 프로퍼티를 바꾸면 `PostEditChangeProperty`가,
    또는 디테일 패널의 **Refresh Preset** 버튼(`DarkWorldEditor`의 `FDWCharacterDetails`)이 BP CDO에
    `OnRefreshPreset()` → `ApplyCharacterAppearanceData()`/`ApplyPlayerControlData()`를 적용해 BP에 값을 굽는다.
  - 적(`ADWKhaimeraEnemy`): 생성자에서 `DA_DWKhaimeraAppearance`를 읽어 직접 적용한다.

- 기능은 캐릭터가 아니라 `UDWCharacterBaseComponent` 파생 컴포넌트에 둔다. 베이스는 `InitializeComponent()`에서
  `Owner`(`ADWCharacterBase*`)를 캐싱하고, 입력이 필요한 컴포넌트는 `SetInputBinding(UEnhancedInputComponent*)`를 오버라이드한다.
  캐릭터의 `SetupPlayerInputComponent`가 각 컴포넌트의 `SetInputBinding`을 호출한다.
- InputAction·DataAsset·Montage 등 에셋은 생성자에서 `ConstructorHelpers::FObjectFinder`로 `/Game/Dark_World/...` 경로를 하드 참조한다
  (외부 에셋은 원래 경로 그대로, 예: 플레이어 검 `/Game/Dark_Knight/...`).
- 컴포넌트가 다른 컴포넌트/위젯을 필요로 하면 캐릭터가 `PostInitializeComponents`에서 `SetXxx()`로 주입한다
  (예: `SetLockOnWidgetComponent`).
- 캐릭터는 외부(AnimNotify, AnimInstance, AI)에 대한 창구 역할만 하고 실제 처리는 컴포넌트로 위임한다
  (예: `ADWPlayerCharacter::StartCombo` → `UDWPlayerCombatComponent::StartCombo`).
- 플레이어: Move(이동/점프/달리기), Look(시점), LockOn(락온, 정면 복귀 — Look은 시점 입력을 `TryConsumeLookInput()`으로 LockOn에 먼저 넘긴다), Combat, Stat.
- 적: Stat(`UDWEnemyStatData`로 초기화), Combat(플레이어 Combat과 같은 콤보/무기 구조이나 미완성 — 아래 전투 흐름 참고).

### 전투 흐름

1. 입력 → `UDWPlayerCombatComponent`가 `UDWAttackComboAnimData`의 몽타주 재생. 섹션명은 `MontageSectionNamePrefix + N`.
2. `UAnimNotify_PlayerComboCheck`(NotifyState): Begin → `ChangeCanCombo()`, End → `CheckNextCombo()`(입력이 있었으면 다음 섹션으로 점프).
3. `UAnimNotify_CheckHitByAttack`(NotifyState, `WeaponName`): Begin → `StartCombo(WeaponName)`, End → `EndCombo(WeaponName)`으로
   해당 무기의 콜리전을 QueryOnly↔NoCollision 전환. (이름은 Combo지만 실제 역할은 공격 판정 구간 On/Off.)
4. 무기 `OnComponentBeginOverlap` → 대상의 `TakeDamage()` → `UDWCharacterStatComponent::ApplyDamage()`.
- AnimNotify는 `IDWCharacterCombatInterface`로 소유자를 찾는다. 무기는 `WeaponMap`(컴포넌트 이름 → 컴포넌트)으로 관리.
- 적 공격: BT `UBTTask_Attack`이 `IDWEnemyAIInterface::SetAIAttackDelegate` 후 `AttackByAI()` 호출, `InProgress` 반환 →
  `UDWEnemyCombatComponent`의 몽타주가 끝나면 `FAICharacterAttackFinished` 델리게이트로 태스크 종료.
- 적 Combat 미완성 부분: `CheckNextCombo()`가 비어 있고, `ADWKhaimeraEnemy`의 무기 Capsule이 `WeaponMap`에 등록되지 않는다
  (`AddWeaponInMap`은 `UStaticMeshComponent*`를 받으며 호출부 없음). 그래서 현재 적 공격은 판정이 나지 않는다.

### 스탯

- `UDWCharacterStatComponent`: 공통 스탯(HP/Stamina/Defense/Damage/EquipmentWeight)과 `ApplyDamage`.
  `OnHpChanged`는 `UDWHpBarWidget`이, `OnHpZero`는 `ADWKhaimeraEnemy::SetDead`가 구독한다(플레이어 사망 처리는 아직 없음).
- **스탯 시스템 이전 중**:
  - 기존: `UDWCharacterStatManager` (GameSingleton, `DefaultEngine.ini` 등록, DataTable `DT_DWPlayerDefaultStat` 기반) —
    주석으로 Deprecated 표시, 아직 `UDWPlayerStatComponent`가 사용.
  - 신규: `UDWCharacterStatManageSubsystem` (WorldSubsystem) — `UDWDeveloperSettings`(`DefaultGame.ini`)에서
    CurveTable과 `UDWStatRelationDataAsset`(기본 스탯 `EDWDefaultStatType` → 공통 스탯 `EDWCommonStatType` 커브 매핑)을 로드. 아직 사용처 없음.

### AI

`ADWAIController`가 빙의 시 `IDWEnemyAIInterface`의 `GetBehaviorTree()`/`GetBlackboardData()`로 BT 실행.
BT 노드: `UBTService_DetectPlayer`(타겟 탐지 → BB), `UBTDecorator_AttackInRange`, `UBTTask_Attack`.
Blackboard 키 문자열은 `AI/DWBBKey.h`의 매크로(`BBKEY_TARGET` 등)만 사용한다.

### 락온

`UDWPlayerLockOnComponent`가 담당한다.

- 상태는 `EDWLockOnState`(`Free` / `FacingForward` / `LockedOn`) 하나로 관리한다. 상태와 `LockOnTarget`은
  `StartLockOn` / `StopLockOn` / `StartFacingForward` / `StopFacingForward` / `ApplyLockOnTarget`에서만 바꾼다.
- 탐색은 수집과 선택으로 나뉜다. 선택 함수는 `const`로 결과만 반환하고, 적용은 호출부가 한다.
  - `GatherVisibleCandidates`: `CPROFILE_DWLOCKON` 구 오버랩 → `IDWLockOnInterface::ResolveLockOnAnchorComponent()`로
    앵커가 있는 액터만 → 앵커를 화면에 투영해 뷰포트 안에 있는 것만 `FDWLockOnCandidate`(액터, 화면 좌표)로 수집.
  - `SelectCenterTarget`: 화면 중앙에 가장 가까운 후보. 없으면 정면 복귀(`FacingForward`).
  - `SelectSwitchTarget`: 현재 타겟 기준으로 전환 방향 쪽에서 가장 가까운 후보. 없으면 전환하지 않는다.
- 후보 판정, 카메라 회전, 마커 위젯 위치는 모두 앵커(`GetLockOnAnchorComponent()`) 위치를 기준으로 한다.
- 타겟 전환은 `IA_DWLook` X(= Yaw 입력, + 오른쪽)를 누적해 임계값을 넘으면 그 부호를 방향으로 쓴다(쿨다운 있음).
  `FacingForward` 중에는 시점 입력과 락온 키를 무시한다.
- `Character/Base/IDWLockableTargetInterface`는 같은 목적이지만 사용처 없음.

### 충돌

프로필/채널 이름은 `Helper/DWCollisionName.h` 매크로로만 쓴다 (`CPROFILE_DWPLAYERCAPSULE`, `DWENEMYCAPSULE`,
`DWPLAYERWEAPON`, `DWENEMYWEAPON`, `DWLOCKON`, `CCHANNEL_DWPLAYER`=Channel1, `CCHANNEL_DWENEMY`=Channel2).
`DefaultEngine.ini`에는 Channel3(PlayerAttack), Channel4(EnemyAttack)도 등록돼 있다. 채널 번호는 ini와 일치해야 한다.

## 컨벤션

- 모든 타입에 `DW` 접두사 + UE 표준 접두사(A/U/I/F/E). 데이터 에셋은 `DA_` 접두사.
- 로그는 `Helper/LogDebugger.h`의 `UELOG_L/W/E(Category, ...)`(함수명 자동 포함), 화면 출력은 `UESCREEN_L/W/E/K`.
  카테고리: `DWCombat`(`DWLogCategories.h`).
- 주석은 한국어.

# 타일 기반 턴제 전투 시스템 설계

## 1. 목표와 전투 감각

이 전투 시스템은 《파랜드 택틱스》 계열의 직관적인 타일 SRPG를 목표로 한다.

- 전장은 기존 2D 정사각 타일 맵을 사용한다.
- 한 라운드 안에서 아군 페이즈와 적군 페이즈가 번갈아 진행된다.
- 유닛은 자기 페이즈에 `이동 1회 + 행동 1회`를 수행한다. 행동 후에는 이동할 수 없다.
- 이동을 취소하면 유닛의 위치와 이동권을 되돌릴 수 있다. 공격·스킬·아이템을 확정하면 되돌릴 수 없다.
- 지형은 이동 가능 여부와 이동 비용을 제공한다. 고저차 전투 보정은 2차 구현으로 확장한다.
- 명중률 난수보다 위치 선정, 사거리, 진형의 판단을 강조한다.

초기 버전의 핵심 루프는 다음과 같다.

`전투 시작 → 아군 페이즈 → 유닛 선택 → 이동 → 행동 → 대기 → 적군 페이즈 → 승패 판정 → 전투 종료`

## 2. 현재 프로젝트와의 결합 원칙

현재 구조의 책임을 유지한다.

| 기존 구성 | 전투에서의 역할 |
|---|---|
| `MapManger` | 타일, 맵 경계, 지형 진입 가능 여부 제공 |
| `ObjectManager` | 오브젝트 점유/충돌 정보 제공 |
| `CharacterManager` | 외형, 애니메이션, 필드 캐릭터 인스턴스 관리 |
| `CharacterService` | 비전투 필드 이동과 NPC 이동 전담 |
| `Game` | 창, 입력, 최상위 모드 전환 및 그리기 |

전투 규칙을 `Game`, `CharacterService`, `CharacterManager::Actor`에 직접 넣지 않는다. 전투 중의 HP, 진영, 행동 완료 여부, 버프는 필드 캐릭터와 수명이 다르므로 `BattleUnit`이 별도로 소유한다.

최상위 모드:

```cpp
enum class GameMode { Field, Dialogue, Battle, Result };
```

**확정된 모드 분기 방식**

1. **1단계:** 기존 `dialogueOpen_`처럼 `Game::play()` / `drawGame()` 안에서 `GameMode`만 분기한다. `BattleController` 클래스는 아직 추출하지 않는다. 전투 규칙 자체는 그래도 `src/battle/`의 `BattleSession` 등에 둔다.
2. **1단계 완료 직후(필수 후속 작업):** `FieldController`와 `BattleController`를 추출하고, `Game`은 모드에 따라 입력·업데이트·그리기만 위임한다. 대화도 같은 시점에 `Dialogue` 모드로 정리하는 것을 권장한다.

이렇게 해야 `Game.cpp`가 전투 입력 상태 머신까지 흡수해 비대해지는 것을 막는다.

## 3. 전투 모듈 구조

```text
src/battle/
  BattleTypes.hpp          좌표, 진영, 상태, 명령 등 값 타입
  BattleDefinition.hpp     스테이지/유닛/직업/스킬 정의
  BattleLoader.*           JSON 로드 및 엄격한 검증
  BattleBoard.*            전장 셀, 점유, 이동/사거리 질의
  BattleUnit.*             전투 중 변경되는 유닛 상태
  BattleSession.*          턴, 명령 실행, 승패를 소유하는 규칙 핵심
  BattlePathfinder.*       이동 가능 영역과 최단 경로
  BattleTargeting.*        공격 범위와 유효 대상 계산
  BattleResolver.*         피해, 회복, 상태 효과 계산
  BattleAI.*               적 유닛 의사 결정
  BattleController.*       입력 상태 머신과 연출 순서
  BattleRenderer.*         커서, 범위, UI, 전투 유닛 렌더링
```

중요한 의존 방향:

```text
Controller/AI → Session → Board/Pathfinder/Targeting/Resolver
Renderer      → Session의 읽기 전용 스냅샷
Session       → SFML에 의존하지 않음
```

규칙 계층에서 SFML, 키보드 입력, 텍스처를 배제한다. 그래야 명령 단위 테스트, 전투 재현, 향후 저장/불러오기가 가능하다.

## 4. 핵심 데이터 모델

### BattleUnit

```cpp
using BattleUnitId = std::uint32_t;

enum class Team { Player, Enemy }; // Guest(아군 NPC)는 현재 범위 밖. 필요해지면 그때 추가한다.
enum class UnitTurnState { Ready, Moved, Acted, Defeated };

struct BattleStats {
    int maxHp, maxMp;
    int attack, defense, magic, resistance;
    int speed, move, jump;
};

struct BattleUnit {
    BattleUnitId id;
    std::string actorDefinitionId; // 기존 캐릭터 외형 참조
    std::string combatDefinitionId;
    Team team;
    Cell cell;
    std::string direction;
    BattleStats base;
    int hp, mp;
    UnitTurnState turnState;
    std::vector<StatusEffect> effects;
};
```

`BattleUnitId`는 전투 내에서만 유효한 숫자 ID다. JSON과 세이브에서는 안정적인 `instanceId` 문자열도 함께 유지한다. 컨테이너 인덱스를 ID로 쓰지 않는다.

### BattleBoard

셀마다 다음 정보를 빠르게 조회할 수 있어야 한다.

```cpp
struct BattleCell {
    bool enterable;
    int moveCost;       // 기본 1, 숲/늪 등은 증가
    int elevation;      // 초기에는 0, 고저차 확장용
    int avoidBonus;     // 초기에는 0
    std::optional<BattleUnitId> occupant;
};
```

- `MapManger::walkable()`과 오브젝트 충돌을 이용해 전투 시작 시 셀 캐시를 만든다.
- 점유 정보는 `BattleBoard` 한 곳만 진실의 원천으로 둔다.
- 쓰러진 유닛은 즉시 점유를 해제한다.
- 아군/적군 모두 다른 유닛이 있는 셀에서 정지할 수 없다.
- 1차 버전에서는 다른 유닛을 통과할 수 없다. 이후 직업 특성으로 확장한다.

## 5. 턴 규칙

초기 버전은 속도 기반 개별 턴보다 이해하기 쉬운 진영 페이즈제를 사용한다.

```cpp
enum class BattlePhase {
    Starting,
    PlayerPhase,
    EnemyPhase,
    Victory,
    Defeat,
    Finished
};
```

1. 페이즈 시작 시 해당 진영의 생존 유닛을 `Ready`로 바꾼다.
2. `Ready` 또는 `Moved`인 유닛만 선택할 수 있다.
3. 이동 확정 시 `Ready → Moved`가 된다.
4. 공격/스킬/아이템/대기를 확정하면 `Acted`가 된다.
5. 해당 진영의 모든 생존 유닛이 `Acted`이면 다음 페이즈로 넘어간다.
6. 명령 하나가 끝날 때마다 승리/패배 조건을 검사한다.

행동 순서는 `이동 후 공격`, `제자리 공격`, `이동 후 대기`를 허용한다. 공격 후 이동은 허용하지 않는다. 이 제한은 UI와 AI를 단순하게 만들고, 위치 결정의 의미를 분명하게 한다.

## 6. 입력 상태 머신

`BattlePhase`와 UI 선택 상태를 분리한다.

```cpp
enum class BattleInputState {
    FreeCursor,
    UnitSelected,
    ChoosingMove,
    UnitCommand,
    ChoosingTarget,
    ConfirmingAction,
    Animating,
    EnemyThinking,
    BattleEnded
};
```

대표 흐름:

```text
FreeCursor
  └─ 아군 선택 → UnitSelected
       ├─ 이동 → ChoosingMove → UnitCommand
       ├─ 공격/스킬 → ChoosingTarget → ConfirmingAction → Animating
       └─ 취소 → FreeCursor
```

이동 선택 전의 위치와 방향을 `PendingTurn`에 보관한다. 이동 뒤 취소하면 이 스냅샷으로 복구한다. 행동 확정 후에는 스냅샷을 폐기한다.

```cpp
struct PendingTurn {
    BattleUnitId unit;
    Cell origin;
    std::string originalDirection;
    std::vector<Cell> selectedPath;
};
```

## 7. 이동과 경로 탐색

이동 가능 영역은 가중치가 동일한 초기 버전에서는 BFS, 지형별 비용을 넣는 순간부터 Dijkstra를 사용한다. 처음부터 Dijkstra로 구현하면 규칙 확장이 쉽다.

- 4방향 이동만 허용한다.
- 누적 이동 비용이 유닛의 `move` 이하인 셀을 표시한다.
- 진입 불가 타일, 충돌 오브젝트, 다른 유닛 점유 셀은 차단한다.
- 도착 셀을 선택하면 Dijkstra의 `cameFrom`으로 최단 경로를 복원한다.
- 경로가 확정되면 논리 위치를 먼저 변경하고, 렌더러가 경로를 따라 보간한다.
- 연출 중에는 새 명령을 받지 않는다.

현재 맵 경사 데이터는 이동 가능 타일의 메타데이터이며 실제 높이값을 제공하지 않는다. 따라서 1차 버전은 기존 `canStep` 규칙을 그대로 사용하고, 고저차를 도입할 때 전투용 `elevation` 그리드를 별도 데이터로 추가한다.

## 8. 공격, 반격, 방향

### 기본 공격

- 근접 무기: 맨해튼 거리 1.
- 원거리 무기: `minRange <= 거리 <= maxRange`.
- 초기 버전은 장애물에 의한 시야 차단을 사용하지 않는다.
- 아군 오사는 허용하지 않는다.
- 대상이 쓰러지면 해당 명령의 후속 효과를 처리한 뒤 승패를 검사한다.

### 피해 공식

초기 공식은 디버깅 가능한 결정론적 수식을 권장한다.

```text
물리 피해 = max(1, 공격자.attack + 스킬.power - 방어자.defense)
마법 피해 = max(1, 공격자.magic  + 스킬.power - 방어자.resistance)
```

난수 편차, 치명타, 속성 상성은 전투 골격이 안정된 뒤 추가한다. 모든 계산 결과는 `ActionPreview`로 먼저 산출하여 UI에 예상 피해와 명중률을 표시한다.

### 반격

- 공격을 받은 생존 유닛이 공격자를 자기 기본 공격 사거리 안에 둘 때 1회 반격한다.
- 반격으로 다시 반격하지 않는다.
- 행동 완료 여부와 무관하게 반격할 수 있다.
- 상태 이상으로 행동 불능이면 반격하지 못한다.

### 방향 보정

1차 버전은 방향을 표시와 애니메이션에만 사용한다. 2차 버전부터 측면/후면 피해 보정을 추가한다. 논리 규칙이 완성되기 전에 방향 보정을 넣으면 AI와 미리보기 검증 비용이 크게 증가한다.

## 9. 스킬과 효과 모델

공격, 회복, 버프를 서로 다른 코드 경로로 만들지 않고 효과 목록으로 통합한다.

```cpp
struct SkillDefinition {
    std::string id;
    std::string name;
    int mpCost;
    RangeShape range;
    AreaShape area;
    TargetFilter target;
    std::vector<EffectDefinition> effects;
};
```

지원할 최초 효과:

- `PhysicalDamage`
- `MagicDamage`
- `Heal`
- `ApplyStatus`
- `RemoveStatus`

범위는 `Single`, `Diamond`, `Cross`부터 시작한다. 스킬 데이터는 규칙만 포함하며 이미지·사운드·애니메이션 키는 연출 섹션에 별도로 둔다.

## 10. 명령과 실행 결과

UI와 AI는 같은 명령 API를 사용한다.

```cpp
using BattleCommand = std::variant<
    MoveCommand,
    AttackCommand,
    SkillCommand,
    ItemCommand,
    WaitCommand
>;

CommandResult BattleSession::execute(const BattleCommand& command);
```

`execute()`는 명령을 다시 검증한다. UI에서 표시된 타일이었다는 이유로 신뢰하지 않는다. 결과에는 HP 변화, 상태 변화, 이동 경로, 사망, 승패 이벤트를 순서대로 담는다.

```cpp
struct BattleEvent {
    BattleEventType type;
    BattleUnitId source;
    std::optional<BattleUnitId> target;
    int value;
    Cell cell;
};
```

렌더러는 이벤트 큐를 소비해 이동, 타격, 숫자 팝업을 재생한다. 규칙 상태는 이벤트 생성 시 이미 확정되어 있으므로 애니메이션 프레임에 따라 결과가 달라지지 않는다.

## 11. 적 AI

초기 AI는 후보 행동을 전부 평가하는 점수 방식으로 한다.

1. 이동 가능 셀을 계산한다.
2. 각 셀에서 가능한 공격 대상을 열거한다.
3. 각 `이동 + 행동` 후보의 점수를 계산한다.
4. 최고 점수 후보를 실행한다.
5. 공격 후보가 없으면 가장 가까운 적에게 접근하고 대기한다.

예시 점수:

```text
처치 가능             +1000
예상 피해              +피해 × 10
받을 반격 피해         -피해 × 6
목표와의 남은 거리      -거리 × 3
위험 타일               -20
```

동점이면 `unitId`, `y`, `x` 순으로 결정하여 실행을 재현 가능하게 한다. 이후 AI 성격 데이터를 `aggressive`, `defensive`, `support`로 확장할 수 있다.

## 12. 전투 스테이지 데이터

권장 경로:

```text
resources/battles/
  battle_info.json
  stages/ch1_first_battle.json
  units/unit_info.json
  skills/skill_info.json
```

스테이지 예시:

```json
{
  "id": "ch1_first_battle",
  "chapter": 1,
  "map": { "x": 0, "y": 1 },
  "playerDeployArea": [[2, 7], [3, 7], [2, 8], [3, 8]],
  "units": [
    {
      "instanceId": "enemy_bandit_01",
      "combatId": "bandit_lv1",
      "actorId": "00000005",
      "team": "enemy",
      "position": [12, 6],
      "direction": "left"
    }
  ],
  "victory": { "type": "eliminateTeam", "team": "enemy" },
  "defeat": { "type": "unitDefeated", "instanceId": "player_leader" },
  "rewards": { "exp": 100, "gold": 50 }
}
```

로더는 알 수 없는 필드, 중복 ID, 맵 밖 좌표, 진입 불가 배치, 중복 점유, 존재하지 않는 참조를 즉시 거부한다. 현재 프로젝트의 JSON 로더가 사용하는 엄격한 검증 방식을 그대로 따른다.

## 13. 전투 진입, 승리·패배, 필드 복귀

### 13.1 전투 진입 트리거 (확정)

필드에서 **플레이어가 몬스터(적 필드 인스턴스)와 접촉**하면 전투를 시작한다.

- 접촉 판정은 필드 이동/점유 규칙과 같은 셀(또는 인접 접촉 규칙)을 사용한다. 구체 판정은 필드 구현 때 `CharacterService`의 점유 검사와 맞춘다.
- 접촉한 적과, 필요하면 주변 연계 적을 전투 배치로 넘긴다. 1단계는 접촉한 적 1마리 + 테스트용 고정 배치로도 충분하다.
- 대화 이벤트나 맵 스크립트로 전투를 여는 경로는 후순위다. 진입점은 접촉 하나부터 만든다.

### 13.2 승리·패배

초기 조건:

- 승리: 특정 진영 전멸, 특정 유닛 격파.
- 패배: 주인공 격파, 아군 전멸.

향후 조건:

- 지정 위치 도달/방어.
- 제한 라운드 생존.
- 특정 대상 보호.

### 13.3 필드 HP 영속 (확정)

필드 캐릭터 HP와 전투 HP는 **영속한다.**

- 필드 쪽에도 `hp` / `maxHp`(필요 시 `mp`)를 둔다. 세이브에 포함한다.
- **전투 시작:** 필드 HP → `BattleUnit.hp`로 복사한다. `maxHp`는 전투 정의와 필드를 일치시키거나, 불일치 시 로더/시작 검증에서 거부한다.
- **전투 중:** `BattleUnit.hp`만 변경한다. 필드 인스턴스 HP는 건드리지 않는다.
- **승리 복귀:** `BattleUnit.hp` → 필드 HP로 다시 쓴다. 전투에서 쓰러진 아군 처리(0 HP 유지, 필드에서 행동 불능 등)는 2단계에서 명시한다. 1단계는 테스트 맵 승패만 보면 되므로 복사 규칙만 고정한다.
- **패배:** 필드 HP를 전투 중 값으로 덮지 않는다. `BattleReturnContext`의 전투 시작 스냅샷을 기준으로 재시작/로드 화면으로 보낸다.

여관·아이템 등 필드 회복 수단은 2단계(필드 복귀)에서 추가한다.

### 13.4 필드 상태 스냅샷

전투 시작 시 필드 상태를 `BattleReturnContext`에 보관한다. 승리 시 경험치·보상·이벤트 플래그와 영속 HP를 적용하고 필드로 복귀한다. 패배 시 즉시 필드 상태를 오염시키지 말고 재시작/로드 화면으로 보낸다.

## 14. 저장과 재현

전투 중 저장을 지원한다면 정의 데이터가 아닌 변경 상태만 저장한다.

- 스테이지 ID와 데이터 버전.
- 현재 라운드와 페이즈.
- 모든 유닛의 위치, HP/MP, 상태 효과, 행동 상태.
- 소모 아이템과 발동한 이벤트 플래그.
- 난수 생성기 상태 또는 전투 시드.

모든 명령을 로그로 남길 수 있게 하면 동일 시드로 전투 재현과 버그 리플레이가 가능하다.

## 15. 렌더링과 UI

기존 타일과 캐릭터 그리기를 재사용하되 전투 오버레이를 별도 패스로 그린다.

1. 맵 타일.
2. 이동 가능 영역(파랑), 공격 가능 영역(빨강), 효과 범위(주황).
3. 오브젝트와 유닛 Y 정렬.
4. 커서와 선택 유닛 표시.
5. 하단 유닛 정보, 명령 메뉴, 행동 미리보기.

범위 색은 반투명 단색만 쓰지 말고 테두리/패턴을 함께 사용해 겹침과 색각 이상에서도 구분되게 한다. `BattleRenderer`는 `BattleSession`을 변경하지 않는다.

## 16. 테스트 전략

창을 열지 않는 규칙 단위 테스트를 우선한다.

- 이동 비용과 장애물로 이동 가능 영역이 정확한지.
- 최단 경로가 이동력 안에 있고 차단 셀을 통과하지 않는지.
- 공격 최소/최대 사거리와 광역 범위가 정확한지.
- 이동 취소가 위치와 행동 상태를 완전히 복구하는지.
- 피해가 최소 1이며 사망 시 점유가 해제되는지.
- 반격 조건과 반격 연쇄 금지가 지켜지는지.
- 마지막 적 처치 직후 승리 상태가 되는지.
- AI가 동일 상태에서 항상 같은 명령을 고르는지.
- 잘못된 전투 JSON이 구체적인 경로와 이유로 거부되는지.

규칙 테스트용으로 5×5 ASCII 전장을 만드는 `BattleFixture`를 두면 리소스 파일 없이 대부분을 검증할 수 있다.

## 17. 구현 단계

### 1단계: 플레이 가능한 최소 전투

- `BattleUnit`, `BattleBoard`, `BattleSession`.
- 진영 페이즈와 행동 완료. `Team`은 `Player` / `Enemy`만.
- Dijkstra 이동 영역/경로.
- 단일 대상 기본 공격, 피해, 사망, 승패.
- 커서, 이동/공격 범위, 대기.
- 가장 가까운 적을 공격하는 기본 AI.
- `Game::play()` 안 `GameMode` 분기(컨트롤러 추출 전).

완료 기준: 작은 테스트 맵에서 아군과 적군이 교대로 이동·공격하고 전멸 시 전투가 끝난다.

### 1단계 직후: 컨트롤러 분리 (확정, 필수)

- `FieldController` / `BattleController` 추출.
- `Game`은 모드 전환과 위임만 담당.
- 이 작업을 2단계 콘텐츠 작업보다 먼저 끝낸다.

### 2단계: 콘텐츠화 · 필드 연동

- 전투/유닛/스킬 JSON 로더.
- MP, 스킬, 회복, 상태 효과.
- 반격과 행동 미리보기.
- 필드 몬스터 접촉 → 전투 시작.
- 필드 HP 영속(시작 시 복사, 승리 시 반영, 패배 시 미오염).
- 경험치와 보상, 필드 복귀.

### 3단계: 전술 깊이

- 고저차와 점프.
- 지형 이동 비용/회피 보정.
- 측면/후면, 시야 차단.
- AI 성격과 목표 기반 행동.
- 전투 중 저장과 명령 리플레이.
- (선택) Guest 진영(아군 NPC).

## 18. 확정된 기본값

아래는 구현 전제다. 번복하면 세이브·진입·모드 구조가 함께 바뀐다.

**규칙**

- 진영 페이즈제.
- 이동 후 행동, 행동 후 이동 금지.
- 4방향 이동과 맨해튼 거리.
- 결정론적 피해, 명중률 100%.
- 사거리 안이면 1회 반격.
- 유닛 통과 금지.
- 기존 경사 이동 규칙 사용, 고저차 보정은 보류.
- 전투 중에는 필드 상태를 직접 수정하지 않는다. 승리 확정 시에만 반영한다.

**연동 · 범위 (2026-12-08 확정)**

- **필드 HP 영속:** 한다. 필드 ↔ `BattleUnit` 복사. 패배 시 필드 미오염.
- **전투 진입:** 필드에서 몬스터와 접촉하면 시작.
- **Guest 진영:** 고려하지 않는다. `Team`은 `Player` / `Enemy`만.
- **Game 모드:** 1단계는 `Game::play()` 분기. 1단계 완료 직후 `FieldController` / `BattleController` 분리를 필수 후속으로 고정한다.

이 범위가 전투의 재미를 확인할 수 있는 가장 작은 수직 조각이다. 먼저 1단계 골격을 완성한 뒤 컨트롤러를 분리하고, 그다음 접촉 진입과 HP 영속을 포함한 필드 연동을 얹는다.

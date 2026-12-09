# 전투 맵 캐릭터 배치·연출 구현 프롬프트

## 목표

현재 `BattleRenderer`가 유닛을 파랑/빨강 원으로 표시하는 부분을 실제 캐릭터 스프라이트 렌더링으로 교체한다.

- `BattleUnit::actorDefinitionId`로 `resources/characters/<id>/character.json`을 조회한다.
- 전투 맵의 각 유닛 칸에 캐릭터를 올바른 앵커와 방향으로 표시한다.
- 아군/적군, 선택 상태, 행동 완료 상태, HP를 캐릭터 이미지를 가리지 않는 방식으로 표현한다.
- 1차 구현은 정지 상태를 안정적으로 표시하는 데 집중한다.
- 이후 이동·공격·피격·퇴장 애니메이션을 붙일 수 있도록 규칙 상태와 화면 연출 상태를 분리한다.

이 문서는 구현 지시서다. 전투 판정이나 맵 풀을 다시 설계하지 말고, 현재 구조에 캐릭터 표시 계층을 추가한다.

## 현재 코드 기준

- 전투 화면: `src/battle/BattleRenderer.*`
  - 전투 맵 타일, 장애물 음영, 이동/공격 범위를 렌더링한다.
  - 유닛은 현재 `sf::CircleShape`와 HP 숫자로만 표시한다.
- 전투 제어: `src/battle/BattleController.*`
  - `BattleSession`, 선택 유닛, 커서, 입력 상태를 소유한다.
  - 명령 성공 후 `CommandResult`를 보관하고 고정 `0.25초` 동안 `Animating` 상태가 된다.
- 전투 규칙: `src/battle/BattleSession.*`, `BattleTypes.hpp`
  - `BattleUnit`은 `actorDefinitionId`, `cell`, `direction`, `team`, HP, 턴 상태를 가진다.
  - 이동 명령은 규칙상 위치를 즉시 목적지로 바꾸며 마지막 이동 방향을 저장한다.
  - 현재 `Moved` 이벤트는 목적지만 저장하고 경로는 저장하지 않는다.
- 캐릭터 리소스: `src/model/Character.*`, `CharacterManager.*`
  - `Character::animation(state, direction)`으로 애니메이션을 찾는다.
  - `Animation`은 이미지, 프레임 수, FPS, 반복 여부를 가진다.
  - 캐릭터 JSON의 `anchor`와 프레임 크기를 사용해야 한다.
- 필드 캐릭터 렌더링: `src/field/FieldController.*`
  - 텍스처 크기 검증, 프레임 사각형, 앵커 적용 방식을 참고한다.
- 캐릭터 예시:
  - 훈련용 고블린·활 고블린은 `battle_idle`을 가진다.
  - 전투에 참가하는 필드 파티 전원도 `battle_idle`과 방향별 이미지가 있어야 한다. 필드용 `idle`만으로는 전투 진입이 불가하다.

## 핵심 원칙

1. `BattleSession`은 전투 규칙의 진실의 원천이다. SFML 타입이나 텍스처를 넣지 않는다.
2. 캐릭터 정의(`Character`)를 전투 유닛별 애니메이션 상태로 직접 변경하지 않는다. 같은 정의를 쓰는 고블린이 여러 마리일 수 있다.
3. 위치·HP·행동 가능 여부는 `BattleUnit`에서 읽고, 프레임 시간·보간 위치·연출 포즈는 유닛별 화면 상태에서 관리한다.
4. 애니메이션 누락을 매 프레임 예외 처리로 숨기지 않는다. 전투 시작 시 `BattlePresentation`과 `BattleCharacterAssets`가 각자 맡은 범위를 검증한다. 대기 포즈는 `battle_idle`만 허용하며 필드 `idle`로 폴백하지 않는다.
5. 64×64 캐릭터가 인접 타일을 덮을 수 있으므로 유닛은 화면 Y좌표 기준으로 안정 정렬한다.
6. 전투 능력과 그림을 결합하지 않는다. 활 스프라이트가 있다고 사거리를 자동으로 늘리지 않는다.

## 1차 구현 범위

이번 단계에서 반드시 구현한다.

1. 전투 전체를 묶는 `BattleScene`
2. `BattleCharacterAssets`
3. `BattlePresentation`과 유닛별 `BattleUnitVisualState` (최소 필드부터)
4. 모든 생존 유닛을 실제 캐릭터 스프라이트로 표시
5. 네 방향 `battle_idle` 표시 (필드 `idle` 폴백 없음)
6. 캐릭터 앵커 및 프레임 적용
7. Y 정렬
8. 아군/적군 링, 선택 링, 행동 완료 명암
9. HP 바
10. 전투 시작 시 캐릭터 ID·애니메이션·방향·이미지·크기 검증
11. 기존 원형 유닛 본체 제거
12. `Game`이 `BattleScene`만 소유하도록 전투 진입·업데이트·그리기 경로 정리

이번 단계에서는 이동 보간, 투사체, 피격 흔들림을 구현하지 않는다. 이동·공격 직후 논리 셀이 바뀌면 스프라이트는 목적지에 **즉시 붙는 것**이 정상이다. `animTimer_ = 0.25초`는 그대로 두어도 된다. 단, 화면 상태 구조와 이벤트 확장 지점을 마련해 다음 단계에서 규칙 코드를 다시 뜯지 않게 한다.

## 애니메이션 선택 규칙

### 대기 (1차 필수)

1. `battle_idle/<BattleUnit.direction>`
2. 해당 방향이 없으면 오류

필드용 `idle`로 대체하지 않는다. 전투 참가 캐릭터는 네 방향(`up`, `down`, `left`, `right`) 모두 `battle_idle` 애니메이션과 이미지가 있어야 한다. 방향 키만 있고 이미지가 비어 있거나, 없는 방향을 `down`으로 바꾸거나, 다른 방향 이미지를 좌우 반전하지 않는다.

### 이동 연출 추가 시

1. `battle_walk/<direction>`
2. `walk/<direction>`
3. `battle_idle/<direction>`

### 공격 연출 추가 시

1. `battle_attack/<direction>`
2. `attack/<direction>`
3. `battle_idle/<direction>`

리소스 오류가 있으면 전투 시작 전에 정확한 캐릭터 ID, 상태, 방향을 포함해 실패시킨다.

애니메이션 탐색은 `Character::animation()`의 실패를 예외 기반 분기로 반복 사용하지 말고, 다음 중 하나로 구현한다.

- `Character`에 `findAnimation(state, direction) -> const Animation*` 같은 비예외 조회 추가
- 또는 전투 전용 resolver가 공개된 `animations` 맵을 안전하게 조회

최종 선택 결과는 유닛의 포즈가 바뀌기 전까지 재사용한다.

## 렌더링 좌표와 앵커

논리 셀 `(x, y)`의 화면 기준점은 다음과 같다.

```text
screenX = origin.x + (x + 0.5) * tileSize
screenY = origin.y + (y + 0.5) * tileSize
```

스프라이트 origin은 캐릭터 JSON의 `anchor.x`, `anchor.y`를 그대로 적용한다. 프레임 크기는 캐릭터 정의에 선언된 값을 사용하고, `frameIndex`에 따라 가로 방향 texture rect를 선택한다.

`fps == 0`이거나 프레임이 1장인 대기 포즈도 정상이다. 이 경우 `animationFrame`은 항상 프레임 `0`을 반환해야 한다. `fps`로 나누거나 모듈로 연산해 NaN/예외가 나지 않게 한다.

캐릭터를 타일 크기에 맞춰 무조건 축소하지 않는다. 현재 64×64 캐릭터가 48px 타일 위로 솟는 표현을 유지한다. 향후 맵별 배율이 필요하면 전투 맵 데이터에 별도 `unitScale`을 추가하며, 이번 구현에서는 암묵적인 자동 배율을 넣지 않는다.

## 유닛 렌더링 순서

한 프레임은 다음 순서로 그린다.

1. 전투 맵 타일
2. 장애물 표시
3. 이동 가능/공격 가능 오버레이
4. 유닛 아래의 진영 링과 선택 링
5. 실제 캐릭터 스프라이트
6. HP 바 및 필요한 상태 표시
7. 커서와 전투 UI

유닛 목록은 다음 키로 안정 정렬한다.

```text
(visualY, visualX, BattleUnitId)
```

1차에서는 `visualX/Y`를 논리 셀과 동기화한다. 이동 보간이 추가되면 보간 좌표를 정렬 키로 사용한다. 벡터 저장 순서나 팀 순서로 그리지 않는다.

## 상태 표현

### 진영과 선택

- 아군: 발밑의 얇은 파란 링
- 적군: 발밑의 얇은 빨간 링
- 선택된 유닛: 진영 링 바깥에 밝은 선택 링 또는 완만한 펄스
- 원은 캐릭터 본체가 아니라 발밑 표식으로만 사용한다.

링은 캐릭터보다 먼저 그려야 한다. 크기는 `tileSize`를 기준으로 계산해 캐릭터 리소스 크기에 흔들리지 않게 한다.

### 행동 완료

`UnitTurnState::Acted`인 유닛은 스프라이트 RGB/알파를 약간 낮춘다. 완전히 회색으로 만들어 적·아군 식별이 어려워지지 않게 한다. `Moved`는 아직 공격 또는 대기가 가능하므로 완료 명암을 적용하지 않는다.

### HP

기존처럼 캐릭터 중앙에 숫자를 겹치지 않는다.

- 작은 배경 바와 현재 HP 비율 바를 캐릭터 머리 위 또는 셀 하단에 표시한다.
- `maxHp <= 0`이면 데이터 오류로 처리한다.
- 최소 1픽셀 이상 보이도록 클램프하되 HP 0은 빈 바로 표시한다.
- 정확한 수치는 선택 유닛 UI에서 보여 주고, 맵 위에는 비율만 표시하는 것을 기본으로 한다.

## 제안 구조

```text
Game
 └─ BattleScene
     ├─ BattleCharacterAssets
     ├─ BattleController
     │   ├─ BattleSession
     │   └─ BattlePresentation
     └─ BattleRenderer
```

### `BattleScene`

전투 기능의 외부 진입점이자 구성 루트다. `Game`은 전투 내부 객체를 각각 소유하거나 연결하지 않고 `BattleScene`만 사용한다.

```cpp
class BattleScene
{
public:
    explicit BattleScene(CharacterManager& characters);

    void startEncounter(
        const std::vector<BattleParticipant>& allies,
        const std::vector<BattleParticipant>& enemies);
    void update(float deltaSeconds, KeyManager& keys);
    void draw(sf::RenderTarget& target, const sf::Font* font,
        float tileSize, sf::Vector2f origin);
    void leave();

    bool active() const noexcept;
    BattleController::Outcome outcome() const noexcept;
    const std::vector<std::string>& encounterEnemyInstanceIds() const noexcept;

private:
    BattleCharacterAssets assets_;
    BattleController controller_;
    BattleRenderer renderer_;
};
```

멤버 선언과 초기화 순서는 반드시 의존 순서를 따른다.

```cpp
BattleScene::BattleScene(CharacterManager& characters)
    : assets_(characters)
    , controller_(assets_)
    , renderer_(assets_)
{
}
```

`BattleScene::draw()`은 Renderer에 Controller와 Presentation의 읽기 전용 상태를 전달한다. Scene은 상태를 직접 그리거나 전투 규칙을 처리하지 않는다.

`Game`의 기존 `BattleController battle_`, `BattleRenderer battleRenderer_`는 `BattleScene battle_` 하나로 교체한다. `startContactBattle`, 메인 update/draw 분기, `returnFromBattle`은 Scene의 공개 API만 호출한다.

### `BattleController`

입력과 규칙 진행을 담당한다. `BattleSession`과 `BattlePresentation`을 소유하되 `BattleCharacterAssets`와 `BattleRenderer`는 소유하지 않는다.

```cpp
explicit BattleController(BattleCharacterAssets& assets);
const BattlePresentation& presentation() const noexcept;
```

Controller는 전투 시작 시 Session 생성 후 Presentation 초기화를 요청하고, 매 프레임 Presentation을 갱신하며, 전투 종료 시 정리한다. 그리기 함수와 SFML 텍스처를 갖지 않는다.

### `BattlePresentation`

규칙(`BattleSession`)·입력(`BattleController`)과 그리기(`BattleRenderer`) 사이에 둔다. 다음을 소유·수행한다.

- 유닛 ID별 `BattleUnitVisualState` 저장소
- 전투 시작 시 초기화와 캐릭터 ID·포즈·방향의 **의미 검증**
- 매 프레임 `elapsed` 갱신
- 규칙 셀/방향과 화면 상태 동기화 (1차: 즉시 맞춤)
- 전투 종료·`leave()` 시 화면 상태 정리

`BattleController::startEncounter`에서 맵·유닛 생성이 끝난 뒤 `BattlePresentation`을 초기화한다. Presentation은 캐릭터 ID, `battle_idle` 상태와 네 방향 항목 같은 의미적 계약을 `BattleCharacterAssets`를 통해 검증한다. `BattleRenderer`는 검증이 끝난 visual 상태와 세션을 읽어 그리기만 한다.

### `BattleUnitVisualState`

```cpp
struct BattleUnitVisualState
{
    BattleUnitId unitId = 0;
    std::string pose = "battle_idle";
    std::string direction = "down";
    float elapsed = 0.f;
    float visualX = 0.f;
    float visualY = 0.f;
    float alpha = 255.f;
    bool visible = true;
};
```

이 구조에는 `sf::Sprite`, `sf::Texture`, `sf::Vector2f`를 넣지 않는다. 전투 규칙·제어 계층이 SFML에 의존하지 않도록 단순 값만 둔다.

1차부터 이 구조를 둔다. 단계 1에서 원만 바꾸고 단계 2에서 visual state를 나중에 추가하지 않는다. 전투 시작 시 각 유닛의 셀과 방향으로 초기화하고, 매 프레임 `elapsed`만 증가시킨다. 규칙 셀·방향이 바뀌면(이동·공격 직후 포함) 연출 큐가 없는 1차에서는 즉시 `visualX/Y`·`direction`을 논리 값에 맞춘다.

### `BattleCharacterAssets`

`CharacterManager&`를 받아 전투 캐릭터 정의와 그래픽 리소스를 한곳에서 관리한다. `BattleScene`이 소유하고 Controller/Presentation과 Renderer가 같은 인스턴스를 참조한다.

- `actorDefinitionId`로 불변 캐릭터 정의 조회
- `battle_idle` 등 전투 포즈 해석
- 프레임 크기와 텍스처 경로 제공
- 전투 시작 시 필요한 방향/포즈 존재 여부 조회
- 이미지 파일 로드, SFML 텍스처 캐시
- 이미지 폭 `frameWidth * frames`와 높이 `frameHeight` 검증

의미 검증과 이미지 검증의 책임은 다음처럼 나눈다.

```text
BattlePresentation
  캐릭터 ID, 포즈, 방향, visual 상태 초기화 검증

BattleCharacterAssets
  파일 존재, 이미지 로드, 실제 크기, 텍스처 캐시 검증
```

`BattlePresentation`에는 `sf::Texture`, `sf::Image`, `sf::Sprite`를 넣지 않는다. `BattleCharacterAssets`는 화면 리소스 계층이므로 SFML 텍스처를 사용할 수 있다.

캐릭터 정의의 `state`, `direction`, `elapsed`를 변경하지 않는다. 프레임은 다음처럼 계산한다.

```cpp
const Animation& animation = resolvedAnimation(...);
const int frame = animationFrame(animation, visual.elapsed);
```

### `BattleRenderer`

`BattleCharacterAssets`를 참조하고 Controller/Presentation 상태를 읽어서 출력만 한다.

```cpp
explicit BattleRenderer(BattleCharacterAssets& assets);
```

Renderer는 텍스처를 직접 다시 로드하거나 별도 캐시를 만들지 않는다. `BattleCharacterAssets`가 반환한 검증된 텍스처와 애니메이션 정보를 사용한다. HP·위치·포즈·시간을 변경하지 않는다.

## 전투 시작 시 초기화와 검증

`BattleScene::startEncounter`가 Controller로 전투 시작을 위임한다. `BattleController::startEncounter`에서 맵과 유닛 생성이 끝난 뒤 `BattlePresentation`이 화면 상태를 초기화하고 `BattleCharacterAssets`를 통해 검증한다.

각 유닛에 대해 다음을 검증한다.

1. `actorDefinitionId`가 비어 있지 않다.
2. 해당 캐릭터 정의가 존재한다.
3. `up`, `down`, `left`, `right` 네 방향 모두 `battle_idle` 애니메이션 항목이 있다. 여러 방향이 같은 이미지 파일을 참조하는 것은 허용한다.
4. 각 방향의 이미지 파일이 존재하고 로드된다.
5. 각 방향 이미지 폭은 `frameWidth * frames`, 높이는 `frameHeight`와 일치한다.
6. 앵커가 유한한 값이며 프레임에서 터무니없이 벗어나지 않는다.
7. 현재 유닛 방향의 `battle_idle`로 visual 상태를 초기화할 수 있다.

검증 실패는 전투 도중 조용히 원으로 대체하지 않는다. 어떤 유닛과 파일이 문제인지 포함한 명확한 오류를 남긴다. 개발 편의를 위한 마젠타 오류 스프라이트를 쓰려면 디버그 전용 옵션으로만 제공한다.

전투 종료 또는 `BattleScene::leave()` 시 Controller가 `BattlePresentation`의 화면 상태를 모두 비운다. `BattleCharacterAssets`의 텍스처 캐시는 Scene이 살아 있는 동안 다음 전투에서도 재사용한다.

## 후속 애니메이션 설계

현재 명령은 규칙 상태를 즉시 확정한 뒤 고정 시간만 기다린다. 실제 연출을 붙일 때도 이 결정론은 유지하고, `CommandResult.events`를 화면 연출 큐로 변환한다.

### 이동 이벤트 확장

현재 `Moved` 이벤트는 목적지만 있어 자연스러운 이동을 재생할 수 없다. 다음 중 경로 전체를 이벤트에 보존하는 방식을 사용한다.

```cpp
struct BattleEvent
{
    // 기존 필드
    std::vector<Cell> path;
};
```

- `BattleSession::executeMove`가 이미 계산한 `path`를 `Moved` 이벤트에 넣는다.
- 화면 상태는 각 경로 구간을 약 `0.10~0.14초`에 보간한다.
- 구간 델타로 방향을 갱신하고 `battle_walk` 폴백을 사용한다.
- 마지막 칸에 도착하면 `battle_idle`로 돌아간다.
- 프레임 드롭 시 여러 구간을 한 번에 넘길 수 있도록 남은 시간을 반복 소비한다.
- 논리 점유와 판정은 이미 목적지에 확정되어 있으며 입력은 연출 종료까지 잠근다.

플레이어의 `PendingTurn::selectedPath`에만 의존하지 않는다. 적 AI 이동도 동일한 이벤트 경로가 필요하다.

1차에서는 이 보간을 구현하지 않는다. 이동 직후 스프라이트가 목적지에 바로 나타나는 것을 허용한다.

### 공격·피격·퇴장

이벤트 큐는 순서대로 재생한다.

1. 공격자의 방향을 목표 쪽으로 설정
2. `battle_attack` 재생
3. 타격 시점에 `Damaged` 이벤트를 시각화
4. 대상 짧은 점멸/흔들림
5. `Defeated`면 페이드 후 숨김
6. 생존자는 대기 포즈로 복귀

현재 세션은 패배 유닛을 즉시 `Defeated`로 만들고 보드에서 제거한다. 렌더러가 단순히 패배 유닛을 건너뛰면 퇴장 연출이 불가능하므로, 화면 상태의 `visible`이 false가 될 때까지 스프라이트를 유지한다.

활 고블린의 `battle_attack` 이미지는 공격 포즈에만 사용한다. 사거리 판정과 화살 투사체는 별도 규칙/이벤트 작업이다. 투사체를 추가할 때는 공격 이벤트에 `attackKind` 또는 시각 효과 ID를 명시하며 캐릭터 ID 문자열로 추측하지 않는다.

### 고정 타이머 제거

후속 단계에서 `BattleController::animTimer_ = 0.25f`는 연출 큐가 끝났는지를 기준으로 교체한다.

```text
명령 실행 → 이벤트를 연출 큐로 변환 → 큐 재생 → 큐가 비면 finishAnimating()
```

`EnemyThinking` 지연은 연출 큐와 별개로 유지할 수 있다.

## 구현 순서

### 단계 1: 표시 + 화면 상태 (이번 범위)

1. 비예외 애니메이션 조회 API 추가
2. `BattleCharacterAssets`와 텍스처 캐시·크기 검증 추가
3. `BattlePresentation`과 `BattleUnitVisualState` 저장소 추가
4. `BattleController`가 Presentation을 소유하고 Assets를 참조하도록 연결
5. `BattleRenderer`가 Assets만 참조하도록 변경
6. `BattleScene`을 추가해 Assets, Controller, Renderer를 의존 순서대로 소유
7. `Game`의 기존 Controller/Renderer 멤버를 Scene 하나로 교체
8. 전투 시작/종료 생명주기, 네 방향 `battle_idle` 검증
9. 유닛별 대기 애니메이션의 frame 계산 (`fps == 0` 포함)
10. 앵커 적용 및 Y 정렬
11. 기존 본체 원을 제거하고 링/HP 바로 교체
12. 규칙 셀 변경 시 visual 좌표·방향 즉시 동기화 (이동 스냅 허용)

### 단계 2: 이벤트 기반 연출 (후속)

1. `Moved` 이벤트에 경로 보존
2. 이동 보간과 걷기 포즈
3. 공격 방향과 공격 포즈
4. 피격 점멸, HP 바 변화, 패배 페이드
5. 고정 애니메이션 타이머를 큐 완료 조건으로 교체

## 테스트 항목

### 단위 테스트

- 네 방향 `battle_idle`이 모두 있으면 검증이 통과한다.
- `battle_idle`이 한 방향이라도 없으면 캐릭터 ID·상태·방향이 포함된 오류가 발생한다.
- 필드 `idle`만 있고 `battle_idle`이 없으면 전투 시작 검증이 실패한다.
- `fps == 0` 또는 프레임 1장인 애니메이션에서 `animationFrame`은 항상 `0`이다.
- `fps > 0`이고 여러 프레임이면 loop/non-loop 계산이 정확하다.
- 동일한 캐릭터 정의를 쓰는 두 유닛의 elapsed와 방향이 독립적이다.
- Y 정렬 키가 같을 때 유닛 ID로 결과가 고정된다.
- HP 비율이 0~1 범위로 클램프된다.

### 통합 확인

- 전투 맵 진입 시 아군과 훈련용 고블린이 원이 아닌 실제 이미지로 보인다.
- 필드 파티 전원이 네 방향 `battle_idle`로 전투 시작 검증을 통과하고 스프라이트로 표시된다.
- 활 고블린도 자신의 `actorDefinitionId` 이미지로 보인다.
- 네 방향에서 올바른 프레임/방향을 사용한다.
- 같은 종류 고블린 여러 마리가 서로 프레임 상태를 공유하지 않는다.
- 64×64 스프라이트가 겹쳐도 아래쪽 유닛이 앞에 그려진다.
- 선택 링, 이동/공격 범위, HP 바가 캐릭터를 심하게 가리지 않는다.
- 행동 완료 유닛만 약하게 어두워진다.
- 이동 직후 스프라이트가 목적지에 바로 붙는다 (1차에서 보간 없음이 정상).
- 전투 종료 후 필드 캐릭터의 상태나 프레임이 변하지 않는다.
- 기존 맵 풀 선택, 장애물, 이동 판정, 승패 판정 테스트가 그대로 통과한다.

## 완료 기준

- `BattleRenderer`의 유닛 본체용 색상 원이 실제 캐릭터 스프라이트로 교체된다.
- `Game`은 전투 내부 객체 대신 `BattleScene` 하나만 소유하고 사용한다.
- `BattleScene`은 `BattleCharacterAssets`, `BattleController`, `BattleRenderer`를 의존 순서대로 소유한다.
- `BattleController`는 `BattleSession`과 `BattlePresentation`을 소유하지만 Renderer를 소유하지 않는다.
- `BattlePresentation`은 화면 상태와 의미 검증을, `BattleCharacterAssets`는 이미지 로드·크기 검증·텍스처 캐시를 담당한다.
- `BattleRenderer`는 상태를 읽어 그리기만 한다.
- 캐릭터는 `BattleUnit::actorDefinitionId`와 `direction`을 사용한다.
- 전투 참가 캐릭터는 네 방향 `battle_idle`이 필수이며 필드 `idle` 폴백에 의존하지 않는다.
- 앵커, 프레임(`fps == 0` 포함), 반복 재생, Y 정렬이 적용된다.
- 동일 정의의 여러 유닛이 독립적으로 표현된다.
- 진영·선택·행동 완료·HP 정보가 스프라이트와 분리되어 읽기 쉽다.
- 전투 규칙 계층에 SFML 의존성이 추가되지 않는다.
- `Game`의 전투 진입·update·draw·종료 경로가 모두 `BattleScene` 공개 API를 통해 정상 동작한다.
- 이후 이동/공격 연출이 `CommandResult.events` 기반으로 확장 가능한 구조다.

## 금지 사항

- 캐릭터 정의 객체의 `state`, `direction`, `elapsed`를 여러 전투 유닛이 공유하게 만들지 않는다.
- 캐릭터 ID별 `if/else`로 이미지나 전투 사거리를 하드코딩하지 않는다.
- 없는 방향을 무조건 `down`으로 대체하지 않는다.
- 대기 포즈를 필드 `idle`로 조용히 폴백하지 않는다.
- 유닛 벡터 순서 그대로 렌더링하지 않는다.
- 텍스처를 매 프레임 다시 로드하지 않는다.
- 캐릭터를 타일 크기에 자동으로 강제 축소하지 않는다.
- 리소스 오류를 기존 색상 원으로 조용히 숨기지 않는다.
- `BattleRenderer`에서 전투 시작 검증이나 HP·위치 같은 전투 규칙 값을 변경하지 않는다.
- `BattleController`가 `BattleCharacterAssets` 또는 `BattleRenderer`를 소유하지 않는다.
- `BattleRenderer`가 별도의 캐릭터 텍스처 캐시를 중복 소유하지 않는다.

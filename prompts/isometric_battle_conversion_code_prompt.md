# 대각선 쿼터뷰 전투 시스템 전환 코드 구현 프롬프트

## 목표

현재 정사각형 탑다운 방식의 전투 화면을 고정 카메라 기반의 대각선 쿼터뷰 전투 화면으로 전환한다.

- 논리 전투 보드는 기존 `Cell{x, y}` 사각 격자와 상하좌우 4방향 이동을 유지한다.
- 화면에 표시할 때만 다이아몬드 타일 좌표로 투영한다.
- 셀별 높이, 절벽 측면과 방향성 경사를 지원한다.
- 캐릭터 전투 이미지는 전면 대각선·후면 대각선 원본 두 방향과 수평 반전으로 네 방향을 표현한다.
- 필드 시스템과 필드 캐릭터 리소스는 변경하지 않는다.
- 기존 전투 리소스를 복구 가능하게 백업한 뒤 단계적으로 교체한다.

특정 게임의 이미지나 코드를 복제하지 않는다. 대각선 SRPG의 좌표계와 전술적 높이 표현만 구현한다.

## 현재 코드 기준

- 전투 구성 루트: `src/battle/BattleScene.*`
- 규칙과 입력: `BattleController`, `BattleSession`, `BattleBoard`
- 화면 상태: `BattlePresentation`, `BattleUnitVisualState`
- 캐릭터 텍스처: `BattleCharacterAssets`
- 렌더링: `BattleRenderer`
- 맵 로드: `BattleMapPool`, `BattleMapDefinition`, `BattleTileCatalog`
- 경로 탐색: `BattlePathfinder`
- 현재 `BattleCell`에는 `elevation` 필드가 있지만 맵 JSON에서 채우지 않는다.
- 현재 `BattleRenderer`는 `origin + cell * tileSize`로 정사각형 타일, 오버레이, 커서와 캐릭터를 그린다.
- 현재 유닛 방향은 규칙 계층에서 `up`, `down`, `left`, `right` 문자열로 저장한다.
- 현재 전투 맵은 `plain_01`, `forest_01`, `corridor_01` 세 개다.
- 현재 `Game`은 `BattleScene::draw(..., tileSize, origin)`을 호출한다.

## 범위

### 이번 구현에 포함

1. 기존 전투 리소스 백업
2. 대각선 투영/역투영 유틸리티
3. 전투 화면 bounds와 중앙 배치
4. 다이아몬드 바닥 타일 렌더링
5. 다이아몬드 이동·공격 오버레이와 커서
6. 셀별 elevation 로드와 `BattleBoard` 반영
7. 화면 앞쪽 두 면의 절벽 반복 렌더링
8. 방향성 경사 데이터와 경사 연결 이동
9. 높이와 투영 좌표를 고려한 안정적인 draw order
10. 논리 4방향에서 전투용 대각선 2원본+반전으로의 매핑
11. 기존 전투 규칙·맵 풀·스폰·승패 기능 보존
12. 투영, 맵 검증, 높이 이동과 렌더 정렬 테스트

### 이번 구현에서 제외

- 카메라 회전
- 8방향 논리 이동
- 점프, 비행과 낙하 피해
- 배후 공격과 고저 명중 보정
- 복잡한 자동 지형 연결
- 여러 층이 겹치는 동굴/다리
- 마우스 클릭 이동
- 필드 맵의 대각선 전환

## 절대 원칙

1. 대각선 화면 때문에 `BattleSession`의 논리 좌표계를 바꾸지 않는다.
2. `BattleAI`, 타기팅과 승패 판정은 화면 좌표를 사용하지 않는다.
3. 전투 규칙 계층에 SFML 타입을 추가하지 않는다.
4. `BattleRenderer`는 규칙 상태를 변경하지 않는다.
5. 높이 이동 가능 여부는 Renderer가 아니라 Board/Pathfinder가 판단한다.
6. 필드용 `idle`, `walk`와 필드 Renderer는 변경하지 않는다.
7. 기존 리소스를 바로 삭제하거나 이동하지 않는다. 백업 복사와 새 리소스 검증 후 활성 경로를 교체한다.
8. 방향별 복제 이미지를 불필요하게 저장하지 않고 전투 Renderer의 수평 반전을 지원한다.
9. 알 수 없는 JSON 키, 크기 불일치, 잘못된 높이·경사 데이터는 로드 시 즉시 거부한다.

## 1. 기존 리소스 백업

코드 변경 전에 다음 백업을 만든다.

```text
resources/backup/orthogonal_battle_20261210/
  battles/
    map_pool.json
    map_pool_preview.png
    maps/
  characters/
    00000001/
      battle_idle/
    00000005/
      battle_idle/
      battle_attack/
      battle_hurt/
    00000006/
      battle/
  sampleImages/
  manifest.md
```

규칙:

- 원본은 **복사**하고 활성 경로에서 이동·삭제하지 않는다.
- 존재하는 항목만 복사하되 누락 항목을 오류처럼 꾸며 만들지 않는다.
- `manifest.md`에 백업 날짜, 원본 경로, 파일 수, 전환 목적을 기록한다.
- 필드 전용 `idle`, `walk`는 전환 대상이 아니므로 백업 범위에서 제외해도 된다.
- 백업 폴더를 런타임 리소스 검색 대상으로 포함하지 않는다.
- 코드 변경은 Git으로 추적하고 `resources/backup`에는 소스 코드 복사본을 만들지 않는다.

## 2. 대각선 좌표 체계

기본 투영 규격을 하나의 값 객체로 정의한다.

```cpp
struct BattleViewMetrics
{
    float tileWidth = 64.f;
    float tileHeight = 32.f;
    float elevationStep = 16.f;
};
```

초기값은 위 값으로 하되 Renderer 곳곳에 숫자를 하드코딩하지 않는다.

논리 셀 중심의 화면 투영:

```cpp
screenX = origin.x + (cellX - cellY) * tileWidth * 0.5f;
screenY = origin.y + (cellX + cellY) * tileHeight * 0.5f
        - elevation * elevationStep;
```

`origin`은 `(0, 0)` 셀의 다이아몬드 윗면 중심이다. 캐릭터 발 앵커, 커서와 오버레이도 같은 셀 중심을 사용한다.

다음 전용 타입/함수를 `BattleProjection.*`에 둔다.

```cpp
struct ProjectedPoint
{
    float x = 0.f;
    float y = 0.f;
};

class BattleProjection
{
public:
    explicit BattleProjection(BattleViewMetrics metrics);

    ProjectedPoint project(float cellX, float cellY, float elevation = 0.f) const;
    std::pair<float, float> unproject(float screenX, float screenY,
        float elevation = 0.f) const;
    sf::FloatRect boardBounds(const BattleMapDefinition& map) const;
};
```

SFML 의존성을 더 줄이려면 `boardBounds`도 프로젝트의 단순 Rect 타입을 사용해도 된다. `BattleProjection`이 SFML을 사용한다면 화면 계층 폴더에 두고 규칙 계층에서 참조하지 않는다.

역투영은 우선 테스트와 향후 마우스 선택을 위해 구현한다. 셀 선택 시에는 실수 좌표를 단순 반올림하지 말고 다이아몬드 내부 포함 여부를 검사하는 별도 helper를 제공한다.

## 3. 화면 bounds와 중앙 배치

현재 `Game`이 `board.width * tileSize`로 전투 화면 크기를 계산하는 코드를 제거한다.

`BattleScene` 또는 `BattleRenderer`가 다음을 계산해 외부에 제공한다.

```cpp
sf::FloatRect BattleScene::viewBounds(const BattleViewMetrics& metrics) const;
```

bounds에는 다음을 포함한다.

- 모든 바닥 다이아몬드
- 최고 elevation만큼 위로 올라간 영역
- 최저 셀 아래로 내려오는 절벽 측면
- 64×64 캐릭터가 타일 위로 돌출되는 여백
- 전투 상태 UI를 위한 아래쪽 여백은 별도 계산

`Game`은 이 bounds를 이용해 전투 화면을 현재 창의 필드 영역 중앙에 배치한다. 맵 폭·높이가 달라도 중앙이 흔들리지 않아야 한다.

## 4. 맵 데이터 확장

`BattleMapDefinition`에 다음 데이터를 추가한다.

```cpp
struct BattleSlope
{
    Cell cell;
    std::string direction; // up, down, left, right: 논리 보드 방향
};

struct BattleMapDefinition
{
    // 기존 필드
    std::vector<std::vector<int>> elevations;
    std::vector<BattleSlope> slopes;
};
```

맵 JSON 예:

```json
{
  "version": 2,
  "id": "plain_01",
  "size": [8, 8],
  "tiles": [
    ["grass", "grass", "stone"],
    ["grass", "slope_ne", "stone"]
  ],
  "elevations": [
    [0, 0, 1],
    [0, 0, 1]
  ],
  "slopes": [
    { "cell": [1, 1], "direction": "right" }
  ]
}
```

`elevations[y][x]`가 해당 셀 윗면의 높이다.

검증:

- `elevations` 행·열 수가 맵 크기와 정확히 일치해야 한다.
- elevation은 초기 구현에서 `0..8` 범위만 허용한다.
- slope 셀은 맵 내부이며 blocked 셀이 아니어야 한다.
- slope direction은 논리 방향 `up/down/left/right`만 허용한다.
- 경사가 가리키는 인접 셀이 맵 내부여야 한다.
- 경사 양 끝의 높이 차이는 정확히 `1`이어야 한다.
- 같은 셀에 경사를 중복 선언할 수 없다.
- 버전 1 맵을 지원한다면 elevation을 전부 0으로 취급하고 slopes는 빈 배열로 마이그레이션한다.
- 장기적으로 버전 2만 사용할 계획이면 명시적인 변환 후 버전 1을 거부해도 되지만 테스트와 기존 맵 세 개의 전환을 함께 완료한다.

## 5. Board와 경로 탐색 높이 규칙

`BattleSession::makeEncounter`가 맵 elevation을 `BattleBoard`의 각 `BattleCell::elevation`에 복사한다.

높이 이동 규칙의 진실의 원천을 Board 또는 별도 `BattleTraversal`에 둔다.

```cpp
bool BattleBoard::canTraverse(Cell from, Cell to) const;
int BattleBoard::traversalCost(Cell from, Cell to) const;
```

초기 규칙:

1. 인접한 상하좌우 셀만 검사한다.
2. 동일 높이는 기존 moveCost로 이동 가능하다.
3. 높이가 다르면 일반 경계는 절벽으로 취급해 이동 불가다.
4. 높이 차이가 정확히 1이고 slope가 두 셀을 올바른 방향으로 연결할 때만 양방향 이동 가능하다.
5. 높이 차이 2 이상은 이번 구현에서 항상 이동 불가다.
6. 경사 진입에 추가 비용을 줄 경우 맵 데이터 또는 명시적 상수로 정의하고, Renderer에서 결정하지 않는다.

`BattlePathfinder::reachable`이 단순 `enterable` 검사뿐 아니라 `canTraverse(current, next)`를 사용하도록 변경한다.

스폰 연결 검증도 높이와 경사를 포함한 동일 이동 규칙을 사용한다. 로더에 별도의 단순 BFS 규칙을 복제하지 말고 공용 검증 helper를 사용한다.

## 6. 타일과 절벽 리소스 계약

대각선 바닥 타일은 기본적으로 `64×32` 투명 PNG를 사용한다.

```text
resources/battles_iso/
  tile_catalog.json
  tiles/
    grass_top.png
    dirt_top.png
    stone_top.png
    water_top.png
    cliff_front_left.png
    cliff_front_right.png
    slope_front_left.png
    slope_back_left.png
```

실제 활성 경로 이름은 기존 `resources/battles`를 유지해도 되지만 전환 중에는 별도 경로에서 검증한 뒤 교체한다.

절벽 측면은 높이 한 단에 해당하는 조각으로 만들고 높이 차이만큼 반복 렌더링한다. 모든 높이 조합을 별도 이미지로 만들지 않는다.

화면에서 보이는 앞쪽 두 면만 기본 렌더링한다.

- 논리 `+x` 쪽 경계: 화면 우하단 측면
- 논리 `+y` 쪽 경계: 화면 좌하단 측면

타일 카탈로그는 바닥 이미지와 절벽/경사 보조 이미지를 구분해 로드한다. 누락된 보조 이미지에 대해 조용히 정사각형 타일로 폴백하지 않는다.

리소스 제작 전 코드 테스트를 위해 procedural diamond `sf::ConvexShape`를 사용할 수 있지만, 디버그 전용 경로로 제한하고 최종 리소스 누락을 숨기지 않는다.

## 7. Renderer 구조

`BattleRenderer`에서 모든 요소를 즉시 그리지 말고 먼저 draw command 목록을 수집한 뒤 안정 정렬한다.

예:

```cpp
enum class BattleDrawLayer
{
    CliffFace,
    TileTop,
    GroundOverlay,
    GroundMarker,
    Unit,
    Effect,
    Ui
};

struct BattleDrawItem
{
    float depth = 0.f;
    BattleDrawLayer layer = BattleDrawLayer::TileTop;
    int stableId = 0;
    // draw payload
};
```

정렬 기준은 화면상의 발/바닥 기준 Y를 우선한다.

```text
projectedBaseY
→ layer
→ projectedX
→ stableId
```

단순히 elevation이 높은 항목을 무조건 마지막에 그리지 않는다. 앞쪽 낮은 셀이 뒤쪽 높은 셀을 가릴 수 있으므로 최종 화면 depth를 기준으로 한다.

한 셀의 기본 렌더 순서:

```text
절벽 측면 조각
→ 바닥 윗면
→ 이동/공격 오버레이
→ 진영·선택 링
→ 유닛
→ 효과
```

커서가 항상 유닛 위에 떠야 하는지 바닥에 붙어야 하는지 명시한다. 기본은 바닥 다이아몬드 외곽선으로 유닛보다 먼저 그린다.

## 8. 다이아몬드 오버레이와 커서

정사각형 `sf::RectangleShape`를 제거하고 4점 다이아몬드를 사용한다.

```cpp
sf::ConvexShape diamond(4);
diamond.setPoint(0, { 0.f, -tileHeight * 0.5f });
diamond.setPoint(1, { tileWidth * 0.5f, 0.f });
diamond.setPoint(2, { 0.f, tileHeight * 0.5f });
diamond.setPoint(3, { -tileWidth * 0.5f, 0.f });
```

적용 대상:

- 이동 가능 영역
- 공격 대상/범위
- 선택 셀
- 키보드 커서
- blocked 디버그 표시

오버레이 중심 Y에도 elevation 투영을 적용한다. 높은 셀의 오버레이가 낮은 지형 위에 떠 있거나 절벽 뒤에 묻히지 않아야 한다.

## 9. 캐릭터 대각선 방향과 반전

논리 방향 문자열은 기존 규칙 호환성을 위해 유지한다.

투영식 기준 매핑:

| 논리 방향 | 화면 이동 | 전투 이미지 | 반전 |
|---|---|---|---:|
| `down` (`+y`) | 좌하 | `front` | false |
| `right` (`+x`) | 우하 | `front` | true |
| `left` (`-x`) | 좌상 | `back` | false |
| `up` (`-y`) | 우상 | `back` | true |

캐릭터 전투 JSON의 권장 구조:

```json
"battle_idle": {
  "front": { "image": "sprites/battle_iso/idle/front.png", "frames": 4, "fps": 4, "loop": true },
  "back": { "image": "sprites/battle_iso/idle/back.png", "frames": 4, "fps": 4, "loop": true }
}
```

동일한 구조를 `battle_attack`, `battle_hurt`, 향후 `battle_walk`에 적용한다.

`BattleCharacterAssets`가 다음 결과를 제공한다.

```cpp
struct ResolvedBattleAnimation
{
    const Animation* animation = nullptr;
    bool mirrored = false;
};

ResolvedBattleAnimation resolveAnimation(
    const std::string& actorDefinitionId,
    const std::string& pose,
    const std::string& logicalDirection) const;
```

Renderer는 중앙 앵커를 기준으로 반전한다.

```cpp
sprite.setScale({ resolved.mirrored ? -1.f : 1.f, 1.f });
```

프레임 너비가 64이고 `anchor.x == 32`이면 위치 보정 없이 반전 가능하다. 중앙 앵커가 아닐 경우 `frameWidth - anchor.x`로 반전 앵커를 보정한다.

전투 참가 캐릭터는 각 필수 상태마다 `front`, `back` 원본을 모두 가져야 한다. 필드 `idle` 또는 기존 상하좌우 전투 이미지로 조용히 폴백하지 않는다.

## 10. 캐릭터 화면 위치와 정렬

유닛 위치는 `BattleUnitVisualState::visualX/Y`를 투영하고 해당 셀의 elevation을 적용한다.

```cpp
const auto projected = projection.project(
    visual.visualX,
    visual.visualY,
    interpolatedElevation);
```

1차에서 이동 보간이 없다면 `interpolatedElevation`은 현재 논리 셀 높이다. 이후 경사 이동을 보간할 때 출발·도착 elevation도 함께 보간한다.

캐릭터 정렬 기준은 논리 `visualY`가 아니라 투영된 발 위치다.

```text
projectedFootY
→ projectedX
→ BattleUnitId
```

64×64 스프라이트의 origin은 기존 캐릭터 anchor를 유지한다.

## 11. 절벽과 경사 렌더링

각 셀에 대해 화면 앞쪽 인접 셀의 높이를 비교한다.

```text
현재 elevation 3
+x 인접 elevation 1
→ 우하단 절벽 측면 2단

현재 elevation 2
+y 인접 elevation 0
→ 좌하단 절벽 측면 2단
```

맵 바깥쪽은 기준 높이 0으로 취급할지, 외곽 절벽을 숨길지 맵 옵션으로 명시한다. 기본은 바깥 높이 0으로 보고 외곽 절벽을 표시한다.

경사 셀은 방향에 맞는 경사 윗면 이미지를 사용한다. 반대 대각선 방향은 수평 반전으로 표현할 수 있다. 경사 이미지는 이동 가능 여부를 결정하지 않으며 맵의 slope 데이터와 항상 일치해야 한다.

## 12. 단계별 구현 순서

### 단계 A: 안전장치와 투영

1. 전투 리소스를 `resources/backup/orthogonal_battle_20261210`에 복사
2. 백업 manifest 작성 및 파일 수 확인
3. `BattleViewMetrics`, `BattleProjection` 추가
4. projection/unprojection 단위 테스트
5. board bounds 계산과 Game 중앙 배치 변경

### 단계 B: 평면 대각선 전투

1. elevation 0인 다이아몬드 바닥 렌더링
2. 다이아몬드 이동·공격 오버레이와 커서
3. 기존 유닛을 투영 위치에 렌더링
4. 투영된 발 위치 기반 정렬
5. 기존 맵 세 개가 평면 대각선으로 정상 동작하는지 검증

### 단계 C: 캐릭터 두 방향+반전

1. `ResolvedBattleAnimation`과 방향 매핑 추가
2. `front`, `back` 리소스 검증
3. 우측 두 방향 런타임 반전
4. 선택·행동 완료 tint, 애니메이션 frame 유지
5. 비대칭 앵커 반전 테스트

### 단계 D: 높이와 절벽

1. map version/elevations 로드
2. Session이 Board elevation을 채우도록 연결
3. 절벽 측면 반복 렌더링
4. 높이를 포함한 draw command 정렬
5. 맵 외곽과 높이 2 이상 테스트

### 단계 E: 경사 이동

1. slope 데이터와 검증 추가
2. `canTraverse`/`traversalCost` 추가
3. Pathfinder와 연결성 검증이 공용 이동 규칙 사용
4. 경사 윗면 렌더링
5. 동일 높이·경사·절벽 이동 테스트

### 단계 F: 리소스 교체와 정리

1. 대각선 타일·캐릭터 리소스 활성 경로 적용
2. 기존 맵 세 개를 version 2로 변환
3. 미사용 정사각 전투 리소스가 backup에 존재하는지 재확인
4. 런타임이 backup 파일을 참조하지 않는지 검사
5. 전체 빌드와 전투 통합 테스트

각 단계는 독립적으로 빌드·테스트 가능해야 한다. 모든 기능을 한 번에 구현한 뒤 처음 빌드하지 않는다.

## 13. 테스트 요구사항

### 투영 테스트

- `(0,0)`, `(1,0)`, `(0,1)`, 맵 모서리 좌표가 예상 화면 위치로 투영된다.
- `unproject(project(cell))`이 허용 오차 안에서 원 좌표를 반환한다.
- elevation 1 증가 시 Y가 정확히 `elevationStep`만큼 감소한다.
- 직사각형 맵에서도 bounds가 모든 타일을 포함한다.

### 맵 로더 테스트

- elevation 배열 크기 불일치 거부
- 음수 및 최대 범위 초과 높이 거부
- 잘못된 slope 방향 거부
- 맵 밖으로 향하는 slope 거부
- 높이 차이가 1이 아닌 slope 거부
- blocked와 slope 중복 거부
- 기존/신규 맵 버전 정책 확인

### 이동 테스트

- 같은 높이 인접 셀 이동 가능
- 일반 경계의 높이 차이 1 이동 불가
- 올바른 slope를 통한 높이 차이 1 양방향 이동 가능
- 높이 차이 2 이상 이동 불가
- Pathfinder reachable 결과가 위 규칙과 일치
- 스폰 연결 검증이 같은 규칙 사용

### 렌더·방향 테스트

- 논리 down/right가 front 원본과 반전 쌍으로 표시
- 논리 left/up이 back 원본과 반전 쌍으로 표시
- 중앙이 아닌 anchor도 반전 후 같은 셀 중심에 고정
- 높은 셀 캐릭터가 elevation만큼 위에 표시
- 앞쪽 낮은 지형과 뒤쪽 높은 유닛이 올바른 순서로 겹침
- 오버레이와 커서가 해당 높이의 윗면에 붙음
- 절벽 측면이 높이 차이만큼 정확히 반복

### 회귀 테스트

- 맵 풀 seed 결정론 유지
- 스폰 순서와 점유 유지
- 이동력과 moveCost 유지
- 공격 대상과 승패 판정 유지
- 전투 종료 후 필드 복귀 유지
- 필드 캐릭터와 필드 맵 렌더링에 변화 없음

## 14. 완료 기준

- 전투 맵이 64×32 다이아몬드 타일의 고정 쿼터뷰로 표시된다.
- 논리 좌표와 전투 규칙은 기존 사각 격자를 유지한다.
- 이동·공격 범위와 커서가 다이아몬드 셀 윗면에 정확히 표시된다.
- elevation이 화면 높이와 Board 데이터에 일관되게 적용된다.
- 절벽 측면이 높이 차이에 따라 반복 표시된다.
- 경사로 연결된 높이 차이 1만 이동할 수 있다.
- 캐릭터는 front/back 두 원본과 런타임 반전으로 네 논리 방향을 표현한다.
- Renderer 정렬이 투영된 발 위치를 사용한다.
- 기존 전투 맵 풀, AI, 경로 탐색, 스폰과 승패 기능이 유지된다.
- 기존 정사각 전투 리소스가 `resources/backup/orthogonal_battle_20261210`에 복구 가능한 형태로 남아 있다.
- 런타임이 backup 경로를 참조하지 않는다.
- 필드 시스템에는 동작 변화가 없다.

## 금지 사항

- 논리 보드를 다이아몬드 배열이나 8방향 격자로 변경하지 않는다.
- 화면 좌표를 BattleSession·AI·타기팅 규칙에 저장하지 않는다.
- elevation을 단순 렌더 장식으로만 두고 Pathfinder와 불일치시키지 않는다.
- 경사 이미지만 보고 이동 가능 여부를 추측하지 않는다.
- 캐릭터 네 방향 PNG를 모두 복제 생성하지 않는다.
- Renderer가 캐릭터 정의의 state/direction/elapsed를 변경하지 않는다.
- 모든 높이 조합의 절벽 이미지를 별도로 만들지 않는다.
- 누락된 대각선 리소스를 기존 정사각 이미지로 조용히 대체하지 않는다.
- 기존 리소스를 백업 검증 전에 삭제·이동·덮어쓰지 않는다.
- `resources/backup`을 리소스 검색·맵 풀·캐릭터 인덱스에 포함하지 않는다.

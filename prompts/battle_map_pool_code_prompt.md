# 전투 맵 풀 코드 구현 프롬프트

## 작업 목표

이미 생성된 `resources/battles/`의 전투 맵 풀을 실제 접촉 전투에 연결한다.

현재 `BattleSession::makeEncounter()`가 만드는 고정 8×8 빈 보드를 제거하고, 접촉 전투를 시작할 때 `map_pool.json`의 `field_encounter` 풀에서 맵 하나를 선택한다. 선택된 맵의 크기, 진입 불가 셀, 이동 비용, 스폰 위치와 타일 이미지를 전투 규칙과 렌더링에 적용한다.

구현 후 다음 흐름이 동작해야 한다.

```text
필드에서 고블린 접촉
  → encounterSeed 생성
  → field_encounter 풀에서 맵 선택
  → 선택된 정의로 새 BattleBoard 구성
  → playerSpawns[0] / enemySpawns[0]에 유닛 배치
  → 실제 필드 타일 이미지로 전투 맵 렌더링
  → 기존 승리·패배·필드 복귀 흐름 유지
```

## 반드시 먼저 확인할 파일

- `prompts/battle_map_pool_prompt.md`: 데이터 규격과 설계 원칙
- `prompts/BATTLE_SYSTEM_DESIGN.md`: 전체 전투 시스템 설계
- `resources/battles/map_pool.json`
- `resources/battles/maps/plain_01/map.json`
- `resources/battles/maps/forest_01/map.json`
- `resources/battles/maps/corridor_01/map.json`
- `src/battle/BattleBoard.*`
- `src/battle/BattleSession.*`
- `src/battle/BattleController.*`
- `src/battle/BattleRenderer.*`
- `src/battle/BattleTypes.hpp`
- `src/Game.*`
- `src/model/MapFile.*`: `projectDirectory()`와 프로젝트 루트 탐색 방식 참고
- `src/manager/MapManger.cpp`: 엄격한 JSON/타일 검증 방식 참고
- `map_tool.vcxproj`, `map_tool.vcxproj.filters`

기존 코드와 리소스의 실제 구조를 확인한 뒤 구현한다. 이 프롬프트의 예시 이름이 실제 코드와 다르면 현재 코드의 명명과 스타일에 맞춘다.

## 현재 상태

- 접촉 전투 진입: `Game::startContactBattle()` → `BattleController::startEncounter()` → `BattleSession::makeEncounter()`.
- `BattleSession::makeEncounter()`는 8×8 보드를 만들고 플레이어 `(2,4)`, 적 `(5,4)`를 하드코딩한다.
- `BattleRenderer`는 `BattleBoard`의 크기만 순회하며 단색 사각형을 그린다.
- `BattleBoard`에는 `enterable`, `moveCost`, `occupant`가 이미 있다.
- 전투 맵 JSON은 필드 타일 카탈로그 `resources/maps/map_info.json`의 숫자 타일 ID를 참조한다.
- 생성된 세 맵과 미리보기는 이미 검증되었다. 맵 JSON을 다른 임시 형식으로 바꾸지 않는다.

## 핵심 설계 원칙

1. `BattleSession`은 파일 경로, JSON, SFML, 맵 풀과 난수 선택을 모른다.
2. `BattleMapPool`은 불변 `BattleMapDefinition`만 캐시한다.
3. 유닛 occupant가 들어가는 `BattleBoard`는 전투마다 새로 만든다. 캐시하거나 공유하지 않는다.
4. 맵 선택은 `BattleController::startEncounter()`에서 수행하고 검증된 정의를 `BattleSession::makeEncounter()`에 전달한다.
5. 렌더링 타일 배열은 `BattleMapDefinition`에 있고, 이동·점유 규칙의 진실은 `BattleBoard`에 있다.
6. 필드 월드 `.map`, `character_placements.json`, `ObjectManager`를 전투 맵 구성에 사용하지 않는다.
7. 잘못된 리소스를 빈 8×8 보드로 조용히 대체하지 않는다. 파일 경로와 이유가 포함된 예외로 즉시 실패한다.

## 추가할 파일

권장 구조:

```text
src/battle/
  BattleMapDefinition.hpp
  BattleTileCatalog.hpp
  BattleTileCatalog.cpp
  BattleMapPool.hpp
  BattleMapPool.cpp
```

새 파일은 반드시 `map_tool.vcxproj`와 `map_tool.vcxproj.filters`에 등록한다.

## 데이터 타입

실제 코드 스타일에 맞춰 다음 의미를 가진 타입을 만든다.

```cpp
struct BattleMoveCost
{
    Cell cell;
    int cost = 1;
};

struct BattleMapDefinition
{
    int version = 1;
    std::string id;
    int width = 0;
    int height = 0;
    std::string tileCatalog;
    int defaultMoveCost = 1;
    std::vector<std::vector<std::string>> tiles;
    std::vector<Cell> blocked;
    std::vector<BattleMoveCost> moveCosts;
    std::vector<Cell> playerSpawns;
    std::vector<Cell> enemySpawns;
    bool requireSpawnConnectivity = true;

    // 맵에서 실제로 사용한 tile id만 보관해도 된다.
    std::map<std::string, std::filesystem::path> tileImages;
};

struct BattleMapSelection
{
    std::shared_ptr<const BattleMapDefinition> definition;
    std::uint64_t encounterSeed = 0;
    std::uint64_t mapSelectionSeed = 0;
    std::uint64_t battleRandomSeed = 0;
};
```

`Cell`은 현재 비교 연산자가 `==`, `!=`만 있으므로 무리하게 `std::set<Cell>`이나 `unordered_map<Cell, ...>`을 쓰지 않는다. 필요하면 로더 내부 전용 좌표 키 또는 `y * width + x` 인덱스를 사용한다.

## BattleTileCatalog

초기 구현은 `tileCatalog == "field"`만 지원한다.

- `projectDirectory() / "maps" / "map_info.json"`을 읽는다.
- 각 타일의 `id`, `image`를 읽고 ID → 정규화된 이미지 경로를 만든다.
- 이미지 경로가 `resources/maps/` 밖으로 나갈 수 없게 canonical/relative 검증을 한다.
- 이미지 파일이 실제로 존재하는지 확인한다.
- 전투 맵이 참조한 모든 타일 ID가 카탈로그에 있어야 한다.
- `MapManger` 인스턴스나 필드의 `TilePictures` 캐시를 사용하지 않는다.
- 타일 이름과 `canEnter`는 전투 규칙에 사용하지 않는다. 전투 이동 규칙은 JSON의 `blocked`, `moveCosts`가 결정한다.
- 알 수 없는 `tileCatalog`는 오류다.

`BattleMapDefinition::tileImages`에는 전투 맵에서 실제 사용한 ID와 이미지 경로만 복사한다.

## BattleMapPool 로드

기본 루트는 다음과 같다.

```cpp
projectDirectory() / "battles"
```

생성자 또는 명시적인 `load()`에서 `map_pool.json`과 참조된 모든 `map.json`을 한 번 로드해 검증하고 불변 정의를 캐시한다.

권장 API:

```cpp
class BattleMapPool
{
public:
    BattleMapPool();

    BattleMapSelection pick(
        const std::string& poolId,
        const std::vector<std::string>& requiredTags,
        std::uint64_t encounterSeed) const;

    BattleMapSelection pickDefault(std::uint64_t encounterSeed) const;
    const BattleMapDefinition& map(const std::string& id) const;
    const std::string& defaultPool() const noexcept;
};
```

정의 수명과 복사 비용을 줄이기 위해 내부 캐시는 `shared_ptr<const BattleMapDefinition>` 또는 안정적인 값 컨테이너를 사용할 수 있다. 외부에 변경 가능한 정의를 노출하지 않는다.

## 엄격한 JSON 검증

프로젝트의 기존 로더처럼 알 수 없는 키를 모두 거부한다. 모든 오류는 파일 경로와 가능한 경우 JSON 필드/배열 인덱스를 포함한다.

### map_pool.json

- 최상위 허용 키: `version`, `defaultPool`, `pools`, `maps`.
- version은 정수 `1`만 허용한다.
- defaultPool은 비어 있지 않고 pools에 존재해야 한다.
- pools와 maps는 비어 있지 않은 object여야 한다.
- pool 허용 키는 `maps`뿐이다.
- 각 풀의 maps는 비어 있지 않은 문자열 배열이다.
- 한 풀 안에서 map ID가 중복되면 오류다.
- 풀의 모든 map ID가 최상위 maps에 존재해야 한다.
- map 항목 허용 키는 `path`, `tags`뿐이다.
- tags는 문자열 배열이며 중복과 빈 문자열을 거부한다.
- path는 빈 문자열이 아니며 절대 경로를 허용하지 않는다.
- 결합된 canonical 경로가 `resources/battles/` 내부인지 확인한다.
- 파일이 실제로 존재해야 한다.
- JSON object의 중복 키도 가능하면 파싱 단계에서 거부한다. 현재 nlohmann 기본 파서로 어렵다면 최소한 의미 중복 검증을 빠뜨리지 않는다.

### map.json

- 최상위 허용 키: `version`, `id`, `size`, `tileCatalog`, `defaultMoveCost`, `tiles`, `blocked`, `moveCosts`, `playerSpawns`, `enemySpawns`, `requireSpawnConnectivity`.
- version은 정수 `1`만 허용한다.
- id는 풀의 map ID 및 `map.json`의 부모 폴더명과 일치해야 한다.
- size는 정확히 정수 두 개 `[width, height]`; 둘 다 6~12.
- tileCatalog는 비어 있지 않은 문자열이고 현재는 `field`만 허용한다.
- defaultMoveCost는 1 이상의 정수.
- tiles는 정확히 height행 × width열이며 모든 원소는 비어 있지 않은 문자열.
- null, 빈 문자열, 존재하지 않는 타일 ID를 거부한다.
- blocked, playerSpawns, enemySpawns의 셀은 정확히 정수 두 개이며 맵 안이어야 한다.
- blocked 셀 중복을 거부한다.
- moveCosts 항목 허용 키는 `cell`, `cost`뿐이다.
- moveCosts 셀 중복, blocked와 moveCosts의 교집합, 1 미만 cost를 거부한다.
- playerSpawns와 enemySpawns는 각각 비어 있지 않아야 한다.
- 양 진영 전체에서 스폰 중복을 거부한다.
- blocked 셀에 스폰할 수 없다.
- requireSpawnConnectivity가 없으면 true다. boolean이 아니면 오류다.
- 연결성 검증이 true이면 첫 player spawn에서 4방향 BFS를 수행해 첫 enemy spawn에 도달할 수 있어야 한다. blocked만 통행 불가로 취급한다.

현재 세 맵은 모두 이 검증을 통과해야 한다.

## 재현 가능한 맵 선택

같은 `encounterSeed`, 풀, 태그라면 항상 같은 맵이 선택되어야 한다.

- 후보 순서는 `pools.*.maps` JSON 배열 순서를 그대로 사용한다.
- requiredTags가 있으면 지정 풀 안에서 모든 요구 태그를 가진 후보만 남긴다.
- 후보가 없으면 오류이며 다른 풀로 폴백하지 않는다.
- `encounterSeed`에서 서로 다른 상수를 사용해 `mapSelectionSeed`, `battleRandomSeed`를 파생한다.
- 파생에는 고정된 64비트 혼합 함수(SplitMix64 등)를 사용한다.
- `std::uniform_int_distribution`의 구현 차이에 의존하지 않는다. `std::mt19937_64` 결과와 rejection sampling으로 `[0, candidateCount)`의 안정적인 인덱스를 만든다.
- 후보 목록 변경이 전투 피해 난수 스트림에 영향을 주지 않도록 맵 선택 RNG와 전투 RNG를 공유하지 않는다.

테스트에서 seed를 직접 주입할 수 있어야 한다. 일반 접촉 전투의 seed는 `BattleController`가 보유한 `std::random_device` 기반 생성기 또는 단조 증가 encounter counter와 한 번 생성한 초기 seed를 조합해 만든다. 매번 현재 시각만 직접 seed로 쓰지 않는다.

## BattleSession 변경

현재 하드코딩된 `BattleSession::makeEncounter(playerActorId, enemyActorId, enemyInstanceId)`를 다음 의미로 변경한다.

```cpp
static BattleSession makeEncounter(
    const std::string& playerActorId,
    const std::string& enemyActorId,
    const std::string& enemyInstanceId,
    const BattleMapDefinition& map,
    std::uint64_t battleRandomSeed);
```

구현 순서:

1. `BattleBoard(map.width, map.height, map.defaultMoveCost)`를 새로 만든다.
2. moveCosts의 각 셀에 `setEnterable(cell, true, cost)`를 적용한다.
3. blocked의 각 셀에 `setEnterable(cell, false, map.defaultMoveCost)`를 적용한다.
4. 현재 1v1이므로 playerSpawns와 enemySpawns가 각각 최소 1개인지 다시 방어적으로 확인한다.
5. 플레이어는 `playerSpawns[0]`, 적은 `enemySpawns[0]`에 만든다.
6. occupancy를 재구성한다.
7. map ID와 battleRandomSeed를 세션에 기록한다.
8. phase, round 초기화와 기존 스탯은 현재 동작을 보존한다.

읽기 전용 접근자를 추가한다.

```cpp
const std::string& mapId() const noexcept;
std::uint64_t battleRandomSeed() const noexcept;
```

`makeTestBattle()`과 `runSelfTests()`의 하드코딩 fixture는 리소스와 무관하게 그대로 유지한다.

`BattleSession`에서 `BattleMapPool`, JSON, filesystem, SFML을 include하거나 생성하지 않는다.

## BattleController 변경

`BattleController`가 다음을 소유한다.

```cpp
BattleMapPool mapPool_;
std::shared_ptr<const BattleMapDefinition> selectedMap_;
std::uint64_t encounterSeed_ = 0;
std::uint64_t mapSelectionSeed_ = 0;
std::uint64_t battleRandomSeed_ = 0;
```

`startEncounter()`에서:

1. encounterSeed를 만든다.
2. `mapPool_.pickDefault(encounterSeed)`를 호출한다.
3. 선택된 불변 정의를 `selectedMap_`에 보관한다.
4. 정의와 battleRandomSeed를 `BattleSession::makeEncounter()`에 전달한다.
5. 기존 contactEnemyInstanceId와 필드 복귀 동작을 유지한다.
6. `Log::info`로 다음 정보를 한 줄 남긴다.

```text
battle map <mapId> seed <encounterSeed> board <width>x<height>
```

렌더러가 읽을 접근자를 추가한다.

```cpp
const BattleMapDefinition& mapDefinition() const;
```

활성 전투나 선택된 맵이 없을 때 호출하면 명확한 예외를 내거나, 호출 전제 조건을 코드에서 보장한다. 빈 정적 정의를 반환하지 않는다.

테스트를 위해 다음 중 하나를 제공한다.

- seed를 명시하는 `startEncounterWithSeed(...)`, 또는
- private 구현에 seed를 전달하고 self-test 전용 friend/helper 사용.

공개 게임 API를 불필요하게 복잡하게 만들지 않는 쪽을 선택한다.

## BattleRenderer 변경

현재 단색 사각형 타일을 실제 타일 이미지 렌더링으로 교체한다.

```cpp
class BattleRenderer
{
    std::map<std::string, sf::Texture> tileTextures_;
};
```

- `BattleController::mapDefinition()`에서 `tiles[y][x]`와 `tileImages`를 읽는다.
- 텍스처 캐시 키는 tile ID가 아니라 정규화된 이미지 경로 문자열을 권장한다. 서로 다른 카탈로그에서 같은 ID를 쓸 수 있기 때문이다.
- 텍스처를 처음 요청할 때 `sf::Texture(path)`로 로드하고 `setSmooth(false)`를 적용한다.
- 텍스처 크기가 48×48이 아니어도 현재 전투 tileSize에 맞게 nearest 스타일로 스케일한다.
- `tileSize - 1`로 틈이 생기지 않게 실제 타일 스프라이트는 정확히 tileSize × tileSize로 그린다.
- 진입 불가 셀은 이미지 위에 어두운 반투명 오버레이와 테두리를 추가해 규칙 상태를 식별할 수 있게 한다.
- 이동 범위, 공격 대상, 유닛, 커서, 상태 UI의 기존 그리기 순서를 유지한다.
- 타일이 누락되었을 때 단색으로 폴백하지 않는다. 로더가 이미 실패해야 한다.

`BattleRenderer::draw()`가 텍스처 캐시를 갱신해야 하므로 `const`를 제거하거나 캐시만 `mutable`로 만든다. 의미가 명확한 쪽을 선택한다.

현재 `Game`은 보드 width/height로 중앙 정렬하므로 8×8, 9×9, 10×8 맵 모두 기존 화면 안에 들어간다. 이 계산을 고정 8×8로 되돌리지 않는다.

## Game 변경 범위

가능하면 `Game`의 변경은 최소화한다.

- 기존 `Game::startContactBattle()` 호출 계약을 유지한다.
- JSON 파싱이나 맵 선택 로직을 `Game.cpp`에 넣지 않는다.
- `BattleController` 내부에서 풀을 소유하도록 구현하면 `Game` 멤버 추가는 필요 없다.
- 기존 승리 시 접촉한 필드 적 제거, 패배 처리와 필드 복귀를 그대로 보존한다.

## 상태 표시

디버깅을 위해 `BattleController::refreshStatus()`의 상태 문자열에 선택된 map ID를 포함한다.

예:

```text
아군 페이즈  R1  plain_01  cursor 1,6
```

사용자 UI용 이름은 나중에 추가한다. 현재는 데이터 ID를 표시한다.

## 테스트

기존 `BattleSession::runSelfTests()`를 깨뜨리지 않는다. 맵 로더/풀 테스트는 규칙 self-test와 분리한다.

최소 검증 항목:

1. 실제 `resources/battles/map_pool.json`이 로드된다.
2. 세 맵이 모두 로드되고 각각 8×8, 9×9, 10×8이다.
3. 같은 seed와 풀은 같은 map ID를 선택한다.
4. 서로 여러 seed를 넣었을 때 세 맵 중 둘 이상이 선택되는지 확인한다. 특정 단일 seed가 특정 map ID여야 한다고 과도하게 고정하지 않는다.
5. `plain_01`의 blocked 2개가 board에서 enterable=false다.
6. `forest_01`의 cost 2 셀이 board에 반영된다.
7. `corridor_01`의 물 영역 48개가 blocked다.
8. 실제 스폰 위치에 플레이어와 적 occupant가 놓인다.
9. 스폰 수 부족, 중복 스폰, blocked 스폰, 연결 실패는 오류다.
10. 존재하지 않는 pool, 태그 후보 0개, 존재하지 않는 tile ID가 오류다.
11. `makeTestBattle()`은 리소스 없이 기존처럼 동작한다.
12. 접촉 전투 승리 후 기존 필드 고블린 제거와 필드 복귀가 유지된다.

현재 별도 테스트 프레임워크가 없다면 로더의 순수 검증 함수에 작은 fixture JSON을 전달하는 self-test를 추가할 수 있다. 테스트 때문에 실제 리소스를 수정하거나 임시 잘못된 파일을 `resources/`에 남기지 않는다.

## 빌드와 실행 검증

1. Debug x64 빌드를 수행한다.
2. 컴파일 경고와 오류를 해결한다.
3. `debugMode`의 기존 전투 self-test가 통과하는지 확인한다.
4. 게임을 실행해 `1_0.map`의 훈련용 고블린과 접촉한다.
5. 세 맵 중 하나가 실제 타일 이미지로 표시되는지 확인한다.
6. 로그에 map ID, seed, 보드 크기가 남는지 확인한다.
7. 맵 크기에 맞춰 커서가 경계를 넘지 않고, 이동 범위와 AI가 blocked/moveCost를 따르는지 확인한다.
8. 승리 후 고블린이 제거되고 필드로 복귀하는지 확인한다.

GUI 실행을 자동화할 수 없다면 빌드와 비GUI self-test까지 수행하고, 수동 확인이 필요한 항목을 정확히 보고한다.

## 완료 기준

- 랜덤 접촉 전투가 더 이상 하드코딩 8×8 빈 보드를 사용하지 않는다.
- `field_encounter` 풀의 세 맵 중 하나가 선택된다.
- 선택된 map ID와 seed가 로그 및 세션에 남는다.
- 같은 seed는 같은 map ID를 선택한다.
- `BattleBoard`의 크기, blocked, moveCost와 스폰이 JSON과 일치한다.
- `BattleRenderer`가 JSON의 필드 타일 이미지를 그린다.
- 8×8, 9×9, 10×8 모두 화면 중앙에 정상 표시된다.
- 기존 이동, 공격, AI, 승패와 필드 복귀가 유지된다.
- 잘못된 JSON은 파일 경로와 이유가 포함된 오류로 실패한다.
- 새 소스가 Visual Studio 프로젝트와 filters에 등록되고 Debug x64가 빌드된다.

## 하지 말 것

- `BattleSession`에서 파일을 열거나 맵을 랜덤 선택하지 않는다.
- `BattleBoard`를 캐시하거나 전투 사이에 재사용하지 않는다.
- 필드 `MapManger`, 월드 `.map`, 오브젝트 배치, 캐릭터 배치를 전투 보드로 복사하지 않는다.
- 맵 로드 실패 시 고정 8×8 보드로 폴백하지 않는다.
- `Game.cpp`에 JSON 파서를 넣지 않는다.
- 타일의 필드 `canEnter` 값을 전투의 blocked 대신 사용하지 않는다.
- `preview.png`의 색이나 표시를 규칙 데이터로 읽지 않는다.
- `tools/render_battle_map_previews.py`를 런타임에 호출하지 않는다. 이 파일은 제작·검증 도구일 뿐이다.
- 기존 전투 규칙이나 필드 복귀 동작을 이유 없이 재설계하지 않는다.

## 결과 보고 형식

작업 완료 후 다음을 간단히 보고한다.

- 추가·수정한 파일
- 맵 로더와 선택 책임의 위치
- seed 재현 검증 결과
- 세 맵별 크기, blocked, 이동 비용, 스폰 적용 결과
- 빌드/self-test 결과
- 직접 실행 확인 여부와 남은 수동 확인 항목

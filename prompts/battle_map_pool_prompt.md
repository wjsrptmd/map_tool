# 전투용 맵 풀 · 랜덤 선택 프롬프트

## 목표

필드 맵과 **분리된** 전투 전용 맵을 여러 장 미리 준비하고, 전투 시작 시 풀에서 **하나를 선택**해 `BattleBoard`와 렌더링에 사용한다.  
접촉 전투(`makeEncounter`)의 빈 8×8 보드를 이 구조로 교체할 수 있게 한다.

필드 `MapManger` 월드 맵을 전투에 직접 쓰지 않는다. 타일 리소스·제작 감각만 필드와 비슷하게 맞춘다.

## 현재 상태 (전제)

- 전투 규칙: `src/battle/BattleSession`, `BattleBoard`, `BattleController`, `BattleRenderer`
- 필드 접촉 → `BattleController::startEncounter` → `BattleSession::makeEncounter` (현재 고정 8×8 빈 보드)
- 필드 맵: `resources/maps/`, `MapManger`
- 설계 문서: `prompts/BATTLE_SYSTEM_DESIGN.md` (스테이지 JSON은 스토리 전투용; 본 프롬프트는 **랜덤 인카운터용 맵 풀**)

## 설계 원칙

1. **필드 맵 ≠ 전투 맵.** 전투 맵은 별도 폴더·로더와 불변 `BattleMapDefinition` 캐시를 가진다. 유닛 점유가 들어가는 `BattleBoard`는 캐시하지 않고 전투마다 새로 만든다.
2. **비주얼과 규칙 분리.** 타일/배경은 표시용, 이동·장애는 `BattleBoard`가 진실의 원천이다.
3. **완전 난수만 쓰지 않는다.** 풀을 태그로 나누고, 호출 측이 풀(또는 태그)을 고른 뒤 그 안에서만 고른다.
4. **스폰은 맵 데이터에 고정.** 아군/적 시작 칸을 맵마다 명시한다. 런타임에 임의 배치하지 않는다.
5. JSON은 기존 로더와 같이 **알 수 없는 키·범위 오류를 즉시 거부**한다.
6. `BattleSession` 규칙 계층은 SFML에 의존하지 않는다. 맵 로드·타일 텍스처는 로더/렌더러 쪽이다.
7. **선택과 로드는 세션 밖에서 한다.** `BattleController` 또는 `Game`의 전투 진입점이 맵을 선택하고, `BattleSession`에는 검증된 `BattleMapDefinition`만 전달한다.

## 리소스 배치

```text
resources/battles/
  map_pool.json                 # 풀·태그·후보 목록
  maps/
    plain_01/
      map.json                  # 보드·스폰·타일 참조
      (선택) preview.png
    forest_01/
      map.json
    corridor_01/
      map.json
```

타일 이미지는 필드와 동일한 `resources/maps` 타일 ID를 재사용해도 되고, 전투 전용 타일 세트를 둬도 된다. 어느 쪽이든 `map.json`이 참조를 명시한다.

## map_pool.json

```json
{
  "version": 1,
  "defaultPool": "field_encounter",
  "pools": {
    "field_encounter": {
      "maps": ["plain_01", "forest_01", "corridor_01"]
    },
    "forest_only": {
      "maps": ["forest_01"]
    }
  },
  "maps": {
    "plain_01": {
      "path": "maps/plain_01/map.json",
      "tags": ["open", "default"]
    },
    "forest_01": {
      "path": "maps/forest_01/map.json",
      "tags": ["forest", "default"]
    },
    "corridor_01": {
      "path": "maps/corridor_01/map.json",
      "tags": ["corridor"]
    }
  }
}
```

검증:

- `version`은 현재 `1`만 허용한다.
- `pools.*.maps`의 모든 id가 `maps`에 있어야 한다.
- `defaultPool`이 `pools`에 있어야 한다.
- `maps.*.path` 파일이 존재해야 한다.
- 빈 풀은 거부한다.
- 한 풀 안의 중복 map id와 한 맵의 중복 태그는 거부한다.
- `path`는 canonical 경로로 확인하며 `resources/battles/` 밖으로 나갈 수 없다.
- 알 수 없는 키 거부.

## 전투 맵 JSON (`map.json`)

```json
{
  "version": 1,
  "id": "plain_01",
  "size": [8, 8],
  "tileCatalog": "field",
  "defaultMoveCost": 1,
  "tiles": [
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"]
  ],
  "blocked": [
    [1, 1],
    [3, 4]
  ],
  "moveCosts": [
    { "cell": [2, 2], "cost": 2 }
  ],
  "playerSpawns": [
    [1, 6],
    [2, 6]
  ],
  "enemySpawns": [
    [6, 1],
    [5, 1]
  ],
  "requireSpawnConnectivity": true
}
```

규격:

- `version`은 현재 `1`만 허용한다.
- `id`는 폴더/풀 항목과 일치.
- `size`는 `[width, height]`, 둘 다 양수. 권장 초기 범위 6~12.
- `tileCatalog`는 타일 id를 해석할 카탈로그다. 초기에는 `field`만 허용하고 `resources/maps/map_info.json`의 타일 id를 재사용한다. 향후 전투 전용 카탈로그를 추가할 수 있다.
- `tiles`는 `height`행 × `width`열. 각 원소는 카탈로그에 존재하는 타일 id 문자열이어야 하며 `null`과 빈 문자열은 거부한다. 렌더용이다.
- `blocked`는 진입 불가 셀 목록. `BattleBoard::setEnterable(cell, false)`.
- `defaultMoveCost`와 `moveCosts.*.cost`는 1 이상의 정수다. `moveCosts`는 선택이며 없으면 `defaultMoveCost`를 사용한다.
- `blocked`와 `moveCosts` 안의 좌표 중복은 거부한다. blocked 셀에 moveCost를 지정하는 것도 거부한다.
- `playerSpawns` / `enemySpawns`는 각각 1개 이상. 셀은 맵 안·진입 가능·서로 겹치지 않음.
- `requireSpawnConnectivity`는 선택이며 기본값은 true다. true이면 첫 아군 스폰과 첫 적 스폰이 같은 진입 가능 연결 성분에 있어야 한다.
- 1v1 접촉 전투는 각 스폰 목록의 첫 칸을 사용한다. 다수 유닛은 목록 순서대로 배치하며 런타임에 `spawn 수 >= 참전 유닛 수`를 검증한다.

`tiles`와 `blocked`가 모순되면(막힌 칸에 스폰 등) 로드 실패.

## 선택 규칙

접촉 전투 시작 시:

1. 풀 id를 정한다. 기본값 `map_pool.json`의 `defaultPool`.
2. (선택) 적/지역 태그로 풀을 바꿀 수 있게 확장 포인트를 둔다. 1단계는 기본 풀만.
3. 풀의 `maps` 배열 순서를 안정적인 후보 순서로 사용하고 그 안에서 **균등 랜덤**으로 하나 고른다.
4. 전투 진입점이 `encounterSeed`를 만들고 여기서 `mapSelectionSeed`와 `battleRandomSeed`를 분리한다. 맵 선택이 전투 피해 난수의 소비 순서에 영향을 주지 않아야 한다.
5. 사용한 `encounterSeed`, `battleRandomSeed`, 선택된 `mapId`를 세션/로그와 향후 세이브 데이터에 기록한다. 불러오기에서는 다시 추첨하지 않고 저장된 `mapId`를 사용한다.

태그 필터 확장(2단계):

- `pick(poolId, tags)` — 지정한 풀 안에서 요구 태그를 모두 가진 맵만 후보. 전체 `maps`를 암묵적으로 검색하지 않는다.
- 후보 0개면 오류(침묵 폴백 금지).

## 코드 연동

### 추가 모듈 (권장)

```text
src/battle/
  BattleMapDefinition.hpp   # size, cells, spawns, tile ids
  BattleMapPool.*           # map_pool.json + map.json 로드, 불변 정의 캐시, pick
  BattleTileCatalog.*       # tileCatalog의 타일 id·이미지 경로 검증
```

`BattleLoader`가 이미 있으면 그 안에 풀/맵 로드를 넣어도 된다. 새 파일이면 `BattleSession`이 경로를 알지 않게 **정의 구조체**를 넘긴다. 캐시는 불변 `BattleMapDefinition`만 보관하며 occupant가 있는 `BattleBoard`는 보관하지 않는다.

권장 소유 구조:

```text
BattleMapPool
  └─ immutable BattleMapDefinition cache

BattleController
  ├─ selected BattleMapDefinition
  └─ BattleSession

BattleSession
  └─ per-encounter BattleBoard
```

### makeEncounter 변경

```text
1. `BattleController` 또는 `Game` 전투 진입점에서 `BattleMapPool::pick(poolId, tags, mapSelectionSeed)` 호출
2. 선택된 `BattleMapDefinition`과 참전 유닛을 `BattleSession::makeEncounter(units, definition)`에 전달
3. `makeEncounter`가 새 `BattleBoard(def.size)`를 만들고 blocked/moveCost 적용
4. 참전 유닛 수와 스폰 수를 확인한 뒤 목록 순서대로 배치
5. 세션에 mapId와 battleRandomSeed 보관
```

고정 8×8 벽 테스트 보드(`makeTestBattle` / self-test)는 **풀과 별개**로 유지해도 된다. 셀프테스트는 리소스 없이 ASCII/하드코드 fixture를 쓰는 현재 방식을 유지.

### BattleRenderer

- 보드 셀마다 `tiles[y][x]` 타일 텍스처를 그린다(필드 `TilePictures`와 유사, 전투용 캐시).
- 타일 id가 비어 있거나 `tileCatalog`에 없으면 로드 시 거부한다. 단색/체크 폴백은 디버그 전용 코드로도 사용하지 않는다.
- 그 위에 기존처럼 이동/공격 범위, 유닛, 커서, UI.

`BattleSession`은 타일 id를 소유하지 않는다. `BattleController`가 선택된 `BattleMapDefinition`을 보관하고, `BattleRenderer`는 컨트롤러를 통해 렌더용 타일 배열을 읽는다.

필드 `FieldController` 타일 캐시를 전투가 직접 만지지 않는다. 공유하려면 읽기 전용 타일 텍스처 서비스만 공유.

### Game / 접촉 진입

- `startEncounter` 경로만 풀에서 맵을 고른다.
- `debugMode` self-test는 풀을 필수로 쓰지 않는다.

## 구현 단계

### A. 데이터 · 로더

- `resources/battles/map_pool.json` + 맵 2~3장 샘플(`plain_01` 등).
- `BattleMapPool` 로드·검증·`pick`.
- 단위 테스트: 잘못된 JSON, 지원하지 않는 version, 빈 풀, 중복 map id/태그/셀, 스폰 겹침, 부족한 스폰, 잘못된 타일 id, blocked와 moveCost 충돌, 스폰 연결 실패 거부.
- 새 `.hpp/.cpp`를 `map_tool.vcxproj`와 `map_tool.vcxproj.filters`에 등록.

### B. 세션 연동

- 전투 진입점이 풀에서 맵을 고르고, `makeEncounter`는 전달받은 정의로 보드/스폰만 적용.
- 로그에 `battle map <id>` 출력.
- 기존 접촉 → 전투 → 복귀 흐름 유지.

### C. 렌더

- 전투 타일 그리기.
- 샘플 맵이 필드와 비슷한 타일 톤을 쓰도록 맞춤.

### D. (후속) 콘텐츠

- 적/지역별 풀·태그.
- 스토리 스테이지 JSON이 **특정 map id를 고정** 참조(랜덤 없음).
- 맵 미리보기 툴.

## 샘플 맵 제작 가이드

- 크기 8×8 전후, 중앙에 소량 장애물.
- 아군 스폰은 한쪽 변, 적 스폰은 반대쪽 변.
- `open`: 장애물 적음. `corridor`: 통로형. `forest`: 이동비 2 칸 섞기.
- 필드 타일 id를 재사용할 경우, 없는 id는 로드 실패로 드러나게 한다.

## 완료 기준

- 접촉 전투 시 매번(시드 없이) 풀 후보 중 하나가 쓰이고, 로그에 map id가 남는다.
- 같은 시드면 같은 맵이 골라진다.
- 맵 후보를 추가하거나 선택 난수를 소비해도 같은 `battleRandomSeed`의 전투 계산 결과는 바뀌지 않는다.
- 스폰·blocked가 보드와 일치하고, 유닛이 막힌 칸에 서지 않는다.
- 참전 유닛보다 스폰이 부족하거나 연결성 검증이 실패하면 구체적인 오류로 중단한다.
- 필드 월드 맵 파일은 전투 로드 경로에서 열리지 않는다.
- `map_pool` / `map.json` 오류는 경로와 이유를 포함한 예외로 실패한다.

## 하지 말 것

- 필드 `character_placements`나 현재 월드 맵 좌표를 전투 보드로 복사하기.
- 풀이 비었을 때 조용히 8×8 빈 보드로 폴백하기.
- `Game.cpp`에 맵 JSON 파싱 넣기.
- 캐시된 `BattleBoard`를 여러 전투에서 재사용하기.
- 저장 불러오기에서 풀을 다시 추첨하기.
- `radius`와 `sight`처럼, 한 맵에 서로 모순된 스폰 모드를 암묵적으로 합치기.

## 관련 문서

- 전투 전체 설계: `prompts/BATTLE_SYSTEM_DESIGN.md`
- 필드 맵 도구: `prompts/map_tool_prompt.md`

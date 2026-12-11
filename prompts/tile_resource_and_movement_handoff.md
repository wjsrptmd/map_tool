# Cursor 인수인계: 타일 리소스 폴더화와 방향별 이동

## 1. 작업 목적

타일 정의와 이미지를 `resources/maps`에서 분리하여 타일 ID별 독립 리소스로 관리한다. 경사 이동은 경사 인스턴스나 별도 배치 파일이 아니라 각 타일의 이동 가능 변 정보로 판정한다.

이 문서는 Cursor가 C++ 로더와 이동 코드를 새 리소스 구조에 맞게 수정하기 위한 구현 명세다.

## 2. 현재 완료된 리소스 이전

리소스 폴더 이전은 완료되어 있다.

```text
resources/
├─ maps/
│  ├─ map_info.json
│  ├─ slope_info.json                 # 현재 남아 있으나 최종 제거 대상
│  └─ world/
│     └─ chapter1/
│        ├─ 0_0.map
│        ├─ 0_1.map
│        ├─ 1_0.map
│        ├─ 1_1.map
│        ├─ object_placements.json
│        ├─ character_placements.json
│        └─ slope_placements.json     # 현재 빈 배열이며 최종 제거 대상
├─ tiles/
│  ├─ 00000001/
│  │  ├─ info.json
│  │  └─ grass.png
│  ├─ 00000002/
│  │  ├─ info.json
│  │  └─ path.png
│  └─ ... 총 378개 타일 폴더
└─ objects/
```

이전의 `resources/maps/images/`는 제거했다. 모든 이미지가 대응하는 `resources/tiles/<id>/` 폴더로 이동했다.

백업은 다음 경로에 있다.

```text
resources/backup/tiles_before_folder_migration_20261211/
├─ map_info.json
└─ images/
```

## 3. map_info.json

`resources/maps/map_info.json`은 이제 맵 전역 설정만 가진다.

```json
{
  "globalConfig": {
    "viewColumns": 27,
    "viewRows": 15,
    "tileSize": 64,
    "marginX": 20,
    "marginY": 20,
    "framerate": 60,
    "windowTitle": "맵 툴",
    "backgroundColor": [18, 24, 22],
    "emptyTileColor": [24, 28, 27]
  }
}
```

이 파일에서 `tiles` 배열을 다시 읽거나 요구하면 안 된다. 최상위 허용 필드는 `globalConfig`뿐이다.

## 4. 타일 폴더 계약

타일 루트는 다음 경로다.

```text
resources/tiles/
```

바로 아래의 각 폴더가 타일 하나다.

```text
resources/tiles/<tileId>/
├─ info.json
└─ <image file>
```

현재 타일 폴더는 378개다. ID는 연속일 필요가 없다.

### 일반 타일 info.json

```json
{
  "id": "00000001",
  "name": "풀",
  "image": "grass.png",
  "canEnter": true
}
```

### 필드 의미

- `id`: 숫자로만 된 비어 있지 않은 문자열이다. 앞의 0을 보존한다.
- `name`: 비어 있지 않은 문자열이다.
- `image`: `info.json`이 있는 타일 폴더 기준 상대 경로다.
- `canEnter`: 해당 칸에 들어갈 수 있는지 나타내는 불리언이다.
- `movementEdges`: 선택 필드다. 방향별 이동 제한이 필요한 진입 가능 타일에 사용한다.

## 5. 타일 로더 변경

현재 `MapManger::loadTileInfo()`는 `map_info.json`의 `tiles` 배열을 읽는다. 이를 다음 절차로 교체한다.

1. `resources/tiles`가 디렉터리인지 확인한다.
2. 바로 아래의 디렉터리만 열거한다.
3. 폴더명은 숫자로만 이루어진 타일 ID여야 한다.
4. 폴더마다 `info.json`이 정확히 존재해야 한다.
5. JSON의 `id`는 폴더명과 정확히 같아야 한다.
6. 이미지 경로는 해당 타일 폴더 기준으로 해석한다.
7. 정규화한 이미지 경로가 해당 타일 폴더 밖으로 나가면 거부한다.
8. 이미지가 일반 파일로 존재해야 한다.
9. 같은 ID를 두 번 등록할 수 없다.
10. ID 문자열 기준으로 정렬하여 결정론적으로 로드한다.
11. 타일 정의가 하나도 없으면 실패한다.

`resources/tiles/shared` 같은 예외 폴더는 이번 구현에서 만들지 않는다. 타일 루트 바로 아래에는 타일 ID 폴더만 허용한다.

## 6. 타일 JSON 엄격 검증

허용 필드는 다음뿐이다.

```text
id, name, image, canEnter, movementEdges
```

알 수 없는 필드는 오류로 처리한다.

현재 이전된 378개 `info.json`에는 `movementEdges`가 아직 없다. 따라서 로더 변경 후에도 현재 리소스는 일반 이동 규칙으로 정상 로드되어야 한다.

## 7. 방향별 이동 스키마

경사처럼 특정 방향으로만 연결되는 타일은 `movementEdges`를 가진다.

```json
{
  "id": "00000010",
  "name": "북쪽 상승 경사 왼쪽 가운데",
  "image": "vertical_north_10.png",
  "canEnter": true,
  "movementEdges": ["north", "east", "south"]
}
```

허용 방향은 논리 맵 좌표 기준이다.

- `north`: `(0, -1)`
- `east`: `(1, 0)`
- `south`: `(0, 1)`
- `west`: `(-1, 0)`

규칙은 다음과 같다.

- `canEnter: true`이고 `movementEdges`가 없으면 네 방향을 모두 허용한다.
- `canEnter: true`이고 `movementEdges`가 있으면 나열된 변만 연다.
- `canEnter: false`이면 `movementEdges`를 허용하지 않는다.
- `movementEdges`는 비어 있을 수 없다.
- 알 수 없는 방향과 중복 방향은 오류다.
- 배열 원소는 문자열이어야 한다.

내부 표현은 비트 마스크를 권장한다.

```cpp
enum class CellEdge : std::uint8_t
{
    None  = 0,
    North = 1 << 0,
    East  = 1 << 1,
    South = 1 << 2,
    West  = 1 << 3
};

constexpr std::uint8_t allMovementEdges =
    static_cast<std::uint8_t>(CellEdge::North)
    | static_cast<std::uint8_t>(CellEdge::East)
    | static_cast<std::uint8_t>(CellEdge::South)
    | static_cast<std::uint8_t>(CellEdge::West);
```

`TileInfo`에는 다음과 같은 필드를 추가한다.

```cpp
struct TileInfo
{
    std::string name;
    std::filesystem::path image;
    bool canEnter = false;
    std::uint8_t movementEdges = allMovementEdges;
};
```

## 8. 이동 판정

화면은 아이소메트릭이지만 논리 이동은 기존처럼 상하좌우 한 칸만 허용한다.

이동할 때 출발 타일과 도착 타일을 모두 검사한다.

```cpp
현재 타일이 이동 방향으로 나갈 수 있음
&& 도착 타일이 반대 방향에서 들어올 수 있음
&& 도착 타일 canEnter
&& 도착 칸에 오브젝트 충돌이 없음
```

개념 코드는 다음과 같다.

```cpp
bool canStep(from, to)
{
    const Direction direction = directionFromDelta(to - from);
    return cardinalNeighbor(from, to)
        && tileAt(to).canEnter
        && !objectBlocked(to)
        && hasEdge(tileAt(from), direction)
        && hasEdge(tileAt(to), opposite(direction));
}
```

양쪽을 검사해야 경사 옆의 일반 바닥이 네 방향을 허용하더라도 경사의 닫힌 옆면으로 들어갈 수 없다.

`MapManger::canStepOnMap()`을 최종 판정의 단일 진입점으로 유지한다. 플레이어와 NPC가 별도의 경사 규칙을 가지면 안 된다. 길찾기도 동일한 판정을 사용해야 한다.

## 9. 이웃 맵 전환

이웃 맵 도착 판정도 방향 변을 확인해야 한다.

- 출발 경계 타일의 나가는 변
- 이웃 맵 도착 타일의 반대쪽 들어오는 변
- 도착 타일 `canEnter`
- 도착 칸 오브젝트 충돌

현재 비동기 이웃 맵 로딩 경로에서는 도착 타일만 검사하므로 출발 방향 정보를 함께 전달하거나 전환 시작 전에 출발 변을 검사해야 한다.

## 10. 경사 타일 값 입력

현재 이전 작업에서는 기존 `id`, `name`, `image`, `canEnter`만 보존했다. `movementEdges` 값은 아직 입력하지 않았다.

우선 기존 2×3 경사 타일에 값을 적용한다.

### 북쪽 상승 경사 `00000008`~`00000013`

| ID | 위치 | movementEdges |
|---|---|---|
| `00000008` | 왼쪽 위 | `north, east, south` |
| `00000009` | 오른쪽 위 | `north, west, south` |
| `00000010` | 왼쪽 가운데 | `north, east, south` |
| `00000011` | 오른쪽 가운데 | `north, west, south` |
| `00000012` | 왼쪽 아래 | `north, east, south` |
| `00000013` | 오른쪽 아래 | `north, west, south` |

### 남쪽 상승 경사 `00000015`~`00000020`

이 타일들도 현재 리소스에서 세로 진행축을 사용하므로 같은 좌우 경계 규칙을 적용한다.

| ID | 위치 | movementEdges |
|---|---|---|
| `00000015` | 왼쪽 위 | `north, east, south` |
| `00000016` | 오른쪽 위 | `north, west, south` |
| `00000017` | 왼쪽 가운데 | `north, east, south` |
| `00000018` | 오른쪽 가운데 | `north, west, south` |
| `00000019` | 왼쪽 아래 | `north, east, south` |
| `00000020` | 오른쪽 아래 | `north, west, south` |

`00000166` 이후의 대형 언덕 조각은 이름만 보고 이동 변을 추정하지 않는다. 실제 타일 배치와 시각적 연결을 확인한 뒤 별도 표로 확정해야 한다.

## 11. 제거할 경사 전용 리소스

타일별 `movementEdges` 적용이 완료되면 다음 파일을 제거한다.

```text
resources/maps/slope_info.json
resources/maps/world/chapter1/slope_placements.json
```

현재 `slope_placements.json`의 `maps`는 빈 배열이다.

다음 C++ 구조와 파서도 제거한다.

- `SlopeLowerEdge`
- `SlopeInfo`
- `SlopeInstance`
- `TerrainData`
- `slopeInfo_`
- `terrain_`
- `loadSlopeInfo()`
- `loadChapterTerrain()` 안의 경사 정의·배치 로딩
- 경사 타일 행렬 및 배치 검증 함수

맵 목록과 맵 로딩에 필요한 `MapBounds`는 제거하면 안 된다. `ObjectManager`와 다른 시스템에서 사용한다.

## 12. 파일 경로를 사용하는 코드 점검

다음 문자열과 경로 사용처를 전체 검색한다.

```text
maps/images
images/
slope_info.json
slope_placements.json
loadSlopeInfo
SlopeInfo
SlopeInstance
TerrainData
```

타일 텍스처 로딩은 `TileInfo::image`의 절대 또는 정규화된 실제 경로를 그대로 사용해야 한다. 렌더러가 `resources/maps`를 다시 앞에 붙이지 않도록 확인한다.

타일 제작 스크립트가 `resources/maps/images`와 `map_info.json.tiles`에 직접 쓰는 경우 새 구조에 맞게 함께 변경한다.

## 13. 검증 항목

### 리소스 구조

1. `resources/tiles` 바로 아래에 378개 타일 폴더가 있다.
2. 모든 폴더명이 숫자 ID다.
3. 모든 폴더에 `info.json`과 이미지 파일이 있다.
4. 폴더명과 `info.json.id`가 일치한다.
5. 이미지 경로가 해당 타일 폴더 안에서 해석된다.
6. 이미지 누락과 ID 중복이 없다.
7. `resources/maps/images`를 참조하는 코드와 리소스가 없다.

### 맵

1. Chapter 1에는 `0_0.map`, `0_1.map`, `1_0.map`, `1_1.map`만 있다.
2. 네 맵은 각각 40×24다.
3. 네 맵의 모든 타일 ID가 `resources/tiles/<id>/info.json`에 존재한다.
4. 오브젝트와 캐릭터 배치가 존재하는 네 맵만 참조한다.

### 이동

1. 일반 바닥 사이의 네 방향 이동이 유지된다.
2. 경사 진행축 이동이 양방향으로 가능하다.
3. 2칸 폭 경사 내부의 좌우 이동이 가능하다.
4. 경사 바깥 옆면 진입과 이탈이 차단된다.
5. `canEnter: false` 타일 진입이 차단된다.
6. 오브젝트 충돌이 이전과 동일하게 적용된다.
7. 플레이어와 NPC가 동일한 결과를 얻는다.
8. 이웃 맵 전환에서도 양쪽 방향 변을 검사한다.

### 빌드와 실행

1. Debug와 사용 중인 주 구성으로 빌드한다.
2. debugMode 자체 테스트를 통과시킨다.
3. Chapter 1 네 맵이 정상 로드되는지 확인한다.
4. 누락 텍스처 없이 필드가 렌더링되는지 확인한다.

## 14. 작업 범위 밖

이번 변경에서 다음은 추가하지 않는다.

- 8방향 논리 이동
- 실수 elevation과 캐릭터 높이 보간
- 경사 이동 속도 변화
- 대형 언덕 조각의 추정 `movementEdges`
- 타일 애니메이션 스키마
- 공유 타일 이미지 폴더

## 15. 완료 조건

다음 조건을 모두 만족하면 완료다.

- C++ 코드가 `map_info.json.tiles`에 의존하지 않는다.
- 378개 타일을 `resources/tiles/<id>/info.json`에서 로드한다.
- 이전 `resources/maps/images` 경로를 사용하지 않는다.
- 타일별 `movementEdges`를 엄격하게 파싱한다.
- 경사 이동이 양쪽 타일의 변을 기준으로 판정된다.
- 경사 전용 정의·배치 파일과 런타임 구조가 제거된다.
- Chapter 1의 테스트 맵 네 개가 정상 로드되고 렌더링된다.
- 빌드와 자체 테스트가 통과한다.


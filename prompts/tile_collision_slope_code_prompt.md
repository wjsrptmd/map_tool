# 타일 충돌 기반 절벽·상하 경사 코드 전환 프롬프트

## 목표

현재 정수 elevation 레이어에 의존하는 지형 이동 구조를 제거하고, 바닥 타일의 `canEnter`, 오브젝트 충돌, 경사 배치와 이동 방향만으로 이동 가능 여부를 판단하도록 변경한다.

리소스는 이미 다음 구조로 전환되어 있다.

- `resources/maps/world/chapter1/elevation` 폴더는 더 이상 존재하지 않는다.
- `slope_info.json`에는 `elevationDelta`가 없다.
- `slope_placements.json`에는 `lowerElevation`이 없다.
- 절벽 타일은 `canEnter: false`다.
- 경사 타일은 `canEnter: true`다.
- 높은 곳과 낮은 곳 사이의 직접 이동은 `.map`에 배치된 절벽 타일이 차단한다.
- 절벽을 통과하는 위치에만 2×3 상하 경사가 배치되어 있다.

리소스 파일은 수정하지 말고 C++ 코드와 테스트만 수정한다.

## 유지할 구조

- 바닥과 맵: `MapManger`
- 오브젝트 정의·배치·충돌: `ObjectManager`
- 캐릭터 상태: `CharacterManager`
- 플레이어와 NPC 이동: `CharacterService`
- 렌더링과 카메라: `Game`
- 타일 크기: 48×48
- 맵 크기: 40×24
- 맵 파일명: `{mapY}_{mapX}.map`
- Chapter 1 맵: 10개
- 경사 배치: 6개

`MapManger`라는 기존 클래스명과 파일명은 이번 작업에서 변경하지 않는다.

## 현재 리소스 스키마

### slope_info.json

경로:

`resources/maps/slope_info.json`

형식:

```json
{
  "slopes": [
    {
      "id": "00000001",
      "name": "북쪽 상승 숲 경사",
      "size": { "x": 2, "y": 3 },
      "lowerEdge": "bottom",
      "tiles": [
        ["00000008", "00000009"],
        ["00000010", "00000011"],
        ["00000012", "00000013"]
      ]
    }
  ]
}
```

허용 필드는 `id`, `name`, `size`, `lowerEdge`, `tiles`뿐이다. `elevationDelta`는 알 수 없는 필드로 거부한다.

- `size`는 현재 정확히 2×3이다.
- `lowerEdge`는 `top` 또는 `bottom`이다.
- `lowerEdge`는 이름과 리소스 의미를 보존하기 위한 메타데이터다. 이동 판정에서 높이 숫자를 계산하는 데 사용하지 않는다.
- `tiles`는 실제 `.map` 경사 영역의 타일 행렬과 일치해야 한다.
- 모든 경사 타일은 `map_info.json`에 존재하고 `canEnter == true`여야 한다.

### slope_placements.json

경로:

`resources/maps/world/slope_placements.json`

형식:

```json
{
  "chapter1": {
    "maps": [
      {
        "map": { "x": 2, "y": 0 },
        "slopes": [
          {
            "instanceId": "ch1_2_0_slope_0001",
            "slopeId": "00000001",
            "position": { "x": 19, "y": 15 }
          }
        ]
      }
    ]
  }
}
```

경사 인스턴스에 허용되는 필드는 `instanceId`, `slopeId`, `position`뿐이다. `lowerElevation`은 알 수 없는 필드로 거부한다.

## 데이터 구조 변경

높이 전용 필드를 제거한다.

```cpp
struct SlopeInfo
{
    std::string name;
    Cell size;
    SlopeLowerEdge lowerEdge = SlopeLowerEdge::Bottom;
    std::vector<std::vector<std::string>> tiles;
};

struct SlopeInstance
{
    std::string instanceId;
    std::string slopeId;
    Cell position;
};

struct TerrainData
{
    int width = 0;
    int height = 0;
    std::vector<SlopeInstance> slopes;
};
```

다음을 제거한다.

- `SlopeInfo::elevationDelta`
- `SlopeInstance::lowerElevation`
- `TerrainData::elevation`
- `TerrainData::slopeIndex`
- `terrainAllowsStep()`과 경사 방향 판정
- elevation 파일 파서와 검증 함수
- elevation 파일 개수 상태
- `elevationAt()` 및 높이 비교용 공개·비공개 API
- 높이 경계 계산 함수

경사 배치는 리소스 검증과 테스트 위치 계산에만 사용한다. 실제 이동 가능 여부는 일반 바닥과 동일하게 타일과 오브젝트 충돌로 판단한다.

## 로드와 검증

Chapter 로드 시 다음 순서를 사용한다.

1. `map_info.json` 로드
2. `slope_info.json` 로드
3. Chapter의 `.map` 파일 로드
4. `slope_placements.json`에서 현재 `chapter{n}`의 배치 로드
5. 배치 경계, 중복, 실제 경사 타일 행렬 검증
6. 오브젝트 배치와 충돌 그리드 로드

더 이상 `resources/maps/world/chapter{n}/elevation` 폴더나 `.elevation` 파일을 열거나 요구하지 않는다.

검증 규칙:

- 기존의 엄격한 알 수 없는 필드 거부를 유지한다.
- 경사 ID와 인스턴스 ID는 중복될 수 없다.
- 배치가 참조하는 맵과 slope ID가 존재해야 한다.
- 경사 전체 영역이 맵 안에 있어야 한다.
- 같은 맵의 경사끼리 겹치거나 상하좌우로 바로 맞닿으면 거부한다.
- `.map`의 경사 영역과 정의의 `tiles`가 정확히 일치해야 한다.
- elevation 값이나 경사 양쪽 높이는 검증하지 않는다.

## 한 칸 이동 판정

실제 플레이어와 NPC 이동은 계속 다음 API를 사용한다.

```cpp
bool MapManger::canStep(Cell from, Cell to) const noexcept;
```

필요하면 내부 테스트용으로 다음 helper를 유지한다.

```cpp
bool canStepOnMap(int mapX, int mapY, Cell from, Cell to) const noexcept;
```

공통 검사 순서:

1. `from`과 `to`가 현재 맵 내부인지 확인한다.
2. 상하좌우 정확히 한 칸 이동인지 확인한다.
3. 도착 바닥 타일의 `canEnter`가 true인지 확인한다.
4. 도착 셀이 `ObjectManager::blocked()`가 아닌지 확인한다.

캐릭터 점유 검사는 기존처럼 `CharacterService`가 담당한다.

### 일반 바닥과 계단 이동

계단 타일은 `canEnter: true`인 일반 바닥과 동일하게 취급한다. 공통 검사를 통과하면 다음 이동을 모두 허용한다.

- 일반 타일 ↔ 일반 타일
- 계단 타일 ↔ 계단 타일
- 일반 타일 ↔ 계단 타일
- 계단의 위·아래·왼쪽·오른쪽 출입

계단과 일반 타일 사이의 측면 진입이나 퇴장을 별도로 차단하지 않는다. 계단 옆의 일반 타일이 통과 가능하고 오브젝트가 없다면 양방향으로 이동할 수 있어야 한다.

절벽 통과는 도착 절벽 타일의 `canEnter == false`에서 차단된다. 별도의 elevation 또는 경사 방향 차단을 추가하지 않는다.

```cpp
if (!inside(from) || !inside(to)) return false;
if (std::abs(to.x - from.x) + std::abs(to.y - from.y) != 1) return false;
if (!tileInfo(to).canEnter) return false;
if (objects.blocked(mapX, mapY, to)) return false;
return true;
```

## 인접 맵 전환

`beginNeighbor()`, `readNeighbor()`와 landing 검증에서 elevation 관련 인자와 비교를 모두 제거한다.

인접 맵 착지 조건은 다음뿐이다.

1. 대상 맵이 존재한다.
2. 대응 landing 좌표가 맵 내부다.
3. landing 바닥 타일의 `canEnter`가 true다.
4. landing 셀에 충돌 오브젝트가 없다.

source 셀과 landing 셀의 높이를 비교하지 않는다. 비동기 로딩에서는 필요한 타일 진입 정보와 오브젝트 blocked grid만 값으로 전달하고 manager 내부 컨테이너 참조를 캡처하지 않는다.

맵 경계의 절벽은 `.map`의 `canEnter: false` 타일이 전환을 막는다. 입구 타일은 양쪽 맵에서 직접 연결되도록 리소스가 배치되어 있다.

## CharacterService

플레이어와 NPC의 방향이 있는 실제 이동은 계속 `maps_.canStep(current, next)`를 사용한다.

적용 대상을 유지한다.

- 플레이어 키 입력과 glide 시작
- NPC 랜덤 이동
- NPC route 이동
- NPC radius 제한 이동

맵 밖으로 나가는 입력은 현재처럼 `canStep()` 실패 후 `beginNeighbor(next)`로 넘긴다. 맵 내부에서 절벽이나 오브젝트에 막힌 좌표를 이웃 맵 전환으로 오인하지 않도록 기존 `beginNeighbor()`의 경계 검사를 유지한다.

## 렌더링

렌더링 변경은 없다.

- 경사와 절벽은 바닥 타일로 먼저 그린다.
- 별도의 경사 스프라이트나 높이 오프셋을 추가하지 않는다.
- 카메라, 캐릭터 위치, 오브젝트·캐릭터 Y 정렬, 오브젝트 투명화는 유지한다.

## 테스트 변경

기존 elevation 전용 테스트는 제거한다.

- elevation 파일 파싱·누락·크기·값 검증
- `elevationCount()`
- `elevationAt()`
- 서로 다른 높이의 일반 셀 이동 거부
- 맵 경계 높이 일치·불일치
- `elevationDelta`와 `lowerElevation` 검증

다음 테스트를 유지하거나 추가한다.

### 리소스

- Chapter 1 맵 10개와 경사 6개 로드
- 새 `slope_info.json` 스키마 정상 로드
- `elevationDelta`가 들어오면 알 수 없는 필드로 거부
- 새 `slope_placements.json` 스키마 정상 로드
- `lowerElevation`이 들어오면 알 수 없는 필드로 거부
- 중복 ID, 알 수 없는 slope ID, 경계 밖 배치, 겹침과 맞닿은 경사 거부
- 실제 map 경사 타일 불일치 거부

### 이동

- 일반 바닥 상하좌우 이동 허용
- 절벽 타일 진입 거부
- 경사를 위→아래와 아래→위로 모두 통과 가능
- 같은 경사 내부의 좌우 한 칸 이동 허용
- 계단에서 옆의 일반 타일로 이동 허용
- 옆의 일반 타일에서 계단으로 이동 허용
- 같은 경사 내부의 대각선과 두 칸 이동 거부
- 대각선과 두 칸 이동 거부
- 오브젝트가 막는 셀 진입 거부
- 플레이어와 NPC가 같은 규칙 사용

### 맵 전환

- 통과 가능한 landing으로 전환 허용
- 절벽 landing 전환 거부
- 오브젝트가 막는 landing 전환 거부
- 실제 `MapBounds`의 인접 맵 경계를 순회해 통과 가능한 landing과 차단된 landing 검증
- 비동기 프리로드와 cached neighbor 모두 같은 결과

## 완료 조건

1. 프로젝트가 빌드되고 전체 self-test가 통과한다.
2. 실행 중 `.elevation` 파일을 읽거나 요구하지 않는다.
3. 코드와 테스트에 `elevationAt`, `elevationCount`, `elevationDelta`, `lowerElevation` 의존성이 남지 않는다.
4. 절벽 타일을 직접 통과할 수 없다.
5. 6개 경사는 상하 양방향으로 통과 가능하다.
6. 같은 경사 내부뿐 아니라 계단과 옆의 일반 타일 사이도 양방향 이동이 가능하다.
7. 동쪽 숲의 도로 입구와 인접 맵 전환이 정상 동작한다.
8. 오브젝트 충돌, 부드러운 이동, 카메라, 렌더 순서와 투명화에 회귀가 없다.

작업 완료 후 변경한 코드 파일, 제거한 elevation 관련 구조, 최종 경사 이동 규칙, 맵 전환 판정, 실행한 빌드·테스트와 남은 제한 사항을 보고한다.

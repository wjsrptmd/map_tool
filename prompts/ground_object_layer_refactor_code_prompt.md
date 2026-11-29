# 바닥 타일·오브젝트 레이어 분리 코드 적용 프롬프트

## 목표

현재 한 맵 셀 ID가 바닥과 오브젝트 역할을 동시에 담당하는 구조를 다음처럼 분리한다.

1. `.map` 파일은 풀·길·물 같은 바닥 타일 그리드만 보관한다.
2. `resources/objects/object_info.json`은 오브젝트의 이미지, 크기, 정렬 기준점과 충돌 마스크를 정의한다.
3. `world/object_placements.json`은 chapter와 map별 오브젝트 인스턴스 위치를 보관한다.
4. 렌더링할 때 바닥 전체를 먼저 그린다.
5. 그 후 단일 이미지 오브젝트와 캐릭터를 발 위치 기준으로 함께 Y 정렬하여 그린다.
6. 이동 가능 여부는 바닥 타일과 오브젝트 충돌 마스크를 모두 검사한다.

리소스 파일은 이미 새 구조로 변환되어 있다. 이번 작업에서는 리소스 형식을 다시 바꾸거나 이미지를 재생성하지 말고 C++ 코드와 관련 테스트만 수정한다.

## 현재 리소스

### 바닥 타일 정의

- `resources/maps/map_info.json`
- `tiles`에는 바닥 타일만 존재한다.
- 각 항목 필드는 `id`, `name`, `image`, `canEnter`다.
- 이전 `renderLayer` 필드는 제거되었다.

현재 바닥 ID:

- `00000001`: 풀
- `00000002`: 길
- `00000005`: 물
- `00000007`: 막힘

### 오브젝트 정의와 이미지

- `resources/objects/object_info.json`
- `resources/objects/images/*.png`
- 오브젝트 정의와 이미지는 `maps` 폴더에 두지 않는다.

형식:

```json
{
  "objects": [
    {
      "id": "00000006",
      "name": "6x7 고목",
      "image": "images/ancient_tree.png",
      "size": { "x": 6, "y": 7 },
      "sortAnchor": { "x": 3.0, "y": 7.0 },
      "collision": [
        "000000",
        "000000",
        "000000",
        "000000",
        "000000",
        "000000",
        "111111"
      ]
    }
  ]
}
```

필드 의미:

- `id`: 오브젝트 정의 ID. 바닥 타일 ID와는 별도 네임스페이스다.
- `name`: 로그와 오류 메시지에 사용할 이름이다.
- `image`: `object_info.json`이 있는 `resources/objects` 기준 상대 경로다. 이미지에는 바닥이 포함되지 않으며 투명 배경이다.
- `size.x`, `size.y`: 오브젝트가 차지하는 가로·세로 셀 수다.
- `sortAnchor`: 오브젝트 왼쪽 위 위치를 기준으로 한 타일 단위 정렬 기준점이다.
- `collision`: `size.y`개의 문자열로 구성된 충돌 마스크다.
- `0`: 해당 로컬 셀을 통과할 수 있다.
- `1`: 해당 로컬 셀을 통과할 수 없다.

이미지 픽셀 크기는 반드시 다음과 일치해야 한다.

```text
width  = size.x * globalConfig.tileSize
height = size.y * globalConfig.tileSize
```

### 오브젝트 배치

- `resources/maps/world/object_placements.json`

형식:

```json
{
  "chapter1": {
    "maps": [
      {
        "map": { "x": 0, "y": 0 },
        "objects": [
          {
            "instanceId": "ch1_0_0_ancient_tree_0045",
            "objectId": "00000006",
            "position": { "x": 17, "y": 9 }
          }
        ]
      }
    ]
  }
}
```

- 최상위 `chapters` 래퍼는 없다.
- `position`은 오브젝트 이미지와 충돌 마스크의 왼쪽 위 셀이다.
- `instanceId`는 전체 파일에서 고유해야 한다.
- `objectId`는 `object_info.json`에 존재해야 한다.
- `map.x`, `map.y`는 `.map` 파일명의 좌표 규칙과 같아야 한다. 현재 파일명은 `{mapY}_{mapX}.map`이다.

## 데이터 구조

프로젝트 스타일에 맞춰 이름을 조정할 수 있지만 다음 책임은 분리한다.

```cpp
struct ObjectInfo
{
    std::string name;
    std::filesystem::path image;
    Cell size;
    Vec2 sortAnchor;
    std::vector<std::string> collision;
};

struct ObjectInstance
{
    std::string instanceId;
    std::string objectId;
    Cell position;
};
```

## 매니저 책임 분리

현재 코드는 이전 바닥·오브젝트 레이어 프롬프트가 이미 적용되어 다음 오브젝트 책임이 `MapManger` 안에 들어 있다.

- `ObjectInfo`, `ObjectInstance`, `PlacedObjects`
- `objectInfo_`, `placed_`, `mapBounds_`
- `loadObjectInfo()`, `loadPlacements()`
- `object()`, `objects()`, `landingBlocked()`
- 오브젝트 JSON 검증용 `checkObject()`, `checkObjects()`, `checkPlacements()`, 이미지 크기 검사

이번 작업에서는 이 책임을 새 `ObjectManager`로 이동한다. `MapManger`에 경로만 추가해 계속 소유하게 만들지 않는다.

권장 파일:

```text
src/manager/ObjectManager.hpp
src/manager/ObjectManager.cpp
```

책임:

```text
MapManger       → resources/maps의 바닥 타일, .map, 현재 맵과 인접 맵
ObjectManager   → resources/objects의 정의·이미지, maps/world의 배치·충돌 그리드
CharacterManager → resources/characters의 캐릭터 정의와 인스턴스
Game            → 세 매니저를 조합하여 렌더링
```

`ObjectManager`는 다음 조건을 지킨다.

- 오브젝트 정의는 프로젝트 선택 후 한 번 로드한다.
- 배치는 chapter 단위로 로드한다.
- 현재 맵의 오브젝트 목록을 빠르게 조회할 수 있어야 한다.
- 충돌 검사에서 매번 전체 chapter의 모든 오브젝트를 순회하지 않는다.
- 정의와 배치의 소유권과 수명이 렌더 항목보다 길어야 한다.
- `objectsDir_`는 선택한 프로젝트의 `objects` 폴더다.
- 정의 파일은 `objectsDir_ / "object_info.json"`에서 읽는다.
- 상대 이미지 경로는 `objectsDir_`를 기준으로 안전하게 해석한다.
- `..` 또는 심볼릭 링크 등을 통해 `objectsDir_` 밖으로 나가는 이미지 경로를 거부한다. 기존 `CharacterManager`의 내부 경로 검사 방식을 재사용할 수 있다.
- 배치는 월드 구성 정보이므로 `project / "maps" / "world" / "object_placements.json"`에서 읽는다.
- `ObjectManager`는 현재 맵 좌표 상태를 중복 소유하지 말고 `(mapX, mapY)`로 오브젝트 목록과 충돌 그리드를 조회할 수 있게 한다.

권장 공개 API 예시:

```cpp
class ObjectManager
{
public:
    explicit ObjectManager(float tileSize);
    void loadChapter(int chapter, const std::vector<MapBounds>& maps);
    const ObjectInfo& object(const std::string& id) const;
    const std::vector<ObjectInstance>& objects(int mapX, int mapY) const noexcept;
    bool blocked(int mapX, int mapY, Cell cell) const noexcept;
    std::vector<std::vector<bool>> blockedGrid(int mapX, int mapY) const;
};
```

정확한 생성자 형태는 프로젝트의 초기화 순서에 맞게 조정할 수 있다. 단, `tileSize`를 하드코딩하거나 `map_info.json`을 `ObjectManager`에서 다시 파싱하지 않는다. 공통 설정은 한 번 로드한 값을 전달한다.

`Game`은 `MapManger`, `ObjectManager`, `CharacterManager`를 각각 멤버로 소유한다. 현재 `maps_.object(...)`, `maps_.objects()` 호출은 각각 `objects_.object(...)`, `objects_.objects(maps_.currentMapX(), maps_.currentMapY())` 형태로 변경한다.

`MapManger::walkable()`과 인접 맵 비동기 착지 검사에는 오브젝트 충돌이 계속 필요하다. 순환 소유권을 만들지 말고 다음 중 프로젝트에 가장 작은 방식을 선택한다.

1. `MapManger`가 비소유 `ObjectManager` 참조를 받아 충돌 조회만 위임한다.
2. `Game` 또는 별도 월드 충돌 서비스가 바닥 충돌과 오브젝트 충돌을 조합하고, 인접 맵 검사에 차단 그리드 복사본을 전달한다.

어느 방식을 선택하든 다음을 만족해야 한다.

- 오브젝트 정의·배치 컨테이너의 실제 소유자는 `ObjectManager` 하나뿐이다.
- `MapManger`가 `object_info.json`이나 `object_placements.json`을 직접 파싱하지 않는다.
- 기존 플레이어/NPC 이동 코드가 오브젝트 충돌을 빠뜨리지 않는다.
- 비동기 작업은 `ObjectManager` 내부 컨테이너 참조를 캡처하지 않고 필요한 차단 그리드를 값으로 복사한다.

## JSON 파싱과 검증

현재 프로젝트의 엄격한 JSON 필드 검사를 유지한다.

### resources/objects/object_info.json

다음을 검증한다.

1. 최상위에는 `objects`만 허용한다.
2. 각 오브젝트에는 `id`, `name`, `image`, `size`, `sortAnchor`, `collision`과 선택 필드 `occlusion`만 허용한다.
3. ID와 이름과 이미지 경로는 비어 있으면 안 된다.
4. ID는 중복될 수 없다.
5. `size.x`, `size.y`는 양의 정수다.
6. `sortAnchor.x`, `sortAnchor.y`는 유한한 숫자다.
7. 정렬 기준점은 오브젝트 크기에서 지나치게 벗어나면 안 된다. 현재 데이터는 `0 <= x <= size.x`, `0 <= y <= size.y`다.
8. `collision` 행 개수는 정확히 `size.y`다.
9. 각 충돌 문자열 길이는 정확히 `size.x`다.
10. 충돌 문자열에는 `0`, `1`만 허용한다.
11. 이미지 파일이 `resources/objects` 내부에 존재해야 한다.
12. 텍스처 로드 후 이미지 크기가 `size * tileSize`와 정확히 일치해야 한다.

`occlusion`이 존재하는 경우의 파싱, 인스턴스별 렌더 상태와 반투명 처리 요구사항은 `prompts/object_occlusion_fade_code_prompt.md`를 함께 적용한다. 이 필드를 알 수 없는 필드로 거부하면 안 된다.

오류에는 파일 경로, 오브젝트 ID와 잘못된 필드 또는 행 번호를 포함한다.

### object_placements.json

다음을 검증한다.

1. 요청한 `chapter{n}`이 존재해야 한다.
2. chapter 객체에는 `maps`만 허용한다.
3. map 항목에는 `map`, `objects`만 허용한다.
4. map 좌표는 중복될 수 없다.
5. 인스턴스에는 `instanceId`, `objectId`, `position`만 허용한다.
6. `instanceId`는 전체 파일에서 고유하고 비어 있지 않아야 한다.
7. `objectId`는 존재하는 정의를 참조해야 한다.
8. 위치는 정수이며 오브젝트 전체 크기가 맵 경계 안에 들어와야 한다.
9. 배치 파일에 없는 맵은 빈 오브젝트 목록으로 처리한다.
10. 배치 파일이 참조하는 map 좌표의 `.map` 파일이 실제로 존재해야 한다.

현재 맵 파일의 모든 그리드 ID는 반드시 `map_info.json`의 바닥 타일 ID여야 한다. 오브젝트 ID가 `.map` 안에 들어오면 명확한 오류로 거부한다.

## 기존 renderLayer 제거

이전 구조의 다음 요소를 제거한다.

- `TileRenderLayer`
- `TileInfo::renderLayer`
- `map_info.json`의 `renderLayer` 필수 파싱
- `renderLayer == Object`인 타일을 렌더 큐에 넣는 로직
- 오브젝트 타일 조각을 기준으로 한 Y 정렬 테스트

`TileInfo`는 다시 바닥 정보만 가진다.

```cpp
struct TileInfo
{
    std::string name;
    std::filesystem::path image;
    bool canEnter = false;
};
```

`canEnter == false`라고 해서 오브젝트로 취급하면 안 된다. 물과 막힘 타일은 통과 불가능한 바닥이다.

## 맵 데이터와 바닥 렌더링

`MapData::tiles`를 유지해도 되지만 의미는 바닥 그리드로 한정한다. 가능하면 혼동을 줄이기 위해 `ground` 또는 `groundTiles`로 이름을 변경하고 관련 접근자도 일관되게 수정한다.

렌더링 순서의 첫 단계에서 현재 카메라의 오버스캔 범위에 있는 모든 바닥 셀을 즉시 그린다.

- 모든 유효 셀에는 바닥 타일이 있어야 한다.
- 오브젝트가 있는 셀도 바닥을 먼저 그린다.
- 바닥은 Y 정렬 렌더 큐에 넣지 않는다.
- 기존 카메라 실수 좌표, 공통 `camX`/`camY` 반올림, scissor와 오버스캔 정책을 유지한다.

## 오브젝트 렌더링

오브젝트를 타일 조각으로 분할하지 말고 `ObjectInstance` 하나를 스프라이트 하나로 그린다.

오브젝트 화면 왼쪽 위 위치:

```cpp
screenX = marginX + instance.position.x * tileSize - camX;
screenY = marginY + instance.position.y * tileSize - camY;
```

오브젝트 정렬 기준:

```cpp
objectSortY =
    (instance.position.y + info.sortAnchor.y) * tileSize;
```

`sortAnchor.x`는 현재 Y 정렬에는 필요하지 않더라도 데이터로 보존한다. 이후 상호작용 위치나 정렬 보조 키에 사용할 수 있다.

보이는 오브젝트만 렌더 큐에 넣되, 왼쪽 위 셀 하나만으로 가시성을 판단하면 안 된다. `position`부터 `position + size`까지의 전체 사각형과 카메라 오버스캔 영역이 교차하는지 검사한다. 화면 위쪽에서 시작하지만 수관 일부가 화면에 보이는 큰 나무가 누락되면 안 된다.

오브젝트 텍스처는 이미지 경로 또는 object ID 기준으로 캐시한다.

- 매 프레임 파일을 다시 읽지 않는다.
- texture smoothing은 비활성화한다.
- 크기 검증 후 임의의 런타임 확대·축소를 하지 않는다.
- 투명 알파를 그대로 사용한다.

## 캐릭터와 통합 Y 정렬

바닥을 모두 그린 다음 현재 맵의 오브젝트와 캐릭터를 하나의 렌더 항목 배열에 넣는다.

캐릭터 정렬은 현재 보간된 시각 위치와 발 앵커 계산을 유지한다.

```cpp
actorSortY =
    (visualTileY + 0.5f) * tileSize
    + (frameHeight - anchorY);
```

정렬 순서:

1. `sortY` 오름차순
2. 같은 `sortY`에서는 오브젝트를 먼저, 캐릭터를 나중에 그린다.
3. 오브젝트끼리는 `instanceId`, 캐릭터끼리는 기존 instance 정수 ID 등 안정적인 키를 사용한다.

큰 나무 전체를 하나의 정렬 항목으로 처리해야 한다. 6×7 나무의 42개 조각을 개별 정렬하는 방식으로 되돌아가면 안 된다.

현재의 부드러운 이동을 유지한다.

- 플레이어와 NPC 모두 `CharacterService::slide()`의 보간 위치를 사용한다.
- 카메라에 추가 지수 보간을 넣지 않는다.
- 바닥, 오브젝트와 캐릭터는 동일하게 한 번 반올림한 카메라 오프셋을 사용한다.
- 캐릭터 애니메이션 프레임, anchor와 이동 논리는 바꾸지 않는다.

## 충돌 처리

한 셀의 이동 가능 여부는 다음 두 조건을 모두 만족해야 한다.

```text
ground tile canEnter == true
AND
그 셀을 막는 object collision 값이 없음
```

오브젝트 충돌 검사:

1. 대상 월드 셀을 덮는 현재 맵의 오브젝트 후보를 찾는다.
2. 로컬 좌표를 계산한다.

```cpp
localX = cell.x - instance.position.x;
localY = cell.y - instance.position.y;
```

3. 로컬 좌표가 크기 안에 있고 `collision[localY][localX] == '1'`이면 이동을 막는다.
4. `0`이면 이미지가 그 셀을 덮더라도 통과를 허용한다.

6×7 고목은 위쪽 6개 행을 통과할 수 있고 마지막 행만 막혀야 한다. 캐릭터가 위쪽 행으로 들어가면 나무 전체 스프라이트가 캐릭터보다 뒤에 그려지는 것이 아니라, 정렬 기준선이 나무 하단에 있으므로 캐릭터가 수관 뒤에 자연스럽게 가려져야 한다. 나무 아래쪽에서 캐릭터가 더 큰 Y 기준값을 가지면 캐릭터가 나무 앞에 그려져야 한다.

충돌은 다음 모든 경로에 적용한다.

- 플레이어 이동
- NPC 자동 이동
- 맵 가장자리 이동과 인접 맵 착지 셀 검사
- 테스트나 디버그 이동 가능 검사

현재 인접 맵 비동기 로딩이 바닥 `canEnter` 정보만 복사한다면, 도착 맵의 오브젝트 충돌도 안전하게 검사할 수 있도록 필요한 불변 데이터 또는 미리 계산된 충돌 그리드를 함께 전달한다. 비동기 작업에서 메인 스레드 소유 객체를 안전하지 않게 참조하면 안 된다.

성능과 구현 단순성을 위해 맵별 `blockedByObject[y][x]` 불리언 그리드를 로드 시 미리 계산하는 방식을 권장한다. 원본 충돌 마스크와 결과가 일치해야 하며, 배치 검증 과정에서 맵 경계를 벗어난 마스크를 거부한다.

## 권장 로드 순서

1. `resources/maps/map_info.json`과 global config 로드
2. `resources/objects/object_info.json` 로드 및 정의 검증
3. chapter 선택
4. chapter의 `.map` 파일 로드 및 바닥 ID 검증
5. `object_placements.json`에서 해당 chapter 배치 로드
6. 배치가 참조하는 map 및 object ID 검증
7. `ObjectManager`가 맵별 오브젝트 목록과 오브젝트 충돌 그리드 생성
8. 현재 맵과 인접 맵 프리로드

프로젝트의 실제 생성 순서에 맞춰 조정할 수 있지만, 정의가 준비되기 전에 배치를 검증하거나 맵 크기를 알기 전에 경계를 검증하면 안 된다.

## 테스트 요구사항

기존 자체 검증 또는 테스트 구조에 다음 사례를 추가한다.

### JSON 검증

- 정상 object 정의와 배치 로드
- 알 수 없는 필드 거부
- 누락 필드 거부
- 중복 object ID 거부
- 중복 instanceId 거부
- 존재하지 않는 objectId 거부
- 존재하지 않는 chapter/map 참조 거부
- 0 이하 size 거부
- 잘못된 sortAnchor 타입 거부
- collision 행 수 불일치 거부
- collision 열 수 불일치 거부
- `0`, `1` 이외 문자 거부
- 오브젝트가 맵 경계를 벗어나는 배치 거부
- 이미지 크기와 `size * tileSize` 불일치 거부
- `.map`에 object ID가 들어오면 거부
- `map_info.json`에 이전 `renderLayer`가 들어오면 알 수 없는 필드로 거부

### 충돌

- 통과 가능한 바닥 + 오브젝트 없음: 통과
- 통과 불가능한 바닥 + 오브젝트 없음: 차단
- 통과 가능한 바닥 + collision `1`: 차단
- 통과 가능한 바닥 + collision `0`: 통과
- 6×7 고목의 1~6행: 통과
- 6×7 고목의 7행: 차단
- 인접 맵 착지 셀에 collision `1`: 전환 거부

### 렌더 정렬

- 모든 바닥이 오브젝트와 캐릭터보다 먼저 그려짐
- 오브젝트 위쪽에 있는 캐릭터: 오브젝트가 캐릭터 뒤가 아니라 캐릭터 위에 그려져 수관에 가려짐
- 오브젝트 정렬 기준보다 아래에 있는 캐릭터: 캐릭터가 오브젝트 위에 그려짐
- 동일 sortY에서 오브젝트 후 캐릭터 순서가 안정적임
- 큰 오브젝트가 단일 draw item임
- 화면 밖에서 시작하지만 이미지 일부가 보이는 큰 오브젝트가 culling되지 않음

## 유지해야 할 동작

- `48x48` 타일 크기
- 현재 40×24 맵 형식과 chapter 좌표 규칙
- 부드러운 플레이어/NPC 이동
- 애니메이션 프레임 선택
- 공통 카메라 오프셋과 픽셀 정렬
- 화면 오버스캔과 scissor
- 인접 맵 비동기 프리로드
- character 배치 및 movement JSON 구조
- 맵 가장자리 이동
- 물과 막힘 바닥 충돌

## 완료 조건

다음을 모두 만족해야 완료다.

1. 프로젝트가 빌드되고 기존 테스트와 새 테스트가 통과한다.
2. `map_info.json`의 바닥만 먼저 정상 렌더링된다.
3. `object_placements.json`의 모든 chapter1 오브젝트가 원래 위치에 단일 스프라이트로 표시된다.
4. 바닥이 오브젝트 PNG에 포함되지 않아도 빈 공간이나 검은 사각형이 생기지 않는다.
5. 6×7 고목 아래의 길이 수관 아래로 계속 보인다.
6. 캐릭터가 고목 상단 6행을 걸을 수 있고 수관 뒤에 가려진다.
7. 고목 마지막 행은 통과할 수 없다.
8. 캐릭터가 나무 아래쪽에 있을 때는 나무 앞에 표시된다.
9. 2×2 나무, 3×3 집과 작은 오브젝트도 조각 없이 한 번씩 렌더링된다.
10. 인접 맵 전환과 NPC 이동에도 오브젝트 충돌이 적용된다.
11. 이전 `TileRenderLayer`와 오브젝트 타일 조각 기반 렌더 경로가 남지 않는다.
12. `MapManger`가 오브젝트 정의·배치·충돌 컨테이너를 소유하거나 오브젝트 JSON을 직접 파싱하지 않는다.
13. `ObjectManager`가 `resources/objects`의 정의와 이미지를 로드하고, 배치 파일만 `resources/maps/world`에서 읽는다.

작업 완료 후 변경한 파일, 핵심 설계 결정, 실행한 빌드·테스트와 남은 제한 사항을 보고한다.

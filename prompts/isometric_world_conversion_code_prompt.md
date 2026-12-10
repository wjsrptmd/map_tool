# 게임 전체 대각선 쿼터뷰 전환 코드 구현 프롬프트

## 역할

당신은 C++20, SFML 3, 2D 타일 엔진과 아이소메트릭 렌더링에 숙련된 게임 클라이언트 개발자다.

현재 프로젝트는 전투 화면만 대각선 다이아몬드 방식이고, 필드·탐색 화면은 정사각형 탑다운 방식이다. 기존 필드의 게임 규칙과 맵 데이터를 유지하면서 **필드를 포함한 게임 전체 화면을 동일한 대각선 쿼터뷰 방식으로 전환**하라.

이 문서는 설계 제안서가 아니라 실제 코드 구현 지시서다. 저장소의 현재 코드를 먼저 확인하고, 기존 사용자 변경분을 보존하면서 구현·검증까지 완료하라.

## 최종 목표

- 필드와 전투가 같은 대각선 화면 문법을 사용한다.
- 논리 맵은 기존 `Cell{x, y}` 사각 격자와 상하좌우 4방향 이동을 유지한다.
- 화면에 그릴 때만 논리 좌표를 다이아몬드 좌표로 투영한다.
- 키보드의 상하좌우 입력은 기존 논리 방향을 유지하므로 캐릭터는 화면에서 네 대각선 방향으로 움직인다.
- 마우스 선택, 클릭 이동, 카메라 추적, 오브젝트 가림, Y 정렬도 투영 좌표를 기준으로 정확하게 동작한다.
- 기존 월드 맵 연결, 충돌, 경사, NPC 이동, 대화, 적 접촉 전투 진입 기능을 보존한다.
- 전투에서 이미 검증한 `64×32` 타일, 높이 단계와 캐릭터 방향 매핑 원칙을 필드에도 일관되게 적용한다.

특정 상용 게임의 그래픽이나 코드를 복제하지 않는다. 대각선 쿼터뷰의 좌표계와 렌더링 방식만 사용한다.

## 현재 프로젝트 기준

반드시 실제 저장소를 다시 조사한 뒤 세부 이름을 맞춘다. 현재 확인된 주요 구조는 다음과 같다.

- 게임 모드 전환과 창 생성: `src/Game.*`
- 필드 업데이트·입력·렌더링: `src/field/FieldController.*`
- 카메라: `src/Camera.*`
- 맵 로딩·인접 맵·이동 가능 여부: `src/manager/MapManger.*`
- 맵 데이터: `src/model/MapFile.*`
- 캐릭터 규칙과 애니메이션: `CharacterManager`, `CharacterService`, `Character`
- 배치 오브젝트: `ObjectManager`
- 전투 투영: `src/battle/BattleProjection.*`
- 전투 렌더링: `BattleRenderer`, `BattlePresentation`
- 월드 맵: `resources/maps/world/chapter1/*.map`
- 필드 타일과 오브젝트 메타데이터: 현재 선택 프로젝트의 `map_info.json`, `object_info.json`, `slope_info.json`
- 활성 대각선 타일 메타데이터: `resources/maps/map_info.json`
- 활성 대각선 타일: `resources/maps/images/` (`64×32`)
- 활성 대각선 오브젝트 메타데이터: `resources/objects/object_info.json`
- 활성 대각선 오브젝트: `resources/objects/images/`
- 활성 대각선 필드 캐릭터: 각 캐릭터의 `sprites/idle`, `sprites/walk`
- 리소스 전환 목록: `resources/field_resource_manifest.md`

현재 필드 렌더러는 대략 다음 직교 계산에 의존한다.

```cpp
screenX = margin.x + tileX * tileSize - cameraX;
screenY = margin.y + tileY * tileSize - cameraY;
```

다음 항목에도 직교 가정이 남아 있으므로 단순히 `drawTile()`만 바꾸지 않는다.

- `drawWorld()`의 타일 배치와 표시 범위
- `drawActor()`와 `drawObject()`의 위치
- 캐릭터·오브젝트 정렬 키
- 오브젝트 가림 판정
- `pixelToCell()`과 hover 표시
- 클릭 이동 목표 셀 선택
- `Camera::viewOrigin()`과 화면 중심 추적
- 고정 디자인 화면 크기와 viewport/scissor
- 인접 월드 맵을 화면에 함께 표시하는 좌표
- 경사와 지형 오브젝트의 기준점
- 로딩 화면과 대화 UI가 사용하는 view 복구

## 범위

### 포함

1. 공용 아이소메트릭 투영/역투영 모듈
2. 필드 카메라를 화면 픽셀 좌표 기반 카메라로 전환
3. 필드 타일을 `64×32` 다이아몬드로 렌더링
4. 여러 월드 맵 조각과 경계 이동을 대각선 화면에서 연결
5. 캐릭터의 대각선 4방향 표시와 보간 이동
6. 배치 오브젝트의 발 기준점, 정렬과 가림 처리
7. 마우스 좌표의 정확한 셀 역투영과 hover 표시
8. 화면 범위 계산과 안전한 여유 셀 렌더링
9. 논리 충돌·경로 탐색·NPC AI·대화·전투 진입 기능 보존
10. 전투와 필드 투영 규격의 중복 제거 또는 명시적 공유
11. 기존 맵 데이터와 세이브상 논리 좌표의 호환 유지
12. 자동 테스트, Debug x64 빌드와 실행 smoke test

### 제외

- 논리 8방향 이동
- 카메라 회전
- 자유 높이의 3D 지형
- 실시간 광원과 그림자
- 전투 규칙 재설계
- 모든 그래픽 리소스의 신규 제작
- 기존 `.map` 파일의 셀 좌표 재배치

## 절대 원칙

1. **논리 좌표와 화면 좌표를 분리한다.** 충돌, AI, 경로 탐색, 맵 전환과 대화 판정은 계속 `Cell`을 사용한다.
2. 필드의 대각선 전환 때문에 `CharacterService`의 이동 규칙이나 `MapManger::canStep()`을 화면 좌표 기반으로 바꾸지 않는다.
3. Renderer가 게임 규칙이나 맵 상태를 변경하지 않는다.
4. 화면 투영 공식을 `FieldController`, `Camera`, 마우스 처리에 각각 복제하지 않는다.
5. 기존 전투 투영과 수치가 어긋나는 별도 공식을 만들지 않는다.
6. `64`, `32`, 높이 단계 값을 여러 함수에 하드코딩하지 않는다.
7. 기존 정사각형 리소스를 임의로 찌그러뜨려 최종 대각선 리소스처럼 사용하지 않는다.
8. 새 필드 리소스가 준비되지 않은 경우 누락 경로와 요구 규격을 명확한 오류로 보고한다. 개발용 단색 다이아몬드 fallback은 허용하지만 릴리스 리소스로 취급하지 않는다.
9. 기존 리소스를 삭제하거나 덮어쓰기 전에 복구 가능한 백업을 만든다.
10. 작업 중 발견한 기존 사용자 변경분을 되돌리거나 무관한 코드를 정리하지 않는다.

## 1. 변경 전 백업

다음 항목을 날짜가 포함된 폴더에 **복사**한다. 원본을 이동하거나 삭제하지 않는다.

```text
resources/backup/orthogonal_field_YYYYMMDD/
  maps/
    map_info.json
    slope_info.json
    object_info.json
    world/
  characters/
    <사용 중인 캐릭터의 idle, walk>
  objects/
  manifest.md
```

실제 저장소 경로가 다르면 현재 프로젝트 설정을 따라간다. `manifest.md`에는 원본 경로, 파일 수, 백업 날짜와 목적을 기록한다. 백업 폴더는 런타임 검색 대상에서 제외한다.

## 2. 공용 투영 모듈

전투 전용 `BattleProjection`의 수학을 재사용할 수 있도록 렌더링 공용 계층에 다음과 같은 모듈을 만든다.

권장 경로:

```text
src/render/IsometricProjection.hpp
src/render/IsometricProjection.cpp
```

권장 값 객체:

```cpp
struct IsometricMetrics
{
    float tileWidth = 64.f;
    float tileHeight = 32.f;
    float elevationStep = 16.f;
};

struct IsoPoint
{
    float x = 0.f;
    float y = 0.f;
};
```

논리 셀 중심 투영:

```cpp
screenX = origin.x + (cellX - cellY) * tileWidth * 0.5f;
screenY = origin.y + (cellX + cellY) * tileHeight * 0.5f
        - elevation * elevationStep;
```

필수 API:

```cpp
class IsometricProjection
{
public:
    explicit IsometricProjection(IsometricMetrics metrics);

    IsoPoint project(float cellX, float cellY, float elevation = 0.f) const;
    IsoPoint unproject(float screenX, float screenY, float elevation = 0.f) const;
    bool containsDiamond(IsoPoint point, int cellX, int cellY,
                         float elevation = 0.f) const;
};
```

요구사항:

- 좌표는 셀 중심 기준으로 통일한다.
- 타일 이미지의 원점은 윗면 다이아몬드의 중심 또는 좌상단 중 하나로 명시하고 모든 호출부가 같은 규약을 따른다.
- `unproject()` 결과를 단순 반올림하는 것만으로 셀을 확정하지 않는다.
- 후보 셀 주변을 검사하고 `containsDiamond()`를 통과한 셀만 선택한다.
- 높이가 있는 셀이 겹칠 경우 화면상 앞쪽 윗면부터 검사하여 실제 보이는 셀을 선택한다.
- 공용 모듈은 가능하면 SFML과 게임 규칙에 의존하지 않는다.

`BattleProjection`은 공용 모듈을 내부에 보유하는 얇은 adapter로 바꾸거나 공용 모듈을 직접 사용한다. 한 번에 위험하게 전투 코드를 전부 재작성하지 말고 기존 전투 테스트가 유지되도록 단계적으로 전환한다.

## 3. 필드 좌표와 이동 표현

논리 방향은 기존 정의를 유지한다.

```text
up    = ( 0, -1) = 화면 좌상향
down  = ( 0,  1) = 화면 우하향
left  = (-1,  0) = 화면 좌하향
right = ( 1,  0) = 화면 우상향
```

키 입력, NPC 경로와 클릭 경로는 계속 위 논리 방향을 사용한다. 키를 화면의 수직·수평 방향으로 재해석하지 않는다.

이동 중인 캐릭터는 정수 셀을 순간적으로 바꾸는 방식이 아니라 기존 `CharacterService::slide()`가 제공하는 보간된 `(tileX, tileY)`를 그대로 투영한다.

```cpp
const IsoPoint foot = projection.project(tileX, tileY, elevation);
```

캐릭터 스프라이트는 `foot`에 발 앵커를 맞춘다. 카메라 이동을 적용한 최종 픽셀 위치에서만 반올림하여 떨림을 방지한다.

## 4. 필드 카메라

현재 `Camera::viewOrigin()`이 직교 타일 픽셀을 반환한다면, 카메라 상태를 **투영된 월드 픽셀의 중심점** 기준으로 변경한다.

권장 형태:

```cpp
struct FieldCameraState
{
    float centerX = 0.f;
    float centerY = 0.f;
};

IsoPoint Camera::focusPoint(const IsometricProjection& projection,
                            float tileX, float tileY, float elevation) const;
```

요구사항:

- 플레이어의 보간된 발 위치를 화면 중앙에 추적한다.
- 맵이 화면보다 작으면 맵 bounds의 중앙에 고정한다.
- 카메라 clamp는 `width * tileSize` 직사각형이 아니라 모든 투영 셀과 오브젝트 돌출 영역을 포함한 `worldBounds`를 사용한다.
- 창 크기 변경 후에도 viewport와 마우스 좌표 변환이 일치해야 한다.
- 필드와 전투 모두 같은 디자인 영역과 margin 규약을 사용한다.
- 카메라 좌표는 정수로 조기에 자르지 않는다. 최종 draw 직전에만 픽셀 스냅을 적용한다.

## 5. 월드 맵과 인접 맵 배치

`.map` 파일의 셀 배열과 맵 좌표는 변경하지 않는다.

여러 맵 조각을 함께 그릴 때 먼저 각 맵의 논리 월드 오프셋을 계산한다.

```cpp
worldCellX = mapLogicalOriginX + localCellX;
worldCellY = mapLogicalOriginY + localCellY;
```

그 후 `worldCellX`, `worldCellY`를 한 번만 투영한다. 각 맵을 개별 화면 사각형으로 배치한 뒤 회전시키는 방식은 금지한다.

인접 맵의 크기가 같다는 기존 가정이 있다면 검증 코드로 명시한다. 크기가 다를 수 있다면 `MapBounds`에서 누적 논리 원점을 계산하고 경계 셀의 착지 좌표가 기존과 동일하게 유지되도록 한다.

`MapManger::beginNeighbor()`, `pollNeighbor()`, `readNeighbor()`의 논리 이동과 비동기 로딩은 보존한다. 변경 대상은 화면 배치와 culling 계산이다.

## 6. 필드 타일 렌더링

기본 윗면 타일 리소스 계약:

```text
크기: 64×32 PNG
배경: 투명
셀 중심: 이미지 (32, 16)
스무딩: false
```

타일 메타데이터는 기존 `TileInfo`를 확장하거나 별도 필드용 카탈로그를 둔다.

```cpp
struct FieldTileVisual
{
    std::filesystem::path topImage;
    std::filesystem::path cliffLeftImage;   // 선택
    std::filesystem::path cliffRightImage;  // 선택
};
```

렌더링 순서:

1. 화면에 들어오는 논리 셀 후보를 수집한다.
2. 논리 `x + y`, elevation과 안정적인 tie-breaker로 정렬한다.
3. 필요한 절벽 측면을 먼저 그린다.
4. 다이아몬드 윗면을 그린다.
5. 지형 위 오브젝트와 캐릭터는 별도 통합 draw queue에서 그린다.

정렬 비교는 부동소수점 값 하나에만 의존하지 말고 다음과 같은 안정적인 키를 사용한다.

```text
primary   = projectedFootY
secondary = projectedFootX 또는 logical x + y
kind      = terrain side < tile top < ground object < actor < tall foreground
stable id = instanceId 또는 원래 삽입 순서
```

화면 culling은 기존 `viewColumns × viewRows`만 순회하지 않는다. 화면 네 모서리를 역투영해 후보 셀 범위를 구하고, 캐릭터·높은 오브젝트가 잘리지 않도록 최소 2~4셀의 overdraw를 둔다. 초기 구현은 현재 로드된 맵 전체를 정렬해도 되지만, 올바른 결과를 만든 뒤 범위를 최적화한다.

## 7. 필드 캐릭터 리소스와 방향 매핑

필드 캐릭터도 전투와 같은 두 원본+수평 반전 전략을 사용할 수 있게 한다.

권장 상태/방향:

```text
sprites/idle/front.png
sprites/idle/back.png
sprites/walk/front.png
sprites/walk/back.png
```

논리 방향 매핑은 프로젝트 전투 구현과 동일한 규약을 단일 helper로 관리한다. 현재 전투에서 사용하는 매핑이 다음과 같다면 필드도 그대로 적용한다.

```text
down  -> front, mirror=false
right -> front, mirror=true
left  -> back,  mirror=false
up    -> back,  mirror=true
```

단, 실제 활성 리소스의 얼굴 방향을 먼저 시각적으로 확인하고 매핑이 반대라면 helper의 표를 한 곳에서 수정한다.

요구사항:

- `Character`의 논리 direction 문자열은 `up/down/left/right`로 유지한다.
- 렌더링 계층이 리소스 variant와 `mirrorX`를 결정한다.
- 수평 반전 시 발 앵커 위치가 변하지 않도록 origin과 음수 scale을 함께 처리한다.
- 필드 idle/walk가 아직 준비되지 않은 캐릭터는 명시적 오류 또는 개발용 호환 정책을 사용한다.
- 기존 직교 이미지를 자동으로 대각선 원본으로 간주하지 않는다.
- 애니메이션 프레임 수, FPS, loop와 `frameWidth × frameHeight` 검증을 유지한다.

## 8. 오브젝트 배치와 정렬

현재 오브젝트가 `position * tileSize` 좌상단 배치와 직사각형 이미지 크기를 전제로 한다면 다음 메타데이터를 추가한다.

```cpp
struct ObjectVisualAnchor
{
    float footX = 0.5f; // footprint 내부 셀 단위
    float footY = 1.0f;
    float pixelX = 0.f; // 이미지 내부 발 앵커 보정
    float pixelY = 0.f;
};
```

권장 JSON 예:

```json
{
  "id": "tree_01",
  "size": [2, 2],
  "image": "objects/tree_01.png",
  "anchor": [64, 120],
  "sortFoot": [1.0, 1.75],
  "occlusion": {
    "mask": ["00", "11"],
    "alpha": 128,
    "fadeSpeed": 10
  }
}
```

배치 규칙:

- `position`은 계속 논리 footprint의 좌상단 셀이다.
- `sortFoot`을 논리 월드 셀 좌표에 더한 뒤 투영한 Y를 정렬 기준으로 사용한다.
- 이미지의 `anchor`를 투영된 발 위치에 맞춘다.
- 이미지 크기를 `size.x * tileWidth`, `size.y * tileHeight`로 강제하지 않는다.
- 충돌 footprint와 시각 이미지 크기를 분리한다.
- 같은 정렬 깊이에서는 `instanceId` 또는 원본 순서로 결과를 고정한다.

## 9. 오브젝트 가림과 투명화

기존 `objectCoversPlayer()`가 직교 화면 사각형과 직교 sort Y를 사용한다면 대각선 방식으로 교체한다.

가림 조건:

1. 플레이어와 오브젝트가 같은 맵에 있다.
2. 플레이어의 논리 셀이 오브젝트의 occlusion footprint/mask에 포함된다.
3. 오브젝트의 투영된 sort foot이 플레이어 발보다 앞에 있다.
4. 필요하면 실제 스프라이트 화면 bounds가 플레이어 스프라이트 bounds와 겹친다.

첫 단계에서는 논리 mask + 투영 depth 조합을 진실의 원천으로 사용한다. 기존 alpha 보간, fade speed와 상태 초기화 방식은 유지한다.

## 10. 마우스 역투영과 클릭 이동

입력 좌표 변환 순서:

```text
window pixel
→ 현재 SFML view/viewport의 design 좌표
→ margin 제거
→ 카메라의 투영 월드 픽셀 좌표 복원
→ IsometricProjection::unproject
→ 후보 다이아몬드 포함 검사
→ 논리 Cell
```

요구사항:

- letterbox 영역 클릭은 무시한다.
- 현재 맵 밖, 아직 로드되지 않은 인접 맵과 UI 영역 클릭은 무시한다.
- `pixelToCell()`, `onMouseMove()`와 `onMousePress()`가 같은 변환 helper를 사용한다.
- 높이가 있는 지형에서는 화면상 가장 앞에 보이는 유효 셀을 선택한다.
- hover는 정사각형 테두리가 아니라 타일과 같은 다이아몬드 overlay로 그린다.
- blocked, walkable, interactable, enemy의 기존 색상 의미를 유지한다.
- 클릭 이동 경로 탐색 자체는 기존 논리 `Cell` BFS/A*를 유지한다.

## 11. 경사와 높이

현재 필드의 `SlopeInfo`, `SlopeInstance`, `TerrainData`와 실제 이동 규칙을 조사한다. 기존 필드 경사가 단순한 시각 오브젝트라면 이번 작업에서 전투 높이 규칙을 무리하게 이식하지 않는다.

1단계 필수 목표:

- 기존 경사 충돌과 이동 결과를 보존한다.
- 경사 이미지를 대각선 배치 규약에 맞춰 렌더링한다.
- `SlopeLowerEdge`와 화면 방향의 관계를 한 곳에서 변환한다.

2단계 확장 가능 구조:

- 맵 셀별 elevation
- `front-left`, `front-right` 절벽 측면
- 방향성 경사로 높이 1단계 연결

높이를 도입한다면 전투와 같은 `elevationStep`과 traversal helper를 공유하되, 이번 전환과 별개의 테스트 가능한 커밋 단위로 구현한다. 화면 전환과 이동 규칙 변경을 한 번에 섞지 않는다.

## 12. 필드 화면 크기와 UI

현재 창 크기를 다음처럼 직교 타일 수로 계산하는 코드를 제거한다.

```cpp
viewColumns * tileSize
viewRows * tileSize
```

필드 디자인 영역은 명시적인 픽셀 크기로 설정한다.

권장 예:

```cpp
struct FieldViewConfig
{
    float designWidth = 1024.f;
    float designHeight = 576.f;
    float uiBottom = 0.f;
};
```

기존 프로젝트의 체감 화면 크기를 유지해야 한다면 현재 설정에서 한 번 계산해 기본값으로 마이그레이션한다.

- 필드 월드 view와 UI view를 분리한다.
- 대화창은 투영·카메라의 영향을 받지 않는 UI view에서 그린다.
- loading 화면도 UI view를 명시적으로 설정한다.
- draw 함수 종료 시 이전 view를 복구한다.
- resize 후 화면 비율 유지와 마우스 좌표 변환이 동일한 viewport helper를 사용한다.

## 13. 코드 구조 권장안

필드 렌더링 책임이 `FieldController`에 과도하게 집중되어 있으므로 최소한 다음 구조로 분리한다.

```text
FieldController
 ├─ 입력과 필드 업데이트
 ├─ 클릭 이동 상태
 └─ FieldRenderer 호출

FieldRenderer
 ├─ IsometricProjection
 ├─ FieldTileAssets
 ├─ FieldCharacterAssets
 ├─ FieldObjectAssets
 ├─ draw queue 구성
 └─ 월드 렌더링

FieldViewTransform
 ├─ 카메라
 ├─ viewport/letterbox
 ├─ windowToWorld
 └─ worldToScreen
```

프로젝트 규모상 한 번에 클래스를 모두 분리하는 것이 위험하면 다음 순서를 따른다.

1. 공용 투영과 view transform을 먼저 분리한다.
2. `FieldController` 내부 렌더링을 새 helper로 전환한다.
3. 동작 검증 후 `FieldRenderer`와 asset cache를 추출한다.

`FieldController`가 규칙, 투영 수학, 텍스처 캐시와 draw queue를 계속 모두 소유하는 최종 구조는 피한다.

## 14. 단계별 구현 순서

### 단계 A — 기준선과 백업

- 현재 Debug x64 빌드
- 필드 이동, 클릭 이동, NPC, 대화, 전투 진입 smoke test
- 직교 필드 리소스 백업

### 단계 B — 공용 투영

- `IsometricProjection` 구현
- project/unproject/diamond 포함 테스트
- `BattleProjection`이 동일 수학을 사용하도록 연결
- 전투 회귀 테스트

### 단계 C — 타일과 카메라

- 필드 카메라를 투영 픽셀 중심으로 전환
- 다이아몬드 타일 렌더링
- world bounds, culling과 인접 맵 배치
- UI view 분리

### 단계 D — 캐릭터와 오브젝트

- 보간 좌표를 투영해 캐릭터 배치
- 두 원본+반전 방향 매핑
- 오브젝트 anchor와 sort foot
- 통합 draw queue와 안정적 정렬
- 가림 alpha 처리

### 단계 E — 입력

- window/design/world 좌표 변환 통합
- 정확한 `pixelToCell()`
- 다이아몬드 hover
- 클릭 이동, NPC/적 클릭 회귀 확인

### 단계 F — 경사와 마무리

- 기존 경사 렌더링 변환
- 누락 리소스 진단 개선
- 성능과 화면 가장자리 점검
- 전체 빌드와 smoke test

각 단계가 빌드 가능한 상태여야 한다. 모든 변경을 한 번에 작성한 뒤 마지막에 처음 빌드하는 방식은 피한다.

## 15. 필수 테스트

### 투영 단위 테스트

- `(0,0)`, 양수·음수 좌표와 소수 좌표 project 결과
- `unproject(project(x,y))` 왕복 오차
- 네 꼭짓점과 경계 안팎의 diamond 포함 검사
- 전투 adapter와 공용 투영 결과 일치

### 화면 좌표 테스트

- viewport 중앙과 letterbox 포함 window-to-design 변환
- 카메라 이동 전후 같은 셀 선택
- 다이아몬드 경계에서 인접 셀 선택
- 맵 경계와 인접 맵 셀 선택

### 렌더 정렬 테스트

- 같은 대각선 줄의 두 캐릭터
- 큰 나무 앞/뒤로 이동하는 플레이어
- 다중 셀 오브젝트와 NPC
- 같은 sort Y의 안정적 순서
- 화면 위쪽으로 돌출된 스프라이트 culling

### 기능 회귀 테스트

- 키보드 네 방향 이동
- 이동 중 애니메이션과 발 앵커
- 클릭 이동과 hover 상태
- NPC 자동 이동
- NPC 대화
- 적 접촉과 전투 진입
- 전투 종료 후 같은 필드 위치 복귀
- 월드 맵 네 경계 전환
- resize 이후 렌더링과 마우스 선택
- 기존 전투 맵과 전투 캐릭터 렌더링

## 16. 완료 조건

다음 조건을 모두 충족해야 완료다.

- 필드의 모든 바닥 타일이 대각선 다이아몬드로 표시된다.
- 플레이어와 NPC가 논리 좌표를 유지하면서 화면에서 대각선으로 이동한다.
- 정지·이동 애니메이션의 방향과 수평 반전이 올바르다.
- 카메라가 플레이어 발 위치를 안정적으로 추적하며 떨리지 않는다.
- 큰 오브젝트의 앞뒤 정렬과 가림 투명화가 자연스럽다.
- 마우스 hover와 클릭 이동이 보이는 다이아몬드 셀과 일치한다.
- 인접 맵 이동, NPC, 대화와 전투 진입이 기존처럼 작동한다.
- 전투 화면의 투영과 방향 매핑에 회귀가 없다.
- 모든 활성 이미지의 경로, 크기와 프레임 수 검증이 통과한다.
- `Debug|x64` 전체 빌드가 경고 0개, 오류 0개다.
- 기존 직교 필드 리소스가 백업 폴더에 보존되어 있다.

## 17. 작업 결과 보고 형식

구현 후 다음을 보고한다.

1. 추가·수정한 파일 목록
2. 공용 투영과 필드 카메라의 최종 구조
3. 캐릭터 방향 매핑 표
4. 오브젝트 anchor/sort 규약과 JSON 변경점
5. 기존 맵·리소스 호환 정책
6. 실행한 테스트와 결과
7. 아직 대각선 리소스가 없어 fallback을 사용하는 항목
8. 다음 리소스 제작 단계에서 필요한 이미지 목록과 정확한 규격

## 구현 시 주의할 실패 사례

- 타일만 다이아몬드로 바꾸고 캐릭터·마우스·카메라는 직교 계산을 유지하는 부분 전환
- `screenY`만으로 정렬해 같은 대각선의 오브젝트가 프레임마다 뒤집히는 문제
- 수평 반전 후 캐릭터 발이 옆 셀로 밀리는 문제
- 카메라 좌표를 정수로 잘라 이동 시 흔들리는 문제
- hover가 보이는 타일이 아니라 인접 타일을 선택하는 문제
- 큰 오브젝트 이미지 크기를 논리 footprint 크기와 동일시하는 문제
- 화면 밖 타일을 너무 일찍 제거해 나무 윗부분이나 절벽이 잘리는 문제
- 필드와 전투가 서로 다른 방향 매핑을 사용해 전환 시 캐릭터가 반대로 보이는 문제
- 백업 리소스가 런타임 검색에 포함되는 문제
- 화면 전환과 elevation 이동 규칙을 동시에 바꿔 회귀 원인을 찾기 어려워지는 문제

우선 정확한 투영, 입력과 정렬을 완성하고, 성능 최적화와 고급 높이 표현은 그 다음 단계에서 수행하라.

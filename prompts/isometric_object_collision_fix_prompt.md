# 대각선 필드 오브젝트 충돌·정렬 보정 코드 구현 프롬프트

## 역할

당신은 C++20, SFML 3, 논리 타일 충돌과 아이소메트릭 렌더링에 숙련된 게임 클라이언트 개발자다.

현재 필드는 `64×32` 대각선 다이아몬드 뷰로 전환되었지만 오브젝트 충돌·정렬 데이터 일부가 과거 직교 화면의 의미를 유지하고 있다. 현재 저장소와 `resources/objects/object_info.json`을 먼저 확인하고, 이미 적용된 JSON 변경을 보존하면서 코드 수정·검증까지 완료하라.

## 핵심 결론

대각선 뷰에서도 충돌의 진실의 원천은 기존 논리 `Cell{x,y}` 사각 격자다.

```text
instance.position + collision의 local cell → blocked world Cell
```

따라서 `ObjectManager::blocked()`, `MapManger::canStep()`과 4방향 논리 이동을 회전하거나 화면 좌표 기반으로 바꾸지 않는다. 수정 대상은 다음 세 가지다.

1. 이미지 픽셀 `anchor`와 논리 배치점의 일치
2. 다중 셀 오브젝트의 앞뒤 정렬 깊이 계산
3. 충돌·가림 마스크를 화면에서 확인할 수 있는 디버그 표시

## 현재 리소스 계약

활성 파일:

```text
resources/objects/object_info.json
resources/objects/images/
resources/maps/world/object_placements.json
```

수정 전 JSON 백업:

```text
resources/backup/object_collision_before_iso_fix_20261210/
```

현재 9개 오브젝트에는 모두 명시적 픽셀 `anchor`가 설정되어 있다. `sortAnchor`는 이미지의 `anchor`를 붙일 **footprint 내부 논리 배치점**으로 사용한다.

```json
{
  "size": { "x": 3, "y": 3 },
  "anchor": [72, 144],
  "sortAnchor": { "x": 1.0, "y": 2.0 },
  "collision": [
    "000",
    "111",
    "111"
  ]
}
```

`position`은 논리 footprint 바운딩 박스의 좌상단 셀이다. 이미지 화면 좌상단이 아니다.

## 확인된 구조 문제

현재 `FieldController::drawObject()`는 `sortAnchor`를 다음 두 목적으로 동시에 사용한다.

- 이미지 `anchor`를 붙일 논리 위치
- 오브젝트 전체의 단일 draw sort 깊이

이미지 배치점으로 사용하는 것은 맞지만, 3×3 이상 오브젝트의 정렬 깊이를 중앙 배치점 하나로 결정하면 오브젝트의 서로 다른 가장자리를 지나는 캐릭터와 앞뒤 관계가 틀릴 수 있다.

예를 들어 4×3 건물의 충돌 셀은 여러 `x+y` 깊이에 걸쳐 있다. 중앙 하단점 하나만 정렬 키로 사용하면 한쪽에서는 플레이어가 건물 앞에 있는데 뒤로 그려지고, 반대쪽에서는 건물 뒤에 있는데 앞으로 그려질 수 있다.

## 절대 원칙

1. 논리 collision 마스크를 화면에서 45도 회전해 별도 배열로 만들지 않는다.
2. 충돌 판정에 SFML 좌표나 스프라이트 pixel bounds를 사용하지 않는다.
3. 이미지 alpha를 런타임 충돌 판정의 진실의 원천으로 사용하지 않는다.
4. `anchor`, `sortAnchor`, collision과 occlusion의 역할을 섞지 않는다.
5. 오브젝트 이미지 크기를 `size × tileSize`로 강제하지 않는다.
6. `object_placements.json`의 위치를 일괄 변환하지 않는다. 디버그 표시로 확인된 인스턴스만 조정한다.
7. 기존 사용자 변경분과 백업을 보존한다.

## 1. JSON 로드 검증 강화

`ObjectManager`의 오브젝트 정의 로더를 다음 기준으로 강화한다.

- 모든 활성 오브젝트에 `anchor: [pixelX, pixelY]`를 필수로 요구한다.
- `anchor.x`는 `0..imageWidth`, `anchor.y`는 `0..imageHeight` 범위여야 한다. 이미지 바로 아래쪽 발 기준점은 `y == imageHeight`를 허용한다.
- `sortAnchor.x`는 `0..size.x-1`, `sortAnchor.y`는 `0..size.y-1` 범위의 footprint 내부 위치로 제한한다. 소수 좌표는 허용한다.
- `collision`과 `occlusion.mask` 행·열 크기가 `size`와 정확히 일치해야 한다.
- collision에 최소 한 셀이 필요한 것은 아니다. 통과 가능한 풀처럼 전부 `0`인 오브젝트를 허용한다.
- 이미지 파일 존재와 크기 0 여부를 계속 검증한다.

`ObjectVisualAnchor::explicitPixels` fallback은 마이그레이션이 끝났으므로 제거하거나, 최소한 활성 리소스에서 누락 시 즉시 오류로 처리한다.

## 2. 이미지 배치

오브젝트 이미지 배치는 현재와 같은 개념을 유지한다.

```cpp
const float footX = instance.position.x + info.sortAnchor.x;
const float footY = instance.position.y + info.sortAnchor.y;
const IsoPoint foot = projection.project(footX, footY, elevation);

sprite.setOrigin({info.visualAnchor.pixelX, info.visualAnchor.pixelY});
sprite.setPosition(worldToDesign(foot));
```

`sortAnchor` 이름은 기존 JSON 호환을 위해 유지할 수 있지만, 코드 주석에는 이것이 이미지의 논리 배치점이라는 사실을 명확히 기록한다.

## 3. 정렬 깊이 분리

이미지 배치 위치와 draw sort 깊이를 별도 함수로 계산한다.

권장 API:

```cpp
float objectSortDepth(
    const ObjectInstance& instance,
    const ObjectInfo& info,
    const IsometricProjection& projection);
```

초기 규칙:

1. `collision == '1'`인 모든 셀 중심을 월드 좌표로 투영한다.
2. 그중 가장 큰 projected Y를 오브젝트의 front depth로 사용한다.
3. 막힌 셀이 하나도 없는 장식 오브젝트는 `position + sortAnchor`의 projected Y를 사용한다.
4. 같은 depth에서는 `kind`, projected X, `instanceId`로 안정적인 tie-break를 적용한다.
5. 캐릭터는 기존처럼 발 위치의 projected Y를 사용한다.

단일 스프라이트로 표현되는 매우 넓은 오브젝트는 완벽한 부분 교차 정렬이 불가능하다. 이번 구현에서는 front depth 기준으로 일관된 결과를 만들고, 추후 필요하면 건물의 지붕/본체를 레이어로 분리한다.

`drawObject()`의 배치점은 그대로 유지하고, `WorldDraw::sortY`를 구성할 때만 `objectSortDepth()`를 사용한다.

## 4. 가림 처리

`occlusion.mask`는 플레이어가 오브젝트 뒤에 있을 때 투명화할 논리 셀이다. 충돌 마스크와 별도로 유지한다.

- 플레이어 셀이 occlusion mask의 `1`에 포함되는지 검사한다.
- 깊이 비교에는 기존 중앙 `sortAnchor`가 아니라 `objectSortDepth()` 또는 별도의 명확한 front depth helper를 사용한다.
- 플레이어가 오브젝트의 front depth보다 앞에 있으면 fade하지 않는다.
- 이동 보간 중에는 플레이어의 보간된 논리 좌표를 투영해 비교한다.
- 나무와 고목의 기존 fade speed와 alpha는 보존한다.

## 5. 충돌 디버그 오버레이

Debug 모드에서 키 하나로 오브젝트 디버그 표시를 켜고 끌 수 있게 한다. 기존 키 시스템과 충돌하지 않는 액션을 추가하거나 디버그 전용 상수로 관리한다.

각 인스턴스에 표시할 항목:

- footprint 전체: 얇은 흰색 다이아몬드 외곽선
- `collision == 1`: 반투명 빨간 다이아몬드
- `collision == 0`: 선택적으로 매우 옅은 초록 외곽선
- `occlusion.mask == 1`: 반투명 파랑 또는 보라 다이아몬드
- `position`: 흰색 점
- `position + sortAnchor`: 노란색 점
- `objectSortDepth`를 만든 최전방 충돌 셀: 주황색 표시
- 가능하면 `instanceId`, `objectId` 텍스트

모든 셀 중심은 일반 타일과 같은 공용 투영으로 계산한다.

```cpp
Cell worldCell{
    instance.position.x + localX,
    instance.position.y + localY
};
IsoPoint center = projection.project(worldCell.x, worldCell.y);
```

디버그 overlay는 시각화만 하며 `blockedGrid`를 변경하지 않는다. `cameraZoom`, letterbox와 resize에서도 타일에 고정되어야 한다.

## 6. 충돌 판정 경로 정리

다음 호출 흐름을 하나의 진실의 원천으로 유지한다.

```text
ObjectManager::loadChapter
  → collision mask를 blocked grid에 굽기

MapManger::canStep / walkable
  → ObjectManager::blocked

CharacterService / 클릭 경로 탐색 / NPC 이동
  → MapManger의 동일 이동 판정 사용
```

`FieldController`에서 `maps_.walkable(cell)`을 호출한 뒤 `objects_.blocked()`를 다시 검사하는 중복이 있다면 의미를 확인하고 제거한다. 필드 hover와 실제 이동이 서로 다른 판정을 사용하지 않게 한다.

## 7. 현재 JSON 보정값 검증

현재 `object_info.json`에는 다음 방향으로 보정이 적용되어 있다.

- 1×1 오브젝트: 논리 배치점 `(0,0)`
- 2×2 오브젝트: 하단 두 셀의 중앙 `(0.5,1.0)`
- 3×3 건물: 하단 중앙 `(1.0,2.0)`
- 4×3 건물: 하단 중앙 `(1.5,2.0)`
- 6×7 고목: 하단 중앙 `(2.5,6.0)`
- 큰 집: 최상단 행을 통과 가능하게 하고 아래 두 행을 차단
- 고목: 몸통 중앙과 넓은 뿌리 셀만 차단

이 값은 1차 보정이다. 디버그 overlay로 실제 이미지와 비교한 뒤 다음 경우에만 JSON을 추가 수정한다.

- 빨간 셀이 실제 벽·몸통·바위 바닥과 명백하게 어긋남
- 출입구가 막혀야 하는데 열려 있거나 그 반대
- 오브젝트 이미지의 발점이 노란 anchor 점과 어긋남

JSON을 추가 수정하면 변경 전후 마스크와 이유를 결과 보고에 남긴다.

## 8. 필수 테스트

### 데이터/단위 테스트

- 1×1, 2×2, 3×3 collision mask가 올바른 world cell에 구워짐
- 여러 오브젝트의 collision이 합쳐질 때 blocked 상태 유지
- collision이 전부 0인 장식 오브젝트
- anchor 범위 오류, 마스크 크기 오류 즉시 거부
- `objectSortDepth()`가 가장 앞쪽 막힌 셀의 projected Y를 반환
- 같은 depth에서 정렬 결과가 프레임마다 바뀌지 않음

### 필드 smoke test

- 바위 네 방향 접근
- 큰 나무의 줄기·뿌리 주변 이동
- 작은 오두막과 3×3/4×3 건물 주변 이동
- 고목의 중앙 몸통과 바깥쪽 빈 공간 이동
- 클릭 이동과 키보드 이동의 충돌 결과 일치
- NPC가 오브젝트를 통과하지 않음
- 나무 뒤 플레이어 fade와 앞쪽 표시
- 줌 0.5 / 1 / 2에서 overlay와 오브젝트 정렬 유지
- 전투 진입과 복귀 후 blocked grid 유지

## 완료 조건

- 보이는 오브젝트 바닥과 빨간 충돌 다이아몬드가 합리적으로 일치한다.
- 논리 collision 배열을 화면 방향에 맞춰 임의 회전하지 않는다.
- 이미지 배치 anchor와 draw sort depth가 코드에서 별도로 계산된다.
- 키보드, 클릭 이동과 NPC가 같은 blocked grid를 사용한다.
- 큰 오브젝트 앞뒤에서 캐릭터 draw order가 일관된다.
- 활성 경로는 계속 `object_info.json`, `images/`, `object_placements.json`이다.
- Debug x64 빌드가 경고 0개, 오류 0개다.

## 결과 보고

1. 수정한 코드와 JSON 파일
2. 최종 anchor·sortAnchor·collision 표
3. `objectSortDepth()` 규칙
4. 디버그 overlay 조작 키와 색상 의미
5. 실제 이동·정렬·가림 테스트 결과
6. 추가 조정한 배치 인스턴스와 이유
7. 단일 대형 스프라이트 정렬에 남은 한계

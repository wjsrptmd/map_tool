# 오브젝트 뒤 캐릭터 가림 및 Y축 정렬 코드 적용 프롬프트

## 목표

현재 모든 맵 타일을 먼저 그리고 캐릭터를 마지막에 그리는 방식을 수정한다. 풀과 길 같은 바닥은 항상 캐릭터 아래에 그리고, 나무·바위·집 같은 오브젝트와 캐릭터는 월드 Y축의 발 위치를 기준으로 함께 정렬한다.

결과적으로 다음 동작이 필요하다.

- 캐릭터의 발이 오브젝트 기준선보다 위에 있으면 오브젝트 뒤에 가려진다.
- 캐릭터의 발이 오브젝트 기준선보다 아래에 있으면 오브젝트 앞에 표시된다.
- 이동 중인 플레이어와 NPC는 논리 타일 좌표가 아니라 보간된 시각 좌표로 정렬된다.
- 현재 구현된 부드러운 플레이어 이동, 공통 카메라 오프셋, 픽셀 반올림과 오버스캔을 유지한다.

이번 작업에서는 C++ 코드, 테스트와 `resources/maps/map_info.json`의 렌더 레이어 필드만 수정한다. 이미지 파일, `.map` 파일, 캐릭터 JSON과 배치 JSON은 수정하지 않는다.

## 현재 구조

- 월드 렌더링: `src/Game.cpp`의 `Game::drawGame()`
- 타일 메타데이터: `src/manager/MapManger.hpp`의 `TileInfo`
- 타일 정보 파싱: `src/manager/MapManger.cpp`의 `loadTileInfo()`
- 타일 정의: `resources/maps/map_info.json`
- 캐릭터 시각 위치: `CharacterService::slide(int actorInstance, ...)`
- 캐릭터 프레임 크기와 앵커: `CharacterManager`와 `Character`
- 카메라 실수 원점: `Camera::viewOrigin()`

현재 `Game::drawGame()`은 다음 작업을 이미 수행한다.

- 보간된 플레이어 좌표로 카메라 원점을 계산한다.
- 공통 카메라 픽셀 오프셋 `camX`, `camY`를 한 번 반올림한다.
- 화면보다 상하좌우 한 칸 넓게 타일을 그린다.
- 캐릭터 위치에 같은 카메라 오프셋을 적용한다.

이 구조를 유지한다. 캐릭터와 오브젝트에 서로 다른 카메라 반올림을 적용하거나 카메라 지수 보간을 추가하지 않는다.

## map_info.json 변경

각 타일 항목에 필수 문자열 필드 `renderLayer`를 추가한다.

허용 값은 다음 두 개뿐이다.

- `ground`: 항상 캐릭터와 오브젝트보다 먼저 그리는 바닥 타일
- `object`: 캐릭터와 함께 Y축 정렬하는 오브젝트 타일

`canEnter` 값을 이용해 renderLayer를 추론하지 않는다. 물처럼 진입할 수 없지만 바닥으로 그려야 하는 타일이 있기 때문이다.

현재 타일의 권장 분류는 다음과 같다.

### ground

- `00000001` 풀
- `00000002` 길
- `00000005` 물
- `00000007` 막힘

### object

- `00000003` 나무
- `00000004` 바위
- `00000006` 집
- `00000008`~`00000011` 큰 나무 조각
- `00000012`~`00000020` 큰 집 조각

예시:

```json
{
  "id": "00000003",
  "name": "나무",
  "image": "images/tree.png",
  "canEnter": false,
  "renderLayer": "object"
}
```

## TileInfo 변경

문자열을 렌더링 코드 전체에 전달하지 말고 enum으로 파싱하는 것을 권장한다.

```cpp
enum class TileRenderLayer
{
    Ground,
    Object
};

struct TileInfo
{
    std::string name;
    std::filesystem::path image;
    bool canEnter = false;
    TileRenderLayer renderLayer = TileRenderLayer::Ground;
};
```

이름은 프로젝트 스타일에 맞게 조정할 수 있다.

파싱 요구사항:

1. `renderLayer`는 모든 타일의 필수 필드다.
2. 문자열이 아니면 파일 경로와 타일 ID가 포함된 오류를 발생시킨다.
3. `ground`, `object` 이외의 값은 거부한다.
4. 현재 엄격한 알 수 없는 필드 검사에 `renderLayer`를 추가한다.
5. `canEnter`와 렌더 레이어는 독립적으로 보관한다.
6. 인접 맵 비동기 로딩에 전달하는 `canEnter` 맵은 기존대로 유지한다. renderLayer는 렌더링 메타데이터이며 통행 검사에 사용하지 않는다.

## 렌더링 단계

`Game::drawGame()`을 다음 세 단계로 나눈다.

### 1. 공통 카메라 및 scissor 준비

- 현재처럼 플레이어의 보간된 시각 위치로 카메라 원점을 계산한다.
- `camX`, `camY`를 픽셀 단위로 한 번만 반올림한다.
- 타일과 캐릭터 모두 동일한 `camX`, `camY`를 사용한다.
- 현재의 한 칸 오버스캔 범위를 유지한다.
- scissor는 ground, object, actor를 모두 그린 뒤 복원한다. 현재처럼 타일 직후 복원하면 캐릭터와 높은 오브젝트가 맵 표시 영역 밖으로 새어 나올 수 있다.

### 2. ground 타일 그리기

- 오버스캔 범위의 모든 셀을 순회한다.
- 맵 밖 또는 빈 타일은 기존 빈 타일 처리 방식을 유지한다.
- `renderLayer == Ground`인 타일만 즉시 그린다.
- `renderLayer == Object`인 타일은 즉시 그리지 않고 정렬 항목으로 수집한다.

### 3. object와 actor 정렬 후 그리기

- 보이는 object 타일과 현재 맵의 캐릭터를 하나의 렌더 항목 배열에 수집한다.
- 각 항목에 월드 기준 `sortY`와 안정적인 보조 정렬 키를 저장한다.
- `sortY` 오름차순으로 정렬한 뒤 그린다.
- object와 actor 모두 같은 카메라 오프셋과 scissor를 사용한다.

추천 구조 예시:

```cpp
enum class WorldDrawableKind
{
    Object,
    Actor
};

struct WorldDrawable
{
    float sortY = 0.f;
    int stableOrder = 0;
    WorldDrawableKind kind = WorldDrawableKind::Object;
    // 필요한 타일 좌표 또는 actor 참조/인덱스
};
```

프레임 동안만 사용하는 구조이므로 수명과 참조 무효화에 주의한다. `characters_.actors()`를 정렬하거나 재배치하지 말고 별도 인덱스/포인터 목록을 만든다.

## 정렬 기준

### object 타일

타일의 아래쪽 경계를 기준으로 한다.

```cpp
objectSortY = static_cast<float>(mapY + 1) * tileSize;
```

또는 타일 크기를 제외한 월드 타일 단위 `mapY + 1.f`로 통일해도 된다. object와 actor가 반드시 같은 단위를 사용해야 한다.

### actor

캐릭터 이미지의 발 위치를 사용한다. 현재 캐릭터는 타일 중심에 anchor를 배치하므로 다음 계산을 권장한다.

```cpp
actorSortY =
    (visualTileY + 0.5f) * tileSize
    + (frameHeight - anchorY);
```

- `visualTileY`는 `CharacterService::slide()`가 반환한 보간 위치다.
- 이동 중이 아니면 액터의 정수 y를 float으로 사용한다.
- 머리나 이미지 중심을 정렬 기준으로 사용하지 않는다.
- 플레이어와 NPC 모두 동일한 식을 사용한다.

### 동률 처리

정렬 결과가 프레임마다 바뀌어 깜빡이지 않도록 안정적인 보조 키를 사용한다.

권장 순서:

1. `sortY` 오름차순
2. 정확히 같은 sortY라면 object를 먼저, actor를 나중에 그린다.
3. 같은 종류끼리는 월드 X 좌표, 타일 순번 또는 actor instance 정수 ID로 안정적으로 정렬한다.

부동소수점 값을 임의의 epsilon으로 매 프레임 다르게 비교하지 않는다. 동일 계산에서 나온 값은 명시적인 보조 키로 처리한다.

## 캐릭터 렌더링

현재 캐릭터 스프라이트 생성과 애니메이션 프레임 선택 로직을 별도 함수로 추출하는 것을 권장한다.

예시 책임:

```cpp
void Game::drawActor(sf::RenderTarget& out, const CharacterManager::Actor& actor,
                     float tileX, float tileY, int camX, int camY);
```

필수 유지 사항:

- 플레이어는 기존 `body.frame()` 애니메이션을 유지한다.
- NPC 이동 진행도 기반 프레임 정책을 유지한다.
- `textureSmooth == false` 설정을 유지한다.
- 최종 스프라이트 화면 위치 반올림을 유지한다.
- 캐릭터 앵커를 변경하지 않는다.
- Y축 정렬을 위해 애니메이션 상태나 충돌 위치를 변경하지 않는다.

## object 렌더링

- object 타일의 화면 좌표 계산은 ground 타일과 동일하다.
- 공통 `camX`, `camY`를 사용한다.
- object 항목을 그릴 때 기존 `drawTile()`과 `TilePictures` 캐시를 재사용한다.
- object를 다시 그리기 위해 텍스처를 중복 로드하지 않는다.
- 정렬용 데이터에는 텍스처 복사본을 넣지 않는다.

## 큰 나무와 큰 집

현재 큰 나무는 2×2 타일 조각, 큰 집은 3×3 타일 조각으로 구성돼 있으며 각 이미지는 타일 셀 크기로 잘려 있다. 이번 구현에서는 각 조각을 해당 월드 행의 독립 object 항목으로 정렬한다.

예상 동작:

- 캐릭터가 큰 오브젝트의 위쪽에 있으면 아래쪽 오브젝트 행이 나중에 그려져 캐릭터를 가린다.
- 캐릭터가 큰 오브젝트의 아래쪽에 있으면 캐릭터가 전체 오브젝트보다 뒤에 정렬되지 않고 앞에 표시된다.
- 오브젝트 내부 타일은 진입 불가능하므로 캐릭터가 같은 셀을 점유하지 않는다.

검수 중 캐릭터가 큰 오브젝트의 행 사이에서 잘리는 현상이 실제로 발견될 경우에만 여러 타일을 하나의 렌더 오브젝트로 묶는 후속 구조를 고려한다. 이번 작업에서 오브젝트 그룹 ID, footprint JSON 또는 별도 오브젝트 파일을 추가하지 않는다.

## 반투명 처리 제외

이번 작업에서는 캐릭터가 완전히 가려질 때 나무나 집을 반투명하게 만드는 기능을 구현하지 않는다.

다음 필드와 기능도 추가하지 않는다.

- `occludesPlayer`
- 오브젝트 알파 애니메이션
- 캐릭터 실루엣 표시
- 지붕 자동 숨김
- foreground 레이어

먼저 Y축 정렬만 적용하고 실제 플레이에서 가시성 문제가 확인된 후 별도 작업으로 추가한다.

## 충돌과 게임 상태

- `renderLayer`는 시각적 순서만 결정한다.
- `canEnter`, 캐릭터 충돌, NPC 목적지 예약과 맵 전환 로직을 변경하지 않는다.
- 캐릭터가 오브젝트 뒤에 그려져도 논리 위치와 충돌 원은 그대로 유지한다.
- 렌더링 정렬을 위해 `CharacterManager::Actor` 배열 순서를 변경하지 않는다.

## 성능 요구사항

- 현재 화면 크기는 27×15 타일이며 한 칸 오버스캔을 포함해도 정렬 항목 수가 작으므로 프레임별 벡터 수집 및 `std::stable_sort` 사용이 가능하다.
- 텍스처를 프레임마다 다시 로드하지 않는다.
- 필요하면 렌더 항목 벡터의 capacity를 예상 타일 수와 액터 수만큼 예약한다.
- 화면 밖의 object와 다른 맵의 actor는 정렬 목록에 넣지 않는다.

## 테스트 요구사항

### map_info 파싱

- 모든 타일에 renderLayer가 있으면 정상 로드
- renderLayer 누락 거부
- 문자열이 아닌 값 거부
- ground/object 이외의 값 거부
- 알 수 없는 필드 검사가 계속 동작
- 물과 막힘 타일이 canEnter false이면서 ground로 정상 로드되는지 확인

### 정렬 함수

정렬 키 계산을 가능한 한 작은 순수 함수로 분리해 테스트한다.

- 오브젝트보다 위에 있는 actor의 sortY가 더 작은지 확인
- 오브젝트보다 아래에 있는 actor의 sortY가 더 큰지 확인
- actor 앵커의 발 위치 보정이 포함되는지 확인
- 동일 sortY에서 object가 actor보다 먼저 그려지는지 확인
- 여러 actor가 동일 행에 있을 때 instance ID로 안정적인 순서가 유지되는지 확인
- 이동 절반 지점의 actor가 논리 y가 아닌 slide의 visual y로 정렬되는지 확인

### 렌더링 회귀

- 풀, 길, 물이 항상 캐릭터 아래에 표시
- 작은 나무와 바위의 위쪽 캐릭터는 뒤에 가려짐
- 작은 나무와 바위의 아래쪽 캐릭터는 앞에 표시
- 2×2 큰 나무 주변 이동 시 조각 사이에 캐릭터가 비정상적으로 잘리지 않음
- 3×3 집 주변 이동 시 위/아래 관계가 자연스럽게 바뀜
- 플레이어와 NPC 모두 같은 정렬 규칙 적용
- 플레이어와 NPC의 부드러운 이동 유지
- 카메라 이동 중 타일과 캐릭터가 서로 다른 픽셀로 흔들리지 않음
- 맵 가장자리에서 scissor와 오버스캔이 정상 동작
- 기존 self-test와 새 테스트가 모두 통과

## 완료 조건

- 빌드와 전체 테스트가 성공한다.
- `map_info.json`의 모든 타일에 올바른 renderLayer가 존재한다.
- ground 타일은 항상 먼저 그려진다.
- object와 actor가 발 위치 기준으로 안정적으로 Y축 정렬된다.
- 이동 중 캐릭터는 보간된 실수 좌표로 정렬된다.
- 타일과 캐릭터가 동일한 한 번의 카메라 픽셀 반올림을 사용한다.
- 카메라 지수 보간을 추가하지 않는다.
- 충돌, 맵 전환, NPC 이동과 플레이어 이동 로직은 변경되지 않는다.
- 이미지, `.map`, 캐릭터 JSON과 배치 JSON은 수정하지 않는다.

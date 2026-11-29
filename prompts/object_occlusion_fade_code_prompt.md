# 주인공 가림 오브젝트 반투명 처리 코드 적용 프롬프트

## 목표

주인공이 큰 나무 같은 오브젝트 뒤로 들어가 실제로 가려질 때 해당 오브젝트를 부드럽게 반투명하게 만든다. 주인공이 오브젝트 영역을 벗어나거나 오브젝트보다 앞에 표시되는 위치로 이동하면 다시 완전 불투명하게 복원한다.

이번 작업에서는 C++ 코드와 관련 테스트만 수정한다. 다음 리소스에는 이미 `occlusion` 데이터가 적용되어 있으므로 JSON이나 이미지 파일을 다시 수정하지 않는다.

- `resources/objects/object_info.json`
- `resources/objects/images/*.png`
- `resources/maps/world/object_placements.json`

현재 적용된 바닥·오브젝트 분리, `ObjectManager`, 오브젝트 단일 스프라이트 렌더링, 캐릭터와 오브젝트의 Y 정렬, 부드러운 이동과 공통 카메라 오프셋을 유지한다.

## 현재 관련 코드

- 오브젝트 정의·배치: `src/manager/ObjectManager.hpp`, `src/manager/ObjectManager.cpp`
- 오브젝트 텍스처와 렌더링: `src/Game.hpp`, `src/Game.cpp`
- `Game::objectTexture()`
- `Game::drawObject()`
- `Game::drawGame()`의 `WorldDraw` 수집과 정렬
- 플레이어 보간 좌표: `CharacterService::slide()`
- 프레임 delta: `Game::run()`의 `deltaSeconds`

현재 `Game::drawObject()`는 새 `sf::Sprite`를 만들고 위치만 설정한 뒤 그린다. 여기에 인스턴스별 알파를 적용하되 텍스처 자체를 수정하면 안 된다.

## 리소스 형식

`occlusion`은 오브젝트의 선택 필드다. 필드가 없으면 해당 오브젝트는 항상 완전 불투명하다.

```json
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
  ],
  "occlusion": {
    "alpha": 160,
    "fadeSpeed": 8.0,
    "mask": [
      "111111",
      "111111",
      "111111",
      "111111",
      "111111",
      "111111",
      "000000"
    ]
  }
}
```

필드 의미:

- `alpha`: 오브젝트가 주인공을 가릴 때 도달할 목표 알파값이다. `0`은 완전 투명, `255`는 완전 불투명이다.
- `fadeSpeed`: 현재 알파가 목표 알파에 접근하는 지수 보간 속도다. 초 단위 delta를 사용한다.
- `mask`: 오브젝트 왼쪽 위 셀 기준 투명화 감지 영역이다.
- mask의 `1`: 주인공이 이 로컬 셀에 있고 다른 조건도 만족하면 페이드한다.
- mask의 `0`: 이 셀에서는 페이드하지 않는다.

`collision`과 `occlusion.mask`는 독립적이다.

- `collision`은 이동 가능 여부만 결정한다.
- `occlusion.mask`는 렌더 알파만 결정한다.
- `collision == 0`이라고 자동으로 페이드 영역으로 추론하지 않는다.

현재 데이터에서는 다음 두 오브젝트에만 `occlusion`이 있다.

- 2×2 큰 나무: 통과 가능한 첫 행에서 페이드
- 6×7 고목: 통과 가능한 상단 6개 행에서 페이드

집, 바위와 작은 나무는 `occlusion`이 없으므로 항상 알파 `255`다.

## 데이터 구조

정적 정의는 `ObjectInfo`에 저장한다.

```cpp
struct ObjectOcclusion
{
    std::uint8_t alpha = 255;
    float fadeSpeed = 0.f;
    std::vector<std::string> mask;
};

struct ObjectInfo
{
    std::string name;
    std::filesystem::path image;
    Cell size;
    Vec2 sortAnchor;
    std::vector<std::string> collision;
    std::optional<ObjectOcclusion> occlusion;
};
```

실제 현재 알파는 공유 정의인 `ObjectInfo`나 정적 배치 데이터인 `ObjectInstance`에 넣지 않는다. 같은 정의를 사용하는 여러 나무가 독립적으로 페이드해야 한다.

렌더 상태 예시:

```cpp
struct ObjectRenderState
{
    float alpha = 255.f;
};

std::unordered_map<std::string, ObjectRenderState> objectRenderStates_;
```

키는 반드시 `ObjectInstance::instanceId`를 사용한다. `objectId`나 이미지 경로를 키로 사용하면 같은 종류의 모든 나무가 동시에 투명해지는 문제가 생긴다.

이 상태는 렌더링 전용이므로 `Game`이 소유하는 것을 권장한다. `ObjectManager`는 정적 정의와 배치 및 충돌 데이터만 소유한다.

## JSON 파싱과 검증

기존 엄격한 필드 검사를 유지한다.

오브젝트 항목에 허용되는 필드에 선택적 `occlusion`을 추가한다.

`occlusion`이 존재하면 다음을 검증한다.

1. 객체여야 한다.
2. `alpha`, `fadeSpeed`, `mask` 세 필드만 허용하며 모두 필수다.
3. `alpha`는 정수이며 `1 <= alpha <= 254`다.
4. `fadeSpeed`는 유한한 숫자이며 `fadeSpeed > 0`이다.
5. `mask`는 문자열 배열이다.
6. mask 행 개수는 정확히 `size.y`다.
7. 각 mask 문자열 길이는 정확히 `size.x`다.
8. mask에는 `0`, `1`만 허용한다.
9. mask에는 최소 하나 이상의 `1`이 있어야 한다.

오류에는 `object_info.json` 경로, 오브젝트 ID와 잘못된 필드 또는 mask 행 번호를 포함한다.

기존 `ObjectManager::checkObject()`와 관련 자체 테스트도 새 선택 필드를 처리하도록 갱신한다.

## 가림 판정에 사용할 플레이어

NPC가 아니라 주인공만 오브젝트 페이드를 발생시킨다.

현재 맵과 chapter에 속하고 `actor.player == true`인 액터를 찾는다. 플레이어가 없으면 모든 오브젝트의 목표 알파는 `255`다.

플레이어의 정수 논리 위치만 사용하지 말고 `CharacterService::slide()`가 반환하는 보간된 `tileX`, `tileY`를 사용한다. 이동 중에도 페이드 전환이 자연스러워야 한다.

마스크 셀 판정에는 보간 좌표에서 가장 가까운 현재 셀을 일관된 방식으로 계산한다. 예:

```cpp
const int playerCellX = static_cast<int>(std::floor(tileX + 0.5f));
const int playerCellY = static_cast<int>(std::floor(tileY + 0.5f));
```

프로젝트의 캐릭터 좌표 정의와 맞는 동일한 변환을 테스트에서 고정한다. X와 Y에 서로 다른 반올림 방식을 사용하지 않는다.

## 페이드 조건

다음 조건을 모두 만족할 때만 목표 알파를 `occlusion.alpha`로 설정한다.

1. 오브젝트에 `occlusion` 정의가 있다.
2. 오브젝트와 플레이어가 같은 chapter와 map에 있다.
3. 플레이어의 로컬 셀이 `occlusion.mask` 범위 안이다.
4. 해당 mask 문자가 `1`이다.
5. 기존 Y 정렬 계산상 오브젝트가 플레이어보다 앞에 그려진다.
6. 플레이어의 시각적 사각형과 오브젝트의 시각적 사각형이 겹친다.

로컬 셀:

```cpp
localX = playerCellX - instance.position.x;
localY = playerCellY - instance.position.y;
```

Y 정렬 기준은 `drawGame()`에서 사용하는 값과 동일한 계산을 재사용한다.

```cpp
objectSortY =
    (instance.position.y + info.sortAnchor.y) * tileSize;

playerSortY = actorSortY(
    playerVisualTileY,
    tileSize,
    frameHeight,
    player.body.anchor.y);
```

별도의 유사 공식을 중복 작성해 두 계산이 달라지게 만들지 않는다. 공통 helper를 사용한다.

오브젝트가 플레이어보다 먼저 그려져 플레이어가 앞에 보이는 상황에서는 mask 안에 있어도 페이드하지 않는다.

시각적 교차 검사는 월드 또는 화면 좌표 중 한 좌표계로 통일한다. 카메라 오프셋을 한쪽에만 적용하면 안 된다. 단순한 첫 구현에서는 오브젝트 전체 이미지 사각형과 캐릭터 프레임 사각형의 교차로 충분하다. 픽셀 알파 단위 충돌 검사는 요구하지 않는다.

## 알파 보간

알파를 즉시 변경하지 말고 프레임 delta를 이용해 지수 보간한다.

```cpp
const float targetAlpha = shouldFade
    ? static_cast<float>(info.occlusion->alpha)
    : 255.f;

const float factor =
    1.f - std::exp(-info.occlusion->fadeSpeed * deltaSeconds);

state.alpha += (targetAlpha - state.alpha) * factor;
state.alpha = std::clamp(state.alpha, 0.f, 255.f);
```

요구사항:

- 현재 `Game::run()`이 사용하는 clamp된 `deltaSeconds`를 재사용한다.
- 렌더 함수 내부에서 고정 delta를 만들지 않는다.
- 선형 `alpha += speed`처럼 프레임 수에 의존하는 구현을 사용하지 않는다.
- 목표값과 충분히 가까우면 정확한 목표값으로 고정해 미세한 무한 접근을 끝내도 된다.
- `occlusion`이 없는 인스턴스는 상태 맵을 만들 필요 없이 항상 `255`로 그릴 수 있다.

권장 흐름:

```text
입력 처리
캐릭터 이동 및 보간 상태 갱신
오브젝트 가림 상태 갱신(deltaSeconds)
렌더링
```

캐릭터의 이번 프레임 보간 위치가 정해진 뒤 가림 상태를 갱신한다.

## 렌더링 적용

`drawObject()`가 최종 알파를 받거나 `instanceId`로 상태를 조회하도록 수정한다. 명시적인 인자로 전달하는 방식을 권장한다.

```cpp
void Game::drawObject(
    sf::RenderTarget& out,
    const ObjectInstance& instance,
    int camX,
    int camY,
    std::uint8_t alpha);
```

스프라이트 위치와 텍스처는 기존 방식을 유지하고 색상 알파만 설정한다.

```cpp
sprite.setColor(sf::Color(255, 255, 255, alpha));
out.draw(sprite);
```

금지 사항:

- `sf::Texture` 픽셀이나 공용 텍스처의 알파를 수정하지 않는다.
- 바닥 타일이나 캐릭터를 투명하게 만들지 않는다.
- 페이드 때문에 Y 정렬 순서를 변경하지 않는다.
- 오브젝트를 두 번 그리지 않는다.
- 한 나무의 상태를 같은 `objectId`의 다른 나무에 공유하지 않는다.

## 상태 수명

- chapter를 새로 로드하거나 프로젝트를 바꾸면 존재하지 않는 instance 상태를 제거한다.
- map을 벗어났다가 다시 돌아올 때 이전의 반투명 상태가 계속 남아 보이지 않게 한다.
- 현재 맵이 바뀌면 새 맵 인스턴스는 기본 `255`에서 시작하고, 첫 업데이트부터 현재 플레이어 위치에 맞는 목표값으로 접근한다.
- 보이지 않는 다른 맵의 모든 인스턴스를 매 프레임 업데이트하지 않는다.
- 현재 맵에 존재하지 않는 오래된 `instanceId` 상태를 무한히 누적하지 않는다.

간단한 방식은 맵 또는 chapter 전환을 감지해 `objectRenderStates_`를 비우는 것이다.

## 테스트 요구사항

### JSON 검증

- `occlusion`이 없는 기존 오브젝트 정상 로드
- 정상 `occlusion` 로드
- 알 수 없는 occlusion 필드 거부
- 누락된 `alpha`, `fadeSpeed`, `mask` 거부
- 문자열 또는 실수형 alpha 거부
- alpha `0`, `255`, 범위 밖 값 거부
- 0 이하, NaN, infinity fadeSpeed 거부
- mask 행 개수 불일치 거부
- mask 열 개수 불일치 거부
- `0`, `1` 이외 문자 거부
- 모두 `0`인 mask 거부

### 가림 판정

- 주인공이 mask `1` 셀에 있고 오브젝트가 앞에 있음: 페이드
- 주인공이 mask `0` 셀에 있음: 불투명
- 주인공이 오브젝트 범위 밖: 불투명
- 같은 종류의 나무 두 개 중 하나만 가림: 해당 instance만 페이드
- NPC만 뒤에 있음: 페이드하지 않음
- 플레이어가 오브젝트보다 앞에 정렬됨: 페이드하지 않음
- 시각 사각형이 겹치지 않음: 페이드하지 않음
- 다른 map 또는 chapter의 오브젝트: 상태 변경 없음

### 보간과 수명

- 같은 총 시간이라면 30 FPS와 60 FPS에서 거의 같은 알파값
- 가림 시작 시 `255`에서 `160` 방향으로 감소
- 가림 해제 시 `255` 방향으로 증가
- 알파가 범위를 벗어나지 않음
- 맵 전환 후 이전 반투명 상태가 남지 않음

가능하면 순수 helper로 가림 판정과 알파 보간을 분리해 렌더 창 없이 테스트한다.

## 유지해야 할 동작

- 바닥을 먼저 그리고 오브젝트·캐릭터를 함께 Y 정렬하는 순서
- 큰 오브젝트를 단일 스프라이트로 한 번만 그리는 구조
- 플레이어와 NPC의 부드러운 이동
- 공통 카메라 오프셋과 한 번의 픽셀 반올림
- texture smoothing 비활성화
- 오브젝트 충돌 마스크
- 인접 맵 이동과 비동기 프리로드
- `ObjectManager`, `MapManger`, `CharacterManager` 책임 분리
- 48×48 타일 크기

## 완료 조건

1. 프로젝트가 빌드되고 기존 테스트와 새 테스트가 모두 통과한다.
2. 6×7 고목의 상단 6행으로 주인공이 들어가면 해당 고목만 부드럽게 alpha `160`으로 변한다.
3. 고목의 마지막 충돌 행에서는 이동이 계속 차단된다.
4. 주인공이 고목 영역을 벗어나면 alpha `255`로 부드럽게 복원된다.
5. 2×2 큰 나무도 같은 규칙으로 동작한다.
6. 집, 바위와 작은 나무는 항상 불투명하다.
7. NPC는 투명화를 발생시키지 않는다.
8. 같은 object ID를 사용하는 다른 인스턴스는 영향을 받지 않는다.
9. 기존 Y 정렬과 카메라 움직임에 흔들림이나 깜빡임이 생기지 않는다.
10. 맵 전환 후 반투명 상태가 잘못 유지되지 않는다.

작업 완료 후 변경한 파일, 가림 판정 방식, 알파 보간식, 실행한 빌드·테스트와 남은 제한 사항을 보고한다.

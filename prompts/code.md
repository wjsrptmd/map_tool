# 코드

구현, 로딩, 렌더링, 판정, 테스트에 해당하는 프롬프트다. 폴더 경로와 JSON 필드 규격은 [resources.md](resources.md)에 있다.

## 목차

- [맵 이동과 self_test](#map-movement)
- [48px 타일에 맞춘 캐릭터 크기](#tile-scale)
- [주인공 부드러운 타일 이동](#smooth-movement)
- [보행 애니메이션 재생](#walk-animation)
- [캐릭터 로딩과 렌더링](#character-loading)
- [캐릭터 배치 구현](#character-placement)
- [NPC 자동 이동](#npc-movement)
- [바닥 타일과 오브젝트 레이어](#ground-layers)
- [오브젝트와 캐릭터 Y 정렬](#y-sort)
- [가림 오브젝트 반투명](#occlusion)
- [오브젝트 렌더 파트](#render-parts)
- [경사와 절벽 이동](#slopes)
- [대각선 필드 오브젝트 충돌·정렬](#object-collision)
- [필드 대각선 쿼터뷰](#isometric-world)
- [아이소메트릭 타일 이음매](#tile-seam)
- [턴제 전투 시스템](#battle-system)
- [전투 맵 풀 선택과 연동](#battle-map-pool-behavior)
- [전투 맵 풀 코드 구현](#battle-map-pool-code)
- [전투 캐릭터 배치와 연출](#battle-rendering)
- [전투 대각선 쿼터뷰](#isometric-battle)

<a id="map-movement"></a>
## 맵 이동과 self_test

맵 폴더, `map_info.json`, 챕터 `*.map` 형식은 [resources.md](resources.md#map-format)에 있다.

이 프로젝트는 맵을 읽고 이동을 확인하는 툴이다. C++ 네임스페이스는 `maptool`이다. 맵을 소유하는 클래스 이름은 `MapManger`다. JSON은 `nlohmann/json`으로 읽는다.

### 이동

캐릭터 시작 칸은 코드의 `(2, 7)`이다. 맵 파일 필드가 아니다. 이 칸은 `canEnter`가 참이어야 한다.

칸 안으로 이동할 수 있으면 그 칸으로 간다. 맵 경계를 벗어나면 같은 챕터의 이웃 맵을 연다.

- 오른쪽: x가 1 증가한다. 도착 x는 0이고 y는 유지한다
- 왼쪽: x가 1 감소한다. 도착 x는 새 맵의 `width - 1`이고 y는 유지한다
- 아래: y가 1 증가한다. 도착 y는 0이고 x는 유지한다
- 위: y가 1 감소한다. 도착 y는 새 맵의 `height - 1`이고 x는 유지한다

이웃 파일이 없거나, 도착 칸이 맵 밖이거나, 도착 칸의 `canEnter`가 거짓이면 맵을 바꾸지 않고 그 자리에 남는다.

이웃 맵 파일은 백그라운드에서 읽는다. 읽는 동안 `Game`은 로딩 화면을 그린다. 읽기가 끝나면 캐릭터를 도착 칸으로 옮긴다.

화면이 맵보다 작으면 카메라는 캐릭터를 중심으로 두고, 화면 끝이 맵 끝에 닿으면 그 축은 멈춘다. 맵이 화면보다 작으면 그 축은 맵을 화면 가운데에 둔다. x와 y는 따로 계산한다.

### self_test.json

경로는 `src/self_test.json`이다. `main`이 읽어 `GameSettings`로 `Game`에 넘긴다. `Game`은 이 파일을 직접 열지 않는다.

최상위 키는 `project`, `viewShift`, `startMap`뿐이다.

- `project`: 프로젝트 폴더 이름. 지금은 `"sample"`
- `viewShift`: `{ "x", "y" }` 정수. `--self-test`가 화면 원점 이동을 확인할 때 쓰는 칸 수다. 게임 플레이는 이 값을 쓰지 않는다. 지금은 x 4, y 1
- `startMap`: `{ "chapter", "x", "y" }` 정수. `chapter`는 `loadChapter`에 넘기는 번호다. `x`, `y`는 그 챕터를 연 뒤 현재 맵 좌표가 맞는지 검사할 때 쓴다. 지금은 chapter 1, x 0, y 0

게임을 실행할 때도 여는 챕터는 `startMap.chapter`다. `--self-test`는 같은 설정으로 프로젝트 이름, 시작 칸의 이동 가능 여부, 화면 크기, `viewShift`, 챕터, 시작 맵 좌표를 확인한다.

<a id="tile-scale"></a>
## 48px 타일에 맞춘 캐릭터 크기

현재 `tileSize`와 창 크기는 [resources.md](resources.md#tile-settings)에 있다.

이 프로젝트의 C++ 코드를 검토하고, 48px 타일 설정에서 캐릭터 크기가 기존 40px 기준과 같은 비율로 표시되도록 최소 범위로 수정해줘.

### 권장 코드 변경

1. `src/Game.cpp`에서 캐릭터 원의 반지름을 하드코딩된 `12.f` 대신 타일 크기에 비례해 계산한다.
   - 40px 타일에서 반지름 12px였던 비율을 유지한다.
   - `characterRadius = config.tileSize * 0.3f` 형태로 계산한다.
   - 48px 타일에서는 반지름이 14.4px가 되어야 한다.
   - 캐릭터는 계속 현재 칸의 정중앙에 그려져야 한다.

2. 기존 40x40 타일 이미지를 48x48로 1.2배 확대하는 동안에는 현재의 `texture.setSmooth(true)`를 유지한다.
   - 비정수 배율에서 nearest-neighbor를 사용하면 픽셀 폭이 불균일해질 수 있으므로 이번 작업에서는 smoothing 정책을 바꾸지 않는다.
   - 나중에 모든 이미지가 네이티브 48x48로 교체되면 smoothing 비활성화를 별도 검토한다.

### 변경하지 않을 것

- `*.map` 파일과 타일 배치
- `map_info.json` 및 이미지 리소스
- 이동 가능 여부와 이웃 맵 전환 규칙
- 카메라의 기존 중심·경계 계산
- JSON 형식과 검증 규칙

### 검증

- `--self-test`가 성공해야 한다.
- 화면에는 27 x 15칸이 표시되어야 한다.
- 최종 창 크기는 1336 x 760px여야 한다.
- 캐릭터 반지름은 14.4px이며 현재 칸의 중앙에 있어야 한다.
- 3x3 큰 집과 2x2 큰 나무의 타일 조각 사이에 틈이나 어긋남이 없어야 한다.

<a id="smooth-movement"></a>
## 주인공 부드러운 타일 이동

### 목표

현재 주인공의 즉시 타일 이동을 시각적으로 부드러운 타일 보간 이동으로 변경한다. 논리적인 충돌 및 맵 좌표는 정수 타일 단위를 유지하고, 렌더링 위치만 이전 칸과 목적지 사이에서 보간한다. 기존 NPC 이동, 캐릭터 배치, 충돌, 맵 전환, 애니메이션과 자체 테스트가 계속 정상 동작해야 한다.

리소스 이미지와 JSON은 수정하지 않는다. C++ 코드와 관련 테스트만 수정한다.

### 현재 코드 기준

- 게임 루프와 입력: `src/Game.cpp`
- 카메라: `src/Camera.*`
- 캐릭터 배치 및 이동: `src/service/CharacterService.*`
- 캐릭터 런타임 액터: `src/manager/CharacterManager.*`
- 캐릭터 애니메이션: `src/model/Character.*`
- 맵 및 뷰: `src/manager/MapManger.*`
- 게임 설정: `src/game_config.json`

현재 NPC에는 다음 기능이 이미 있다.

- `CharacterService::NpcMovementState`에 출발 및 도착 위치와 보행 시간이 저장된다.
- `CharacterService::slide()`가 이전 타일과 새 타일 사이의 실수 좌표를 계산한다.
- `Game::drawGame()`이 `slide()` 결과를 사용해 NPC를 보간 렌더링한다.
- NPC 이동 중 애니메이션 프레임은 이동 진행도와 연동된다.

현재 주인공은 `CharacterService::movePlayer()`에서 `CharacterManager::move()`로 논리 좌표가 즉시 변경되며 NPC용 slide 상태를 사용하지 않는다. 이 차이를 제거하고 플레이어와 NPC가 공통 보간 구조를 사용하게 한다.

### 핵심 설계 원칙

논리 좌표와 시각 좌표를 분리한다.

- 논리 좌표: 정수 타일 좌표. 충돌, 맵 전환, 저장과 목적지 예약에 사용한다.
- 시각 좌표: 실수 타일 좌표. 렌더링과 카메라 이동에 사용한다.
- 이동을 시작할 때 목적지의 충돌을 검사하고 논리 위치를 예약한다.
- 화면에서는 이동 시간 동안 출발 위치에서 목적지까지 선형 보간한다.
- 캐릭터 이동에는 매 타일마다 감속하는 ease-in-out을 사용하지 않는다. 일정한 이동감을 위해 선형 보간을 기본으로 한다.

### 범용 이동 상태

NPC 전용 보간 상태를 플레이어도 사용할 수 있는 범용 액터 이동 상태로 확장한다.

추천 필드:

```cpp
struct ActorMotionState
{
    Cell from;
    Cell to;
    float elapsed = 0.f;
    float duration = 0.f;
    std::string direction;
    bool active = false;
};
```

정확한 타입명과 보관 위치는 현재 프로젝트 스타일에 맞춰 조정해도 된다. 다만 다음 조건을 지킨다.

1. 플레이어와 NPC 모두 같은 위치 보간 함수를 사용한다.
2. 이동 상태는 `instanceId` 문자열이 아니라 `Actor::instance` 정수 ID를 기준으로 조회한다. 플레이어는 안정적인 instanceId가 없을 수 있다.
3. NPC의 경로 인덱스, 대기 시간과 같은 AI 상태는 기존 상태에 유지하되 위치 보간에 필요한 필드는 공통 구조로 분리하거나 공통 접근 함수를 제공한다.
4. 런타임 이동 상태를 리소스 JSON에 기록하지 않는다.

추천 조회 함수:

```cpp
bool slide(int actorInstance, float& x, float& y, float& progress) const;
bool moving(int actorInstance) const;
```

`slide()`는 이동 중이면 보간된 타일 좌표와 0~1 사이의 진행도를 반환한다. 이동 중이 아니면 false를 반환하고 호출자는 액터의 정수 좌표를 사용한다.

### 플레이어 이동 시작

`CharacterService::movePlayer()`는 다음 순서로 처리한다.

1. 입력 step이 0이거나 맵 로딩 중이면 무시한다.
2. 플레이어가 이미 보간 이동 중이면 즉시 새 좌표로 이동하지 않는다.
3. 이동 중 받은 마지막 유효 방향 입력을 한 개만 버퍼링한다.
4. 이동이 끝나면 버퍼링된 방향을 우선 사용해 다음 타일 이동을 시작한다.
5. 이동 시작 시 현재 논리 위치를 `from`, 목적지를 `to`로 기록한다.
6. 목적지에 대해 기존 맵 통행 가능 여부와 캐릭터 충돌 검사를 수행한다.
7. 이동 가능하면 목적지 타일을 즉시 논리적으로 예약하고 `CharacterManager::move()`로 논리 좌표를 변경한다.
8. `duration = 1.f / playerSpeed`로 설정하고 elapsed를 0으로 초기화한다.
9. 캐릭터 방향을 변경하고 `body.walk(direction)`을 호출한다.
10. 목적지가 막혔다면 위치는 변경하지 않고 해당 방향의 `idle` 상태로 전환한다.

논리 위치를 이동 시작 시 목적지로 변경하는 이유는 보간 중 다른 캐릭터가 동일 목적지를 차지하지 못하게 하기 위함이다. 렌더링에서는 반드시 motion의 from/to를 사용한다.

### 플레이어 이동 갱신

프레임마다 delta time으로 플레이어 이동 상태를 갱신한다.

```cpp
elapsed += deltaSeconds;
progress = std::clamp(elapsed / duration, 0.f, 1.f);
visual = from + (to - from) * progress;
```

요구사항:

1. deltaSeconds가 비정상적으로 커지는 경우 한 프레임에 지나친 이동 처리가 발생하지 않도록 합리적인 상한을 둔다. 예: 0.05초.
2. progress가 1에 도달하면 현재 이동을 완료한다.
3. 방향키가 계속 눌려 있거나 방향 입력이 버퍼링돼 있으면 같은 프레임 또는 다음 갱신에서 다음 이동을 시작한다.
4. 다음 이동이 없으면 현재 방향의 `idle` 상태로 전환한다.
5. 한 프레임에 여러 타일을 건너뛰지 않는다.
6. 이동 도중 반대 방향 입력이 들어와도 현재 타일 이동을 완료한 뒤 다음 타일부터 새 방향을 적용한다.
7. 막힌 방향 입력은 캐릭터 방향만 변경하고 idle 상태를 유지한다.

### Game 입력 및 업데이트 루프

현재 키 반복용 `sf::Clock repeat`만으로 좌표를 즉시 변경하는 방식에 플레이어 motion 상태를 연결한다.

추천 방향은 입력 상태와 이동 업데이트를 분리하는 것이다.

- 이벤트 처리에서는 현재 눌린 방향과 마지막 입력 방향을 기록한다.
- 실제 타일 이동 시작은 프레임 업데이트 단계에서 `CharacterService`가 결정한다.
- 키 자동 반복 이벤트에 의존하지 않는다.
- 여러 방향키가 눌렸을 때는 가장 최근에 누른 방향을 우선한다.

게임 루프에서 delta time은 한 번만 계산한다.

```cpp
const float deltaSeconds = std::min(animation.restart().asSeconds(), 0.05f);
service_.advancePlayer(deltaSeconds, desiredDirection);
service_.advanceNpcs(deltaSeconds);
characters_.advance(deltaSeconds);
```

정확한 함수 형태는 프로젝트 스타일에 맞게 조정할 수 있다. `Game`은 입력 방향과 delta time만 전달하고 충돌, 예약, 좌표 변경과 이동 완료 판단은 `CharacterService`가 담당한다.

맵 로딩 중에는 플레이어와 NPC motion을 갱신하지 않는다. 로딩 분기에서 시계를 재시작하는 현재 동작을 유지해 로딩 완료 후 큰 delta가 전달되지 않게 한다.

### 렌더링

`Game::drawGame()`에서 플레이어와 NPC의 화면 위치는 같은 방식으로 구한다.

1. 액터의 정수 위치를 기본 tileX/tileY로 사용한다.
2. `service_.slide(actor.instance, tileX, tileY, progress)`가 true이면 보간 위치를 사용한다.
3. NPC와 플레이어 모두 instance 정수 ID로 조회한다.
4. NPC가 칸을 건너는 동안의 걷기 프레임은 진행도 `along * frames`로 고른다.
5. 주인공의 걷기 프레임은 `body.frame()`과 캐릭터 JSON의 fps로 고른다. 한 칸을 건너는 진행도에 프레임을 묶지 않는다.

주인공은 연속 보행 애니메이션을 사용한다.

- 이동이 연속되는 동안 `body.elapsed`를 매 타일마다 불필요하게 초기화하지 않는다.
- 방향이 바뀌거나 idle에서 walk로 바뀔 때만 애니메이션을 초기화한다.
- 4프레임 전체를 0.125초 안에 강제로 재생하지 않는다.
- 캐릭터 JSON의 fps를 기준으로 보행 애니메이션을 재생한다.

픽셀아트가 흔들리거나 흐려지지 않도록 최종 화면 위치는 반올림한다.

```cpp
screenX = std::round(screenX);
screenY = std::round(screenY);
```

텍스처 스무딩은 계속 비활성화한다.

### 카메라

카메라는 플레이어의 보간된 타일 좌표와 같다. 이동 중이 아니면 논리 타일 좌표를 사용한다. 그 좌표를 목표로 카메라를 한 번 더 완만하게 따라가게 두지 않는다. 지수 보간을 더하면 캐릭터가 화면 중심보다 진행 방향 쪽으로 밀린 채 남는다.

1. 보간된 플레이어 타일 좌표를 `Camera::focus()`와 같은 맵 경계 규칙으로 제한한다. 정수 타일 위에 서 있을 때의 카메라 원점은 기존 정수 포커스와 같다.
2. 그 카메라 원점을 픽셀로 한 번만 반올림한다.
3. 타일과 캐릭터는 그 같은 픽셀 오프셋으로 그린다.
4. 소수점 오프셋 때문에 화면 가장자리에 빈 칸이 생기지 않도록 타일을 상하좌우 최소 한 칸 더 그린다.
5. 타일이 화면 여백(margin)을 덮지 않도록 타일 영역만 잘라 그린다. 캐릭터 스프라이트는 기존처럼 타일 밖으로 그려질 수 있다.

### 이동 속도

현재 `src/game_config.json`의 주인공 speed는 8이다. 이는 한 타일당 0.125초이므로 보간 효과와 보행 프레임을 확인하기에 매우 빠를 수 있다.

코드에서 값을 임의로 바꾸지 말고 기존 설정을 존중한다. 다만 구현 후 다음 값을 수동으로 비교할 수 있도록 속도 계산이 정확해야 한다.

- speed 4: 한 타일당 0.25초
- speed 5: 한 타일당 0.2초
- speed 6: 한 타일당 약 0.167초
- speed 8: 한 타일당 0.125초

권장 초기 테스트 값은 4 또는 5지만 JSON 수정은 이번 코드 작업 범위에 포함하지 않는다.

### 맵 전환

1. 플레이어가 맵 경계를 넘어가는 이동을 시작할 때 기존 인접 맵 로딩 동작을 유지한다.
2. 로딩을 시작하기 전에 현재 타일 보간을 정상적으로 마무리하거나 명시적으로 취소한다.
3. 인접 맵 도착 시 이전 맵의 from/to 상태가 남지 않게 한다.
4. 새 맵의 landing cell에서 플레이어 motion 상태를 비활성 상태로 초기화한다.
5. 카메라 시각 위치도 새 맵 도착 위치로 즉시 초기화해 이전 맵 좌표와 보간하지 않는다.
6. 맵 로딩 중에는 입력 방향을 버퍼에 무한히 쌓지 않는다. 마지막 방향 하나만 유지하거나 모두 초기화한다.

### 충돌 및 예약

- 플레이어와 NPC는 목적지 타일을 이동 시작 시 예약한다.
- 보간 중인 액터의 출발 타일과 목적지 타일 처리 규칙을 일관되게 정의한다.
- 최소 구현에서는 목적지만 점유된 것으로 처리해 기존 논리 좌표 방식과 호환한다.
- 플레이어와 NPC가 같은 목적지를 동시에 선택하면 먼저 예약한 액터만 이동한다.
- 서로 위치를 교환하는 동시 이동은 허용하지 않는다.
- 막힌 타일을 향한 입력은 맵 전환 조건이 아니라면 이동을 시작하지 않는다.

### 테스트 요구사항

#### 플레이어 이동

- 이동 시작 직후 논리 위치는 목적지지만 slide 진행도는 0에 가까운지 확인
- 이동 시간 절반에서 시각 위치가 두 타일의 중간인지 확인
- 이동 완료 시 시각 위치와 논리 위치가 정확히 일치하는지 확인
- speed 4에서 한 타일 이동 시간이 0.25초인지 확인
- 큰 delta가 들어와도 여러 타일을 건너뛰지 않는지 확인
- 이동 중 입력이 하나만 버퍼링되고 완료 후 적용되는지 확인
- 방향 전환과 막힌 방향 입력 시 상태와 방향 확인
- 키를 계속 누르면 타일 사이에서 불필요하게 멈추지 않는지 확인

#### 애니메이션

- 이동 중 walk 상태, 이동 종료 후 idle 상태 확인
- 연속 이동 중 보행 프레임이 자연스럽게 이어지는지 확인
- 방향 변경 시 올바른 방향의 스프라이트가 사용되는지 확인
- idle과 walk 사이에서 캐릭터 크기와 앵커가 바뀌지 않는지 확인

#### 카메라와 렌더링

- 플레이어 이동 중 배경이 한 타일씩 순간 이동하지 않는지 확인
- 맵 중앙과 네 가장자리에서 카메라가 맵 밖을 보여주지 않는지 확인
- 소수점 위치에서도 캐릭터와 타일이 흐려지지 않는지 확인
- 화면 가장자리에 빈 줄이 생기지 않는지 확인

#### 회귀 테스트

- NPC route/radius 이동 및 slide 보간 유지
- 플레이어와 NPC 충돌 유지
- 캐릭터 배치와 맵 재진입 상태 유지
- 인접 맵 비동기 로딩과 landing cell 유지
- 기존 self-test와 새 테스트 모두 통과

### 완료 조건

- 빌드와 전체 테스트가 성공한다.
- 주인공이 타일 사이를 시각적으로 연속 이동한다.
- 키를 누르고 있는 동안 타일 경계에서 불필요하게 멈추지 않는다.
- 카메라와 배경도 주인공 이동에 맞춰 부드럽게 움직인다.
- 픽셀아트가 흐려지거나 흔들리지 않는다.
- Game에는 입력 수집과 delta 전달만 두고 이동 규칙과 충돌 판단은 CharacterService가 담당한다.
- NPC 자동 이동과 보간 동작이 깨지지 않는다.
- 리소스 이미지 및 JSON은 변경하지 않는다.

<a id="walk-animation"></a>
## 보행 애니메이션 재생

스프라이트 구성은 [resources.md](resources.md#walk-sprites)에 있다.

주인공 캐릭터에 준비된 `idle` 및 `walk` 애니메이션이 실제 이동 상태와 방향에 맞게 재생되도록 C++ 코드를 수정해줘. 캐릭터 리소스와 JSON은 수정하지 않는다.

### 필요한 동작

1. 방향키를 누르면 캐릭터 방향을 `up`, `down`, `left`, `right` 중 해당 값으로 갱신한다.
2. 실제 이동 중에는 상태를 `walk`로 설정한다.
3. 이동이 멈추면 마지막 방향을 유지하면서 상태를 `idle`로 되돌린다.
4. `fps`와 `frames`에 따라 현재 프레임 인덱스를 시간 기반으로 계산한다.
5. 반복 애니메이션은 마지막 프레임 뒤 첫 프레임으로 돌아간다.
6. `fps: 0` 또는 `frames: 1`이면 항상 첫 프레임을 표시한다.
7. 상태나 방향이 바뀌면 애니메이션 시간을 처음부터 시작한다.
8. 스프라이트의 texture rect x 좌표를 `frameIndex * frameWidth`로 계산한다.
9. 기존 `anchor`, 카메라, 타일 이동, 이웃 맵 전환 규칙은 유지한다.
10. 이동이 막힌 경우에도 방향은 갱신하되, 실제 위치 변화가 없으면 `walk`를 계속 재생하지 않는다.

### 검증

- 네 방향으로 이동할 때 올바른 시트와 프레임 순서가 사용되어야 한다.
- 키를 놓으면 마지막 방향의 대기 이미지로 돌아가야 한다.
- 맵 경계를 넘은 뒤에도 방향과 애니메이션 상태가 정상이어야 한다.
- `--self-test`에서 상태·방향 전환과 프레임 인덱스 계산을 검사한다.
- 기존 맵과 캐릭터 리소스 검증도 계속 통과해야 한다.

<a id="character-loading"></a>
## 캐릭터 로딩과 렌더링

경로와 `character_info.json`, `character.json` 필드는 [resources.md](resources.md#character-schema)에 있다.

이 프로젝트의 C++ 코드에 캐릭터 리소스 로딩 구조를 추가해줘. 리소스 파일과 폴더는 이미 `projects/{project}/characters/` 아래에 준비되어 있으며 수정하지 않는다.

### 로딩과 렌더링

1. 시작 시에는 `character_info.json`만 읽는다.
2. 캐릭터 정의와 텍스처는 해당 캐릭터가 필요할 때 로딩하고 캐시한다.
3. 상대 경로가 characters 폴더 밖으로 나가지 못하게 검사한다.
4. 현재 원형 캐릭터 표시를 기본 캐릭터 `00000001`의 `idle/down` 스프라이트로 교체한다.
5. `anchor`가 캐릭터의 현재 타일 중앙에 놓이도록 렌더링한다.
6. 텍스처 smoothing은 `globalConfig.textureSmooth`를 따른다.
7. 아직 존재하지 않는 방향이나 상태를 임의로 생성하지 않는다. 요청된 조합이 없으면 명확한 오류를 낸다.
8. 현재 이동, 카메라, 맵 전환 규칙은 변경하지 않는다.

### 검증

- 잘못된 최상위 키, 누락 필드, 중복 ID, 잘못된 수치, 폴더 밖 경로, 없는 파일을 거부한다.
- 기본 상태와 방향 이미지가 정상적으로 로딩되어야 한다.
- `--self-test`에서 캐릭터 색인, 기본 캐릭터 정의, 기본 애니메이션과 이미지 크기를 검사한다.
- 기존 맵 자체 검사도 계속 통과해야 한다.

<a id="character-placement"></a>
## 캐릭터 배치 구현

배치 파일 형식과 현재 데이터는 [resources.md](resources.md#character-placement-format)에 있다.

### 목표

`resources/maps/world/character_placements.json`을 읽어 주인공 시작 위치와 현재 맵의 NPC를 배치한다. 리소스 파일과 이미지에는 손대지 말고 C++ 소스코드와 필요한 테스트만 수정한다.

### 구현 요구사항

1. 기존 `projectDirectory()`를 사용해 배치 파일의 절대 경로를 계산한다. 현재 리소스 루트가 `resources`라는 사실을 중복 하드코딩하지 않는다.
2. 기존 JSON 파싱 코드의 엄격한 필드 검증 방식과 오류 메시지 스타일을 따른다.
3. `chapter{n}`이 없거나 형식이 잘못된 경우 파일 경로와 필드 경로가 포함된 명확한 예외를 발생시킨다.
4. `instanceId`는 전체 배치 파일에서 유일해야 하며 빈 문자열을 허용하지 않는다.
5. `characterId`는 `CharacterManager`에 등록된 ID여야 한다.
6. `direction`은 `up`, `down`, `left`, `right` 중 하나이며, 해당 캐릭터의 요청된 `state/direction` 애니메이션이 실제로 존재해야 한다.
7. `position`이 맵 크기 안에 있고 이동 가능한 타일인지 검사한다.
8. 같은 맵에서 `enabled == true`이고 `collision == true`인 캐릭터끼리 같은 위치를 사용할 수 없게 한다.
9. 주인공 시작 위치 역시 맵 범위와 이동 가능 여부를 검사하며 충돌 NPC와 겹칠 수 없다.
10. `CharacterService::placePlayer`의 하드코딩된 `{2, 7}`을 제거하고 선택된 챕터의 `playerStart.position`과 `playerStart.direction`을 사용한다.
11. 주인공의 캐릭터 ID와 시작 맵은 계속 `GameSettings`/`game_config.json`에서 가져온다.
12. 현재 맵에 진입하면 그 맵의 `enabled` NPC만 `CharacterManager::appear`로 생성한다. 다른 맵으로 이동하면 이전 맵의 비플레이어 액터를 제거하고 새 맵의 NPC를 생성한다.
13. 같은 맵을 다시 로드해도 동일한 `instanceId`가 중복 생성되지 않도록 한다.
14. 런타임 액터에 배치 `instanceId`, `collision`, `interactionId`, 소속 chapter/map 좌표를 연결할 수 있는 메타데이터 구조를 추가한다.
15. 렌더링은 현재 맵에 속한 플레이어와 NPC만 대상으로 한다.
16. 플레이어 이동 시 `collision == true`인 NPC가 있는 위치로 진입하지 못하게 한다. 현재 단계에서는 NPC 이동과 `behavior`를 구현하지 않는다.
17. `enabled == false`인 NPC는 생성하거나 충돌 대상으로 사용하지 않는다.
18. `interactionId`는 보관만 하고 대화 시스템은 구현하지 않는다.
19. 배치 리소스는 읽기 전용 원본이다. 플레이 중 변경된 위치를 이 JSON에 다시 쓰지 않는다. 세이브 시스템 연동은 이번 작업 범위에서 제외한다.

### 테스트 요구사항

- 정상 파일 파싱과 `chapter1` 선택
- 주인공 ID가 배치 JSON이 아닌 `game_config.json`에서 오는지 확인
- 주인공 위치와 방향 적용 확인
- `0_0`에서 NPC 한 명이 정확한 위치에 한 번만 생성되는지 확인
- NPC 충돌 칸으로 플레이어가 이동하지 못하는지 확인
- 맵 전환 시 이전 NPC 제거 및 새 맵 NPC 로드 확인
- 잘못된 chapter 키, 중복 instanceId, 알 수 없는 characterId, 범위 밖 position, 막힌 타일, 중복 충돌 위치에 대한 실패 확인
- 기존 캐릭터 애니메이션, 맵 이동과 인접 맵 비동기 로딩 테스트가 계속 통과해야 한다.

### 완료 조건

- 빌드가 성공한다.
- 기존 테스트와 새 배치 테스트가 모두 통과한다.
- 코드에 `projects/sample` 경로나 하드코딩된 캐릭터 배치 좌표가 남지 않는다.
- 이미지, 맵, 캐릭터 JSON과 배치 JSON은 수정하지 않는다.

<a id="npc-movement"></a>
## NPC 자동 이동

`move` 필드 규격과 서문지기 데이터는 [resources.md](resources.md#npc-move)에 있다.

### 목표

`character.json`의 선택적 `move` 필드를 읽어 현재 맵의 NPC가 스스로 타일 단위로 이동하게 한다. 기존 플레이어 입력, 캐릭터 배치, 맵 전환, 애니메이션 구조를 유지한다. 이미지와 리소스 JSON은 수정하지 않고 C++ 소스코드와 테스트만 수정한다.

### 현재 구조

- 게임 루프와 입력: `src/Game.cpp`
- 캐릭터 배치 및 이동 충돌: `src/service/CharacterService.*`
- 캐릭터 정의와 런타임 액터: `src/manager/CharacterManager.*`
- 캐릭터 상태와 애니메이션: `src/model/Character.*`
- 캐릭터 및 선택적 이동 정의: `resources/characters/{characterId}/character.json`
- 배치 정의: `resources/maps/world/character_placements.json`
- 필드 문서: `src/character_move_fields.txt`

`Game`은 입력과 프레임 시간을 조정하고, 실제 위치 변경과 충돌 판단은 서비스/매니저 계층에 위임하는 현재 방향을 유지한다. NPC AI와 JSON 파싱을 `Game` 클래스에 직접 구현하지 않는다.

### 리소스 파싱

1. `CharacterManager::readCharacter()`가 `character.json`을 읽을 때 기존 최상위 필드와 함께 선택적 `move` 필드를 파싱한다.
2. 현재 최상위 필드 검증은 고정된 필드 목록을 사용하므로 `move`를 허용하되 필수로 만들지 않는다. 필수 필드 검사와 선택 필드 검사를 구분한다.
3. `move`가 없으면 정상적인 정지 캐릭터로 처리한다.
4. `move`가 존재하지만 객체가 아니거나 내부 필드가 잘못된 경우 `character.json` 경로와 `move` 필드 위치가 포함된 예외를 발생시킨다.
5. 파싱된 이동 정의는 캐릭터 정의와 함께 캐시한다. 프레임마다 JSON을 다시 읽거나 파싱하지 않는다.
6. 이동 정의와 런타임 타이머를 구분한다. 정의는 캐릭터 ID별로 공유하고 타이머와 routeIndex는 NPC 인스턴스별로 관리한다.

추천 모델 예시:

```cpp
struct MovementDefinition
{
    float speed = 0.f;
    std::vector<Cell> route;
    std::optional<int> radius;
    bool loop = false;
};

struct NpcMovementState
{
    Cell origin;
    float elapsed = 0.f;
    float walkRemaining = 0.f;
    std::size_t routeIndex = 0;
    bool finished = false;
};
```

정확한 타입 배치는 현재 프로젝트 스타일에 맞게 조정해도 되지만 이동 정의를 `Game`에 보관하지 않는다.

### Game 루프 연결

현재 `Game::play`에서 `animation.restart().asSeconds()`를 바로 `characters_.advance()`에 넘긴다. delta time을 한 번만 계산하고 같은 값을 NPC 서비스와 애니메이션에 전달한다.

```cpp
const float deltaSeconds = animation.restart().asSeconds();
service_.advanceNpcs(deltaSeconds);
characters_.advance(deltaSeconds);
```

- 맵을 비동기로 로딩하는 동안에는 NPC 이동을 갱신하지 않는다.
- 로딩 분기에서 애니메이션 시계를 재시작하는 현재 동작을 유지해 로딩 후 큰 delta가 들어오지 않게 한다.
- NPC 이동으로 카메라를 이동하지 않는다.

### NPC 런타임 이동

1. 현재 chapter와 현재 map에 속한 `player == false`, `enabled` 상태의 NPC만 처리한다.
2. `move` 정의가 없는 캐릭터는 건너뛴다.
3. NPC별 elapsed에 delta time을 누적한다.
4. elapsed가 `1 / speed` 이상이면 한 칸 이동을 시도하고 해당 간격만큼 차감한다.
5. 한 프레임에 여러 칸을 순간 이동하지 않도록 프레임당 최대 한 번만 이동한다. 남은 elapsed는 유지하되 지나치게 큰 값은 합리적으로 제한한다.
6. 경로 이동은 현재 routeIndex의 다음 원소를 최초 배치 위치에 더해 목적지를 구한다.
7. 무작위 이동은 상하좌우 한 칸 중 하나를 선택하되 radius 안쪽만 허용한다.
8. 목적지는 현재 맵 범위 안이고 `MapManger::walkable()`이 true여야 한다.
9. 자동 이동 NPC는 인접 맵으로 넘어가지 않는다.
10. 목적지가 플레이어 또는 `collision == true`인 다른 NPC에게 점유된 경우 이동하지 않는다.
11. 여러 NPC가 같은 프레임에 같은 칸을 선택하지 않도록 해당 프레임의 목적지를 예약한다.
12. NPC끼리 서로 위치를 맞바꾸는 이동은 허용하지 않는다.
13. 이동에 성공하면 방향을 계산해 `body.walk(direction)`을 호출한 뒤 `CharacterManager::move()`로 위치를 변경한다.
14. 이동에 실패하면 routeIndex를 변경하지 않고 현재 방향의 `idle` 상태로 둔다.
15. 한 번 이동한 뒤 보행 애니메이션 한 주기 동안 `walk`를 유지한 다음 같은 방향의 `idle`로 전환한다. 보행 주기 길이는 해당 `walk/direction` 애니메이션의 `frames / fps`로 계산하고, fps가 0 이하인 잘못된 보행 애니메이션은 명확한 오류로 처리한다.

### 충돌 처리 변경

현재 `CharacterService::occupied(Cell)`은 플레이어 이동을 위해 NPC만 검사하고 플레이어를 제외한다. NPC 이동에서도 사용할 수 있도록 자기 자신을 제외하는 일반 형태로 변경한다.

```cpp
bool occupied(Cell position, int ignoredInstance = -1) const;
```

- 플레이어는 항상 점유 대상으로 포함한다.
- NPC는 `collision == true`인 경우만 점유 대상으로 포함한다.
- `ignoredInstance`와 같은 액터는 제외한다.
- 플레이어 이동 시에는 플레이어 인스턴스를 `ignoredInstance`로 전달한다.
- NPC 이동 시에는 해당 NPC 인스턴스를 전달한다.

### 맵 진입과 상태 수명

1. `CharacterService::enterMap()`이 NPC를 생성할 때 해당 캐릭터의 선택적 `move` 정의를 확인하고 인스턴스별 이동 상태를 준비한다.
2. `origin`은 배치 JSON의 최초 position이며 route 상대 좌표의 기준이다.
3. 이동 상태는 안정적인 `instanceId`를 키로 관리한다.
4. 다른 맵으로 나갔다 돌아와도 같은 실행 세션에서는 현재 위치, routeIndex와 finished 상태를 복구한다.
5. 화면 밖 다른 맵의 NPC는 갱신하지 않는다.
6. 이동 상태를 `character.json` 또는 `character_placements.json`에 다시 쓰지 않는다.
7. 세이브 파일 영속화는 이번 작업 범위에서 제외한다.

### 테스트 요구사항

- character.json에 move가 없을 때 NPC가 정지 상태로 유지되는지 확인
- move가 객체가 아니거나 알 수 없는 필드를 포함할 때 실패하는지 확인
- speed가 0, 음수, 문자열 또는 누락된 경우 실패 확인
- type, intervalMs, idleChance와 기타 알 수 없는 필드 거부 확인
- route/radius 동시 사용 및 둘 다 누락된 경우 실패 확인
- route 첫 좌표, 인접성, loop 연결 검증
- radius 음수 거부 확인
- speed 0.8에서 약 1.25초마다 한 칸만 이동하는지 확인
- 서문지기가 `(5,7) -> (6,7) -> (7,7) -> (6,7)` 순서로 움직이는지 확인
- 목적지가 벽, 맵 밖, 플레이어 또는 충돌 NPC일 때 이동하지 않는지 확인
- 실패한 경로 이동이 routeIndex를 소비하지 않는지 확인
- 맵 로딩 중과 다른 맵의 NPC가 이동하지 않는지 확인
- 맵 재진입 시 같은 세션의 위치와 routeIndex 복구 확인
- 플레이어 입력, 플레이어 충돌, 배치 로딩, 맵 전환과 애니메이션 기존 테스트가 계속 통과하는지 확인

### 완료 조건

- 빌드와 모든 테스트가 성공한다.
- `Game`에는 delta time 전달 호출 외의 NPC 판단 로직을 넣지 않는다.
- `move` 정의는 character.json과 함께 캐릭터별로 한 번만 로드되고 캐시된다.
- 리소스 이미지, `character.json`, `character_placements.json`은 수정하지 않는다.
- 코드에 `projects/sample` 경로나 특정 NPC의 ID/좌표를 하드코딩하지 않는다.

<a id="ground-layers"></a>
## 바닥 타일과 오브젝트 레이어

바닥·오브젝트 파일 구성은 [resources.md](resources.md#ground-object-assets)에 있다.

### 목표

현재 한 맵 셀 ID가 바닥과 오브젝트 역할을 동시에 담당하는 구조를 다음처럼 분리한다.

1. `.map` 파일은 풀·길·물 같은 바닥 타일 그리드만 보관한다.
2. `resources/objects/object_info.json`은 오브젝트의 이미지, 크기, 정렬 기준점과 충돌 마스크를 정의한다.
3. `world/object_placements.json`은 chapter와 map별 오브젝트 인스턴스 위치를 보관한다.
4. 렌더링할 때 바닥 전체를 먼저 그린다.
5. 그 후 단일 이미지 오브젝트와 캐릭터를 발 위치 기준으로 함께 Y 정렬하여 그린다.
6. 이동 가능 여부는 바닥 타일과 오브젝트 충돌 마스크를 모두 검사한다.

리소스 파일은 이미 새 구조로 변환되어 있다. 이번 작업에서는 리소스 형식을 다시 바꾸거나 이미지를 재생성하지 말고 C++ 코드와 관련 테스트만 수정한다.

### 데이터 구조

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

### 매니저 책임 분리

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

### JSON 파싱과 검증

현재 프로젝트의 엄격한 JSON 필드 검사를 유지한다.

#### resources/objects/object_info.json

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

`occlusion`이 존재하는 경우의 파싱, 인스턴스별 렌더 상태와 반투명 처리 요구사항은 [가림 오브젝트 반투명](#occlusion)을 함께 적용한다. 이 필드를 알 수 없는 필드로 거부하면 안 된다.

오류에는 파일 경로, 오브젝트 ID와 잘못된 필드 또는 행 번호를 포함한다.

#### object_placements.json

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

### 기존 renderLayer 제거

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

### 맵 데이터와 바닥 렌더링

`MapData::tiles`를 유지해도 되지만 의미는 바닥 그리드로 한정한다. 가능하면 혼동을 줄이기 위해 `ground` 또는 `groundTiles`로 이름을 변경하고 관련 접근자도 일관되게 수정한다.

렌더링 순서의 첫 단계에서 현재 카메라의 오버스캔 범위에 있는 모든 바닥 셀을 즉시 그린다.

- 모든 유효 셀에는 바닥 타일이 있어야 한다.
- 오브젝트가 있는 셀도 바닥을 먼저 그린다.
- 바닥은 Y 정렬 렌더 큐에 넣지 않는다.
- 기존 카메라 실수 좌표, 공통 `camX`/`camY` 반올림, scissor와 오버스캔 정책을 유지한다.

### 오브젝트 렌더링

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

### 캐릭터와 통합 Y 정렬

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

### 충돌 처리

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

### 권장 로드 순서

1. `resources/maps/map_info.json`과 global config 로드
2. `resources/objects/object_info.json` 로드 및 정의 검증
3. chapter 선택
4. chapter의 `.map` 파일 로드 및 바닥 ID 검증
5. `object_placements.json`에서 해당 chapter 배치 로드
6. 배치가 참조하는 map 및 object ID 검증
7. `ObjectManager`가 맵별 오브젝트 목록과 오브젝트 충돌 그리드 생성
8. 현재 맵과 인접 맵 프리로드

프로젝트의 실제 생성 순서에 맞춰 조정할 수 있지만, 정의가 준비되기 전에 배치를 검증하거나 맵 크기를 알기 전에 경계를 검증하면 안 된다.

### 테스트 요구사항

기존 자체 검증 또는 테스트 구조에 다음 사례를 추가한다.

#### JSON 검증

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

#### 충돌

- 통과 가능한 바닥 + 오브젝트 없음: 통과
- 통과 불가능한 바닥 + 오브젝트 없음: 차단
- 통과 가능한 바닥 + collision `1`: 차단
- 통과 가능한 바닥 + collision `0`: 통과
- 6×7 고목의 1~6행: 통과
- 6×7 고목의 7행: 차단
- 인접 맵 착지 셀에 collision `1`: 전환 거부

#### 렌더 정렬

- 모든 바닥이 오브젝트와 캐릭터보다 먼저 그려짐
- 오브젝트 위쪽에 있는 캐릭터: 오브젝트가 캐릭터 뒤가 아니라 캐릭터 위에 그려져 수관에 가려짐
- 오브젝트 정렬 기준보다 아래에 있는 캐릭터: 캐릭터가 오브젝트 위에 그려짐
- 동일 sortY에서 오브젝트 후 캐릭터 순서가 안정적임
- 큰 오브젝트가 단일 draw item임
- 화면 밖에서 시작하지만 이미지 일부가 보이는 큰 오브젝트가 culling되지 않음

### 유지해야 할 동작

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

### 완료 조건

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

<a id="y-sort"></a>
## 오브젝트와 캐릭터 Y 정렬

`map_info.json`의 ground/object 구분은 [resources.md](resources.md#map-info-objects)에 있다.

### 목표

현재 모든 맵 타일을 먼저 그리고 캐릭터를 마지막에 그리는 방식을 수정한다. 풀과 길 같은 바닥은 항상 캐릭터 아래에 그리고, 나무·바위·집 같은 오브젝트와 캐릭터는 월드 Y축의 발 위치를 기준으로 함께 정렬한다.

결과적으로 다음 동작이 필요하다.

- 캐릭터의 발이 오브젝트 기준선보다 위에 있으면 오브젝트 뒤에 가려진다.
- 캐릭터의 발이 오브젝트 기준선보다 아래에 있으면 오브젝트 앞에 표시된다.
- 이동 중인 플레이어와 NPC는 논리 타일 좌표가 아니라 보간된 시각 좌표로 정렬된다.
- 현재 구현된 부드러운 플레이어 이동, 공통 카메라 오프셋, 픽셀 반올림과 오버스캔을 유지한다.

이번 작업에서는 C++ 코드, 테스트와 `resources/maps/map_info.json`의 렌더 레이어 필드만 수정한다. 이미지 파일, `.map` 파일, 캐릭터 JSON과 배치 JSON은 수정하지 않는다.

### 현재 구조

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

### TileInfo 변경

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

### 렌더링 단계

`Game::drawGame()`을 다음 세 단계로 나눈다.

#### 1. 공통 카메라 및 scissor 준비

- 현재처럼 플레이어의 보간된 시각 위치로 카메라 원점을 계산한다.
- `camX`, `camY`를 픽셀 단위로 한 번만 반올림한다.
- 타일과 캐릭터 모두 동일한 `camX`, `camY`를 사용한다.
- 현재의 한 칸 오버스캔 범위를 유지한다.
- scissor는 ground, object, actor를 모두 그린 뒤 복원한다. 현재처럼 타일 직후 복원하면 캐릭터와 높은 오브젝트가 맵 표시 영역 밖으로 새어 나올 수 있다.

#### 2. ground 타일 그리기

- 오버스캔 범위의 모든 셀을 순회한다.
- 맵 밖 또는 빈 타일은 기존 빈 타일 처리 방식을 유지한다.
- `renderLayer == Ground`인 타일만 즉시 그린다.
- `renderLayer == Object`인 타일은 즉시 그리지 않고 정렬 항목으로 수집한다.

#### 3. object와 actor 정렬 후 그리기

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

### 정렬 기준

#### object 타일

타일의 아래쪽 경계를 기준으로 한다.

```cpp
objectSortY = static_cast<float>(mapY + 1) * tileSize;
```

또는 타일 크기를 제외한 월드 타일 단위 `mapY + 1.f`로 통일해도 된다. object와 actor가 반드시 같은 단위를 사용해야 한다.

#### actor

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

#### 동률 처리

정렬 결과가 프레임마다 바뀌어 깜빡이지 않도록 안정적인 보조 키를 사용한다.

권장 순서:

1. `sortY` 오름차순
2. 정확히 같은 sortY라면 object를 먼저, actor를 나중에 그린다.
3. 같은 종류끼리는 월드 X 좌표, 타일 순번 또는 actor instance 정수 ID로 안정적으로 정렬한다.

부동소수점 값을 임의의 epsilon으로 매 프레임 다르게 비교하지 않는다. 동일 계산에서 나온 값은 명시적인 보조 키로 처리한다.

### 캐릭터 렌더링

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

### object 렌더링

- object 타일의 화면 좌표 계산은 ground 타일과 동일하다.
- 공통 `camX`, `camY`를 사용한다.
- object 항목을 그릴 때 기존 `drawTile()`과 `TilePictures` 캐시를 재사용한다.
- object를 다시 그리기 위해 텍스처를 중복 로드하지 않는다.
- 정렬용 데이터에는 텍스처 복사본을 넣지 않는다.

### 큰 나무와 큰 집

현재 큰 나무는 2×2 타일 조각, 큰 집은 3×3 타일 조각으로 구성돼 있으며 각 이미지는 타일 셀 크기로 잘려 있다. 이번 구현에서는 각 조각을 해당 월드 행의 독립 object 항목으로 정렬한다.

예상 동작:

- 캐릭터가 큰 오브젝트의 위쪽에 있으면 아래쪽 오브젝트 행이 나중에 그려져 캐릭터를 가린다.
- 캐릭터가 큰 오브젝트의 아래쪽에 있으면 캐릭터가 전체 오브젝트보다 뒤에 정렬되지 않고 앞에 표시된다.
- 오브젝트 내부 타일은 진입 불가능하므로 캐릭터가 같은 셀을 점유하지 않는다.

검수 중 캐릭터가 큰 오브젝트의 행 사이에서 잘리는 현상이 실제로 발견될 경우에만 여러 타일을 하나의 렌더 오브젝트로 묶는 후속 구조를 고려한다. 이번 작업에서 오브젝트 그룹 ID, footprint JSON 또는 별도 오브젝트 파일을 추가하지 않는다.

### 반투명 처리 제외

이번 작업에서는 캐릭터가 완전히 가려질 때 나무나 집을 반투명하게 만드는 기능을 구현하지 않는다.

다음 필드와 기능도 추가하지 않는다.

- `occludesPlayer`
- 오브젝트 알파 애니메이션
- 캐릭터 실루엣 표시
- 지붕 자동 숨김
- foreground 레이어

먼저 Y축 정렬만 적용하고 실제 플레이에서 가시성 문제가 확인된 후 별도 작업으로 추가한다.

### 충돌과 게임 상태

- `renderLayer`는 시각적 순서만 결정한다.
- `canEnter`, 캐릭터 충돌, NPC 목적지 예약과 맵 전환 로직을 변경하지 않는다.
- 캐릭터가 오브젝트 뒤에 그려져도 논리 위치와 충돌 원은 그대로 유지한다.
- 렌더링 정렬을 위해 `CharacterManager::Actor` 배열 순서를 변경하지 않는다.

### 성능 요구사항

- 현재 화면 크기는 27×15 타일이며 한 칸 오버스캔을 포함해도 정렬 항목 수가 작으므로 프레임별 벡터 수집 및 `std::stable_sort` 사용이 가능하다.
- 텍스처를 프레임마다 다시 로드하지 않는다.
- 필요하면 렌더 항목 벡터의 capacity를 예상 타일 수와 액터 수만큼 예약한다.
- 화면 밖의 object와 다른 맵의 actor는 정렬 목록에 넣지 않는다.

### 테스트 요구사항

#### map_info 파싱

- 모든 타일에 renderLayer가 있으면 정상 로드
- renderLayer 누락 거부
- 문자열이 아닌 값 거부
- ground/object 이외의 값 거부
- 알 수 없는 필드 검사가 계속 동작
- 물과 막힘 타일이 canEnter false이면서 ground로 정상 로드되는지 확인

#### 정렬 함수

정렬 키 계산을 가능한 한 작은 순수 함수로 분리해 테스트한다.

- 오브젝트보다 위에 있는 actor의 sortY가 더 작은지 확인
- 오브젝트보다 아래에 있는 actor의 sortY가 더 큰지 확인
- actor 앵커의 발 위치 보정이 포함되는지 확인
- 동일 sortY에서 object가 actor보다 먼저 그려지는지 확인
- 여러 actor가 동일 행에 있을 때 instance ID로 안정적인 순서가 유지되는지 확인
- 이동 절반 지점의 actor가 논리 y가 아닌 slide의 visual y로 정렬되는지 확인

#### 렌더링 회귀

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

### 완료 조건

- 빌드와 전체 테스트가 성공한다.
- `map_info.json`의 모든 타일에 올바른 renderLayer가 존재한다.
- ground 타일은 항상 먼저 그려진다.
- object와 actor가 발 위치 기준으로 안정적으로 Y축 정렬된다.
- 이동 중 캐릭터는 보간된 실수 좌표로 정렬된다.
- 타일과 캐릭터가 동일한 한 번의 카메라 픽셀 반올림을 사용한다.
- 카메라 지수 보간을 추가하지 않는다.
- 충돌, 맵 전환, NPC 이동과 플레이어 이동 로직은 변경되지 않는다.
- 이미지, `.map`, 캐릭터 JSON과 배치 JSON은 수정하지 않는다.

<a id="occlusion"></a>
## 가림 오브젝트 반투명

`occlusion` 필드는 [resources.md](resources.md#occlusion-format)에 있다.

### 목표

주인공이 큰 나무 같은 오브젝트 뒤로 들어가 실제로 가려질 때 해당 오브젝트를 부드럽게 반투명하게 만든다. 주인공이 오브젝트 영역을 벗어나거나 오브젝트보다 앞에 표시되는 위치로 이동하면 다시 완전 불투명하게 복원한다.

이번 작업에서는 C++ 코드와 관련 테스트만 수정한다. 다음 리소스에는 이미 `occlusion` 데이터가 적용되어 있으므로 JSON이나 이미지 파일을 다시 수정하지 않는다.

- `resources/objects/object_info.json`
- `resources/objects/images/*.png`
- `resources/maps/world/object_placements.json`

현재 적용된 바닥·오브젝트 분리, `ObjectManager`, 오브젝트 단일 스프라이트 렌더링, 캐릭터와 오브젝트의 Y 정렬, 부드러운 이동과 공통 카메라 오프셋을 유지한다.

### 현재 관련 코드

- 오브젝트 정의·배치: `src/manager/ObjectManager.hpp`, `src/manager/ObjectManager.cpp`
- 오브젝트 텍스처와 렌더링: `src/Game.hpp`, `src/Game.cpp`
- `Game::objectTexture()`
- `Game::drawObject()`
- `Game::drawGame()`의 `WorldDraw` 수집과 정렬
- 플레이어 보간 좌표: `CharacterService::slide()`
- 프레임 delta: `Game::run()`의 `deltaSeconds`

현재 `Game::drawObject()`는 새 `sf::Sprite`를 만들고 위치만 설정한 뒤 그린다. 여기에 인스턴스별 알파를 적용하되 텍스처 자체를 수정하면 안 된다.

### 데이터 구조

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

### JSON 파싱과 검증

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

### 가림 판정에 사용할 플레이어

NPC가 아니라 주인공만 오브젝트 페이드를 발생시킨다.

현재 맵과 chapter에 속하고 `actor.player == true`인 액터를 찾는다. 플레이어가 없으면 모든 오브젝트의 목표 알파는 `255`다.

플레이어의 정수 논리 위치만 사용하지 말고 `CharacterService::slide()`가 반환하는 보간된 `tileX`, `tileY`를 사용한다. 이동 중에도 페이드 전환이 자연스러워야 한다.

마스크 셀 판정에는 보간 좌표에서 가장 가까운 현재 셀을 일관된 방식으로 계산한다. 예:

```cpp
const int playerCellX = static_cast<int>(std::floor(tileX + 0.5f));
const int playerCellY = static_cast<int>(std::floor(tileY + 0.5f));
```

프로젝트의 캐릭터 좌표 정의와 맞는 동일한 변환을 테스트에서 고정한다. X와 Y에 서로 다른 반올림 방식을 사용하지 않는다.

### 페이드 조건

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

### 알파 보간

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

### 렌더링 적용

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

### 상태 수명

- chapter를 새로 로드하거나 프로젝트를 바꾸면 존재하지 않는 instance 상태를 제거한다.
- map을 벗어났다가 다시 돌아올 때 이전의 반투명 상태가 계속 남아 보이지 않게 한다.
- 현재 맵이 바뀌면 새 맵 인스턴스는 기본 `255`에서 시작하고, 첫 업데이트부터 현재 플레이어 위치에 맞는 목표값으로 접근한다.
- 보이지 않는 다른 맵의 모든 인스턴스를 매 프레임 업데이트하지 않는다.
- 현재 맵에 존재하지 않는 오래된 `instanceId` 상태를 무한히 누적하지 않는다.

간단한 방식은 맵 또는 chapter 전환을 감지해 `objectRenderStates_`를 비우는 것이다.

### 테스트 요구사항

#### JSON 검증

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

#### 가림 판정

- 주인공이 mask `1` 셀에 있고 오브젝트가 앞에 있음: 페이드
- 주인공이 mask `0` 셀에 있음: 불투명
- 주인공이 오브젝트 범위 밖: 불투명
- 같은 종류의 나무 두 개 중 하나만 가림: 해당 instance만 페이드
- NPC만 뒤에 있음: 페이드하지 않음
- 플레이어가 오브젝트보다 앞에 정렬됨: 페이드하지 않음
- 시각 사각형이 겹치지 않음: 페이드하지 않음
- 다른 map 또는 chapter의 오브젝트: 상태 변경 없음

#### 보간과 수명

- 같은 총 시간이라면 30 FPS와 60 FPS에서 거의 같은 알파값
- 가림 시작 시 `255`에서 `160` 방향으로 감소
- 가림 해제 시 `255` 방향으로 증가
- 알파가 범위를 벗어나지 않음
- 맵 전환 후 이전 반투명 상태가 남지 않음

가능하면 순수 helper로 가림 판정과 알파 보간을 분리해 렌더 창 없이 테스트한다.

### 유지해야 할 동작

- 바닥을 먼저 그리고 오브젝트·캐릭터를 함께 Y 정렬하는 순서
- 큰 오브젝트를 단일 스프라이트로 한 번만 그리는 구조
- 플레이어와 NPC의 부드러운 이동
- 공통 카메라 오프셋과 한 번의 픽셀 반올림
- texture smoothing 비활성화
- 오브젝트 충돌 마스크
- 인접 맵 이동과 비동기 프리로드
- `ObjectManager`, `MapManger`, `CharacterManager` 책임 분리
- 48×48 타일 크기

### 완료 조건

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

<a id="slopes"></a>
## 경사와 절벽 이동

`slope_info.json`과 `slope_placements.json`은 [resources.md](resources.md#slope-schema)에 있다.

### 목표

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

### 유지할 구조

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

### 데이터 구조 변경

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

### 로드와 검증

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

### 한 칸 이동 판정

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

#### 일반 바닥과 계단 이동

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

### 인접 맵 전환

`beginNeighbor()`, `readNeighbor()`와 landing 검증에서 elevation 관련 인자와 비교를 모두 제거한다.

인접 맵 착지 조건은 다음뿐이다.

1. 대상 맵이 존재한다.
2. 대응 landing 좌표가 맵 내부다.
3. landing 바닥 타일의 `canEnter`가 true다.
4. landing 셀에 충돌 오브젝트가 없다.

source 셀과 landing 셀의 높이를 비교하지 않는다. 비동기 로딩에서는 필요한 타일 진입 정보와 오브젝트 blocked grid만 값으로 전달하고 manager 내부 컨테이너 참조를 캡처하지 않는다.

맵 경계의 절벽은 `.map`의 `canEnter: false` 타일이 전환을 막는다. 입구 타일은 양쪽 맵에서 직접 연결되도록 리소스가 배치되어 있다.

### CharacterService

플레이어와 NPC의 방향이 있는 실제 이동은 계속 `maps_.canStep(current, next)`를 사용한다.

적용 대상을 유지한다.

- 플레이어 키 입력과 glide 시작
- NPC 랜덤 이동
- NPC route 이동
- NPC radius 제한 이동

맵 밖으로 나가는 입력은 현재처럼 `canStep()` 실패 후 `beginNeighbor(next)`로 넘긴다. 맵 내부에서 절벽이나 오브젝트에 막힌 좌표를 이웃 맵 전환으로 오인하지 않도록 기존 `beginNeighbor()`의 경계 검사를 유지한다.

### 렌더링

렌더링 변경은 없다.

- 경사와 절벽은 바닥 타일로 먼저 그린다.
- 별도의 경사 스프라이트나 높이 오프셋을 추가하지 않는다.
- 카메라, 캐릭터 위치, 오브젝트·캐릭터 Y 정렬, 오브젝트 투명화는 유지한다.

### 테스트 변경

기존 elevation 전용 테스트는 제거한다.

- elevation 파일 파싱·누락·크기·값 검증
- `elevationCount()`
- `elevationAt()`
- 서로 다른 높이의 일반 셀 이동 거부
- 맵 경계 높이 일치·불일치
- `elevationDelta`와 `lowerElevation` 검증

다음 테스트를 유지하거나 추가한다.

#### 리소스

- Chapter 1 맵 10개와 경사 6개 로드
- 새 `slope_info.json` 스키마 정상 로드
- `elevationDelta`가 들어오면 알 수 없는 필드로 거부
- 새 `slope_placements.json` 스키마 정상 로드
- `lowerElevation`이 들어오면 알 수 없는 필드로 거부
- 중복 ID, 알 수 없는 slope ID, 경계 밖 배치, 겹침과 맞닿은 경사 거부
- 실제 map 경사 타일 불일치 거부

#### 이동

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

#### 맵 전환

- 통과 가능한 landing으로 전환 허용
- 절벽 landing 전환 거부
- 오브젝트가 막는 landing 전환 거부
- 실제 `MapBounds`의 인접 맵 경계를 순회해 통과 가능한 landing과 차단된 landing 검증
- 비동기 프리로드와 cached neighbor 모두 같은 결과

### 완료 조건

1. 프로젝트가 빌드되고 전체 self-test가 통과한다.
2. 실행 중 `.elevation` 파일을 읽거나 요구하지 않는다.
3. 코드와 테스트에 `elevationAt`, `elevationCount`, `elevationDelta`, `lowerElevation` 의존성이 남지 않는다.
4. 절벽 타일을 직접 통과할 수 없다.
5. 6개 경사는 상하 양방향으로 통과 가능하다.
6. 같은 경사 내부뿐 아니라 계단과 옆의 일반 타일 사이도 양방향 이동이 가능하다.
7. 동쪽 숲의 도로 입구와 인접 맵 전환이 정상 동작한다.
8. 오브젝트 충돌, 부드러운 이동, 카메라, 렌더 순서와 투명화에 회귀가 없다.

작업 완료 후 변경한 코드 파일, 제거한 elevation 관련 구조, 최종 경사 이동 규칙, 맵 전환 판정, 실행한 빌드·테스트와 남은 제한 사항을 보고한다.

<a id="object-collision"></a>
## 대각선 필드 오브젝트 충돌·정렬

오브젝트 리소스 계약은 [resources.md](resources.md#object-collision-contract)에 있다.

### 역할

당신은 C++20, SFML 3, 논리 타일 충돌과 아이소메트릭 렌더링에 숙련된 게임 클라이언트 개발자다.

현재 필드는 `64×32` 대각선 다이아몬드 뷰로 전환되었지만 오브젝트 충돌·정렬 데이터 일부가 과거 직교 화면의 의미를 유지하고 있다. 현재 저장소와 `resources/objects/object_info.json`을 먼저 확인하고, 이미 적용된 JSON 변경을 보존하면서 코드 수정·검증까지 완료하라.

### 핵심 결론

대각선 뷰에서도 충돌의 진실의 원천은 기존 논리 `Cell{x,y}` 사각 격자다.

```text
instance.position + collision의 local cell → blocked world Cell
```

따라서 `ObjectManager::blocked()`, `MapManger::canStep()`과 4방향 논리 이동을 회전하거나 화면 좌표 기반으로 바꾸지 않는다. 수정 대상은 다음 세 가지다.

1. 이미지 픽셀 `anchor`와 논리 배치점의 일치
2. 다중 셀 오브젝트의 앞뒤 정렬 깊이 계산
3. 충돌·가림 마스크를 화면에서 확인할 수 있는 디버그 표시

### 확인된 구조 문제

현재 `FieldController::drawObject()`는 `sortAnchor`를 다음 두 목적으로 동시에 사용한다.

- 이미지 `anchor`를 붙일 논리 위치
- 오브젝트 전체의 단일 draw sort 깊이

이미지 배치점으로 사용하는 것은 맞지만, 3×3 이상 오브젝트의 정렬 깊이를 중앙 배치점 하나로 결정하면 오브젝트의 서로 다른 가장자리를 지나는 캐릭터와 앞뒤 관계가 틀릴 수 있다.

예를 들어 4×3 건물의 충돌 셀은 여러 `x+y` 깊이에 걸쳐 있다. 중앙 하단점 하나만 정렬 키로 사용하면 한쪽에서는 플레이어가 건물 앞에 있는데 뒤로 그려지고, 반대쪽에서는 건물 뒤에 있는데 앞으로 그려질 수 있다.

### 절대 원칙

1. 논리 collision 마스크를 화면에서 45도 회전해 별도 배열로 만들지 않는다.
2. 충돌 판정에 SFML 좌표나 스프라이트 pixel bounds를 사용하지 않는다.
3. 이미지 alpha를 런타임 충돌 판정의 진실의 원천으로 사용하지 않는다.
4. `anchor`, `sortAnchor`, collision과 occlusion의 역할을 섞지 않는다.
5. 오브젝트 이미지 크기를 `size × tileSize`로 강제하지 않는다.
6. `object_placements.json`의 위치를 일괄 변환하지 않는다. 디버그 표시로 확인된 인스턴스만 조정한다.
7. 기존 사용자 변경분과 백업을 보존한다.

### 1. JSON 로드 검증 강화

`ObjectManager`의 오브젝트 정의 로더를 다음 기준으로 강화한다.

- 모든 활성 오브젝트에 `anchor: [pixelX, pixelY]`를 필수로 요구한다.
- `anchor.x`는 `0..imageWidth`, `anchor.y`는 `0..imageHeight` 범위여야 한다. 이미지 바로 아래쪽 발 기준점은 `y == imageHeight`를 허용한다.
- `sortAnchor.x`는 `0..size.x-1`, `sortAnchor.y`는 `0..size.y-1` 범위의 footprint 내부 위치로 제한한다. 소수 좌표는 허용한다.
- `collision`과 `occlusion.mask` 행·열 크기가 `size`와 정확히 일치해야 한다.
- collision에 최소 한 셀이 필요한 것은 아니다. 통과 가능한 풀처럼 전부 `0`인 오브젝트를 허용한다.
- 이미지 파일 존재와 크기 0 여부를 계속 검증한다.

`ObjectVisualAnchor::explicitPixels` fallback은 마이그레이션이 끝났으므로 제거하거나, 최소한 활성 리소스에서 누락 시 즉시 오류로 처리한다.

### 2. 이미지 배치

오브젝트 이미지 배치는 현재와 같은 개념을 유지한다.

```cpp
const float footX = instance.position.x + info.sortAnchor.x;
const float footY = instance.position.y + info.sortAnchor.y;
const IsoPoint foot = projection.project(footX, footY, elevation);

sprite.setOrigin({info.visualAnchor.pixelX, info.visualAnchor.pixelY});
sprite.setPosition(worldToDesign(foot));
```

`sortAnchor` 이름은 기존 JSON 호환을 위해 유지할 수 있지만, 코드 주석에는 이것이 이미지의 논리 배치점이라는 사실을 명확히 기록한다.

### 3. 정렬 깊이 분리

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

### 4. 가림 처리

`occlusion.mask`는 플레이어가 오브젝트 뒤에 있을 때 투명화할 논리 셀이다. 충돌 마스크와 별도로 유지한다.

- 플레이어 셀이 occlusion mask의 `1`에 포함되는지 검사한다.
- 깊이 비교에는 기존 중앙 `sortAnchor`가 아니라 `objectSortDepth()` 또는 별도의 명확한 front depth helper를 사용한다.
- 플레이어가 오브젝트의 front depth보다 앞에 있으면 fade하지 않는다.
- 이동 보간 중에는 플레이어의 보간된 논리 좌표를 투영해 비교한다.
- 나무와 고목의 기존 fade speed와 alpha는 보존한다.

### 5. 충돌 디버그 오버레이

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

### 6. 충돌 판정 경로 정리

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

### 7. 현재 JSON 보정값 검증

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

### 8. 필수 테스트

#### 데이터/단위 테스트

- 1×1, 2×2, 3×3 collision mask가 올바른 world cell에 구워짐
- 여러 오브젝트의 collision이 합쳐질 때 blocked 상태 유지
- collision이 전부 0인 장식 오브젝트
- anchor 범위 오류, 마스크 크기 오류 즉시 거부
- `objectSortDepth()`가 가장 앞쪽 막힌 셀의 projected Y를 반환
- 같은 depth에서 정렬 결과가 프레임마다 바뀌지 않음

#### 필드 smoke test

- 바위 네 방향 접근
- 큰 나무의 줄기·뿌리 주변 이동
- 작은 오두막과 3×3/4×3 건물 주변 이동
- 고목의 중앙 몸통과 바깥쪽 빈 공간 이동
- 클릭 이동과 키보드 이동의 충돌 결과 일치
- NPC가 오브젝트를 통과하지 않음
- 나무 뒤 플레이어 fade와 앞쪽 표시
- 줌 0.5 / 1 / 2에서 overlay와 오브젝트 정렬 유지
- 전투 진입과 복귀 후 blocked grid 유지

### 완료 조건

- 보이는 오브젝트 바닥과 빨간 충돌 다이아몬드가 합리적으로 일치한다.
- 논리 collision 배열을 화면 방향에 맞춰 임의 회전하지 않는다.
- 이미지 배치 anchor와 draw sort depth가 코드에서 별도로 계산된다.
- 키보드, 클릭 이동과 NPC가 같은 blocked grid를 사용한다.
- 큰 오브젝트 앞뒤에서 캐릭터 draw order가 일관된다.
- 활성 경로는 계속 `object_info.json`, `images/`, `object_placements.json`이다.
- Debug x64 빌드가 경고 0개, 오류 0개다.

### 결과 보고

1. 수정한 코드와 JSON 파일
2. 최종 anchor·sortAnchor·collision 표
3. `objectSortDepth()` 규칙
4. 디버그 overlay 조작 키와 색상 의미
5. 실제 이동·정렬·가림 테스트 결과
6. 추가 조정한 배치 인스턴스와 이유
7. 단일 대형 스프라이트 정렬에 남은 한계

<a id="isometric-world"></a>
## 필드 대각선 쿼터뷰

필드 캐릭터의 방향 파일과 매핑 표는 [resources.md](resources.md#field-direction)에 있다.

### 역할

당신은 C++20, SFML 3, 2D 타일 엔진과 아이소메트릭 렌더링에 숙련된 게임 클라이언트 개발자다.

현재 프로젝트는 전투 화면만 대각선 다이아몬드 방식이고, 필드·탐색 화면은 정사각형 탑다운 방식이다. 기존 필드의 게임 규칙과 맵 데이터를 유지하면서 **필드를 포함한 게임 전체 화면을 동일한 대각선 쿼터뷰 방식으로 전환**하라.

이 문서는 설계 제안서가 아니라 실제 코드 구현 지시서다. 저장소의 현재 코드를 먼저 확인하고, 기존 사용자 변경분을 보존하면서 구현·검증까지 완료하라.

### 최종 목표

- 필드와 전투가 같은 대각선 화면 문법을 사용한다.
- 논리 맵은 기존 `Cell{x, y}` 사각 격자와 상하좌우 4방향 이동을 유지한다.
- 화면에 그릴 때만 논리 좌표를 다이아몬드 좌표로 투영한다.
- 키보드의 상하좌우 입력은 기존 논리 방향을 유지하므로 캐릭터는 화면에서 네 대각선 방향으로 움직인다.
- 마우스 선택, 클릭 이동, 카메라 추적, 오브젝트 가림, Y 정렬도 투영 좌표를 기준으로 정확하게 동작한다.
- 기존 월드 맵 연결, 충돌, 경사, NPC 이동, 대화, 적 접촉 전투 진입 기능을 보존한다.
- 전투에서 이미 검증한 `64×32` 타일, 높이 단계와 캐릭터 방향 매핑 원칙을 필드에도 일관되게 적용한다.

특정 상용 게임의 그래픽이나 코드를 복제하지 않는다. 대각선 쿼터뷰의 좌표계와 렌더링 방식만 사용한다.

### 현재 프로젝트 기준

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

### 범위

#### 포함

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

#### 제외

- 논리 8방향 이동
- 카메라 회전
- 자유 높이의 3D 지형
- 실시간 광원과 그림자
- 전투 규칙 재설계
- 모든 그래픽 리소스의 신규 제작
- 기존 `.map` 파일의 셀 좌표 재배치

### 절대 원칙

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

### 1. 변경 전 백업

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

### 2. 공용 투영 모듈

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

### 3. 필드 좌표와 이동 표현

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

### 4. 필드 카메라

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

### 5. 월드 맵과 인접 맵 배치

`.map` 파일의 셀 배열과 맵 좌표는 변경하지 않는다.

여러 맵 조각을 함께 그릴 때 먼저 각 맵의 논리 월드 오프셋을 계산한다.

```cpp
worldCellX = mapLogicalOriginX + localCellX;
worldCellY = mapLogicalOriginY + localCellY;
```

그 후 `worldCellX`, `worldCellY`를 한 번만 투영한다. 각 맵을 개별 화면 사각형으로 배치한 뒤 회전시키는 방식은 금지한다.

인접 맵의 크기가 같다는 기존 가정이 있다면 검증 코드로 명시한다. 크기가 다를 수 있다면 `MapBounds`에서 누적 논리 원점을 계산하고 경계 셀의 착지 좌표가 기존과 동일하게 유지되도록 한다.

`MapManger::beginNeighbor()`, `pollNeighbor()`, `readNeighbor()`의 논리 이동과 비동기 로딩은 보존한다. 변경 대상은 화면 배치와 culling 계산이다.

### 6. 필드 타일 렌더링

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

요구사항:

- `Character`의 논리 direction 문자열은 `up/down/left/right`로 유지한다.
- 렌더링 계층이 리소스 variant와 `mirrorX`를 결정한다.
- 수평 반전 시 발 앵커 위치가 변하지 않도록 origin과 음수 scale을 함께 처리한다.
- 필드 idle/walk가 아직 준비되지 않은 캐릭터는 명시적 오류 또는 개발용 호환 정책을 사용한다.
- 기존 직교 이미지를 자동으로 대각선 원본으로 간주하지 않는다.
- 애니메이션 프레임 수, FPS, loop와 `frameWidth × frameHeight` 검증을 유지한다.

### 8. 오브젝트 배치와 정렬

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

### 9. 오브젝트 가림과 투명화

기존 `objectCoversPlayer()`가 직교 화면 사각형과 직교 sort Y를 사용한다면 대각선 방식으로 교체한다.

가림 조건:

1. 플레이어와 오브젝트가 같은 맵에 있다.
2. 플레이어의 논리 셀이 오브젝트의 occlusion footprint/mask에 포함된다.
3. 오브젝트의 투영된 sort foot이 플레이어 발보다 앞에 있다.
4. 필요하면 실제 스프라이트 화면 bounds가 플레이어 스프라이트 bounds와 겹친다.

첫 단계에서는 논리 mask + 투영 depth 조합을 진실의 원천으로 사용한다. 기존 alpha 보간, fade speed와 상태 초기화 방식은 유지한다.

### 10. 마우스 역투영과 클릭 이동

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

### 11. 경사와 높이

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

### 12. 필드 화면 크기와 UI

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

### 13. 코드 구조 권장안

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

### 14. 단계별 구현 순서

#### 단계 A — 기준선과 백업

- 현재 Debug x64 빌드
- 필드 이동, 클릭 이동, NPC, 대화, 전투 진입 smoke test
- 직교 필드 리소스 백업

#### 단계 B — 공용 투영

- `IsometricProjection` 구현
- project/unproject/diamond 포함 테스트
- `BattleProjection`이 동일 수학을 사용하도록 연결
- 전투 회귀 테스트

#### 단계 C — 타일과 카메라

- 필드 카메라를 투영 픽셀 중심으로 전환
- 다이아몬드 타일 렌더링
- world bounds, culling과 인접 맵 배치
- UI view 분리

#### 단계 D — 캐릭터와 오브젝트

- 보간 좌표를 투영해 캐릭터 배치
- 두 원본+반전 방향 매핑
- 오브젝트 anchor와 sort foot
- 통합 draw queue와 안정적 정렬
- 가림 alpha 처리

#### 단계 E — 입력

- window/design/world 좌표 변환 통합
- 정확한 `pixelToCell()`
- 다이아몬드 hover
- 클릭 이동, NPC/적 클릭 회귀 확인

#### 단계 F — 경사와 마무리

- 기존 경사 렌더링 변환
- 누락 리소스 진단 개선
- 성능과 화면 가장자리 점검
- 전체 빌드와 smoke test

각 단계가 빌드 가능한 상태여야 한다. 모든 변경을 한 번에 작성한 뒤 마지막에 처음 빌드하는 방식은 피한다.

### 15. 필수 테스트

#### 투영 단위 테스트

- `(0,0)`, 양수·음수 좌표와 소수 좌표 project 결과
- `unproject(project(x,y))` 왕복 오차
- 네 꼭짓점과 경계 안팎의 diamond 포함 검사
- 전투 adapter와 공용 투영 결과 일치

#### 화면 좌표 테스트

- viewport 중앙과 letterbox 포함 window-to-design 변환
- 카메라 이동 전후 같은 셀 선택
- 다이아몬드 경계에서 인접 셀 선택
- 맵 경계와 인접 맵 셀 선택

#### 렌더 정렬 테스트

- 같은 대각선 줄의 두 캐릭터
- 큰 나무 앞/뒤로 이동하는 플레이어
- 다중 셀 오브젝트와 NPC
- 같은 sort Y의 안정적 순서
- 화면 위쪽으로 돌출된 스프라이트 culling

#### 기능 회귀 테스트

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

### 16. 완료 조건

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

### 17. 작업 결과 보고 형식

구현 후 다음을 보고한다.

1. 추가·수정한 파일 목록
2. 공용 투영과 필드 카메라의 최종 구조
3. 캐릭터 방향 매핑 표
4. 오브젝트 anchor/sort 규약과 JSON 변경점
5. 기존 맵·리소스 호환 정책
6. 실행한 테스트와 결과
7. 아직 대각선 리소스가 없어 fallback을 사용하는 항목
8. 다음 리소스 제작 단계에서 필요한 이미지 목록과 정확한 규격

### 구현 시 주의할 실패 사례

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

<a id="tile-seam"></a>
## 아이소메트릭 타일 이음매

타일 실루엣 보정은 [resources.md](resources.md#tile-seam-art)에 있다.

### 역할

당신은 C++20, SFML 3, 아이소메트릭 2D 타일 렌더링에 숙련된 게임 클라이언트 개발자다.

필드가 이미 대각선 쿼터뷰(`64×32` 다이아몬드 타일)로 전환된 상태에서, **인접 타일 사이에 어두운 선(이음매)이 보이는 문제**를 원인에 맞게 수정하라.

이 문서는 설계 제안서가 아니라 실제 수정·검증 지시서다. 저장소의 현재 코드를 먼저 확인하고, 기존 사용자 변경분을 보존하면서 수정·빌드·검증까지 완료하라.

### 증상

- 필드 바닥 타일(잔디·길 등) 경계에 얇은 어두운 선이 격자처럼 보인다.
- 선은 논리 맵 격자·다이아몬드 타일 경계와 일치한다.
- 오브젝트·캐릭터보다 바닥 타일 이음매가 두드러진다.
- 배경 clear 색이 어두워 틈이 “검은 선”처럼 보인다.

### 현재 프로젝트 기준

반드시 실제 저장소를 다시 조사한 뒤 세부 이름을 맞춘다. 확인된 관련 지점은 다음과 같다.

- 필드 타일 그리기: `src/field/FieldController.cpp`의 `drawDiamondTile()`, `drawWorld()`
- 투영: `src/render/IsometricProjection.*` (`tileWidth=64`, `tileHeight=32`)
- 화면 변환·줌: `src/field/FieldView.*` (`cameraZoom`)
- 창 clear 색: `src/Game.cpp` → `maps_.config().background` (`map_info.json`의 `backgroundColor`)
- 활성 타일 카탈로그: `resources/maps/map_info.json`
- 활성 타일 이미지: `resources/maps/images/` (`64×32` 투명 PNG)
- 텍스처: `TilePictures::get`에서 `setSmooth(false)`

현재 타일 배치는 대략 다음이다.

```cpp
const IsoPoint center = view_.projection().project(mapX, mapY, 0.f);
const sf::Vector2f screen = view_.designFromWorld(center, camera);
drawDiamondTile(out, id, { std::round(screen.x), std::round(screen.y) });
```

스프라이트는 원점을 `(tileWidth/2, tileHeight/2)`에 두고, 인접 셀 중심 간격은 투영상 `(±32, ±16)`이다. **의도적 overlap은 없다.**

### 원인 분석 (검증된 내용)

#### 주원인 — 타일 리소스 실루엣 부족

직교 타일을 다이아몬드로 변환한 PNG가 수학적 다이아몬드 테두리를 꽉 채우지 않는다.

`resources/maps/images/grass.png` 등에서 확인된 패턴:

- 위쪽 꼭짓점 `(32, 0)` 픽셀이 완전 투명
- 왼쪽 꼭짓점 `(0, 16)` 픽셀이 완전 투명
- 불투명 영역이 테두리보다 **약 1px 안쪽**에서 시작

인접 타일을 정확히 edge-to-edge로 붙이면 투명 가장자리가 만나고, 그 틈으로 `window.clear` 배경색이 비친다.

#### 부차 요인

1. **overlap 없음** — 1px만 겹쳐도 가려질 틈이 그대로 노출된다.
2. **letterbox 스케일** — 창 크기가 design 해상도(`viewColumns*tileSize` 등)와 다르면 비정수 스케일로 이음매가 더 도드라질 수 있다.
3. **독립 `round()`** — `cameraZoom == 1`이고 타일 간격이 정수일 때는 보통 주원인이 아니다. 줌이 1이 아니거나 스케일이 비정수일 때는 기여할 수 있다.

#### 별도 확정 문제 — `cameraZoom`이 위치에만 적용됨

현재 `FieldViewTransform::designFromWorld()`는 월드 위치 차이에 `cameraZoom`을 곱하지만, `drawDiamondTile()`이 그리는 타일 스프라이트 크기는 계속 `64×32`다.

```cpp
design = playCenter + (world - cameraCenter) * cameraZoom;
```

따라서 현재 구조에서:

- `cameraZoom == 2`: 인접 타일 중심 간격만 2배가 되고 타일은 `64×32`라 큰 틈이 생긴다.
- `cameraZoom == 0.5`: 중심 간격만 절반이 되어 타일이 과도하게 겹친다.
- 타일만 확대하면 캐릭터, 오브젝트와 hover가 서로 다른 좌표계처럼 보인다.

이 문제는 기본 줌의 1px 알파 이음매와 구분해서 수정한다. 줌을 지원한다면 타일만이 아니라 **월드에 속한 모든 요소의 위치와 크기**에 같은 변환을 적용해야 한다.

#### 주원인이 아닌 것

- 논리 `Cell` 격자·충돌·경로 탐색 버그
- `field_idle` / `*_iso` 경로 문제
- 오브젝트 `sortAnchor` 문제
- 텍스처 스무딩(`setSmooth(false)`가 이미 적용됨)

### 최종 목표

- 필드 바닥 타일 사이에 배경색이 비치는 어두운 이음매가 사라지거나 육안으로 무시할 수준이 된다.
- 투영·마우스 hit·카메라·논리 좌표 규칙은 깨지지 않는다.
- 타일 규격 `64×32`와 `map_info.json` 호환을 유지한다.
- 전투 타일 렌더링에 불필요한 회귀를 만들지 않는다.

### 범위

#### 포함

1. 원인 재확인(샘플 타일 알파 경계, 배치 코드, clear 색)
2. 리소스 보정 및/또는 렌더 보정으로 이음매 제거
3. 위치와 크기가 함께 변하는 일관된 월드 줌 구현 또는 기존 미완성 줌의 명시적 비활성화
4. 줌·리사이즈 조합에서의 회귀 확인
5. Debug|x64 빌드와 필드 smoke 확인

#### 제외

- 논리 맵 재배치
- 타일 ID/`canEnter` 변경
- 신규 아트 스타일 전면 재제작(필요 시 실루엣·bleed만 보정)
- 카메라 회전, 8방향 이동, 고급 절벽 높이 렌더러 재설계

### 절대 원칙

1. 논리 좌표와 화면 좌표를 섞지 않는다. 이음매 수정 때문에 `canStep`/`pixelToCell` 규칙을 바꾸지 않는다.
2. 정사각 타일을 런타임에 찌그러뜨려 메꾸지 않는다.
3. 기존 사용자 변경분과 활성 경로(`map_info.json`, `images/`)를 보존한다. 덮어쓰기 전에는 백업한다.
4. 하드코딩된 매직 넘버를 여러 곳에 복제하지 않는다. overlap/bleed 값은 한곳의 메트릭·상수로 관리한다.
5. “선이 안 보이면 성공”만으로 끝내지 말고, hover/클릭 셀과 타일 중심이 계속 일치하는지 확인한다.
6. 줌을 타일에만 적용하지 않는다. 캐릭터, 오브젝트, hover, 경사와 기타 월드 요소가 같은 변환을 사용해야 한다.
7. UI와 대화창은 월드 줌의 영향을 받지 않게 별도 view 또는 UI 변환으로 유지한다.

### 수정 전략

우선순위는 **원인에 가까운 쪽**부터다. 필요하면 병행한다.

#### 전략 B — 렌더 overlap (권장 보조)

- 리소스 보정만으로 기본 줌에서 해결되지 않을 때 타일 스프라이트에 화면 기준 `0.5~1px` 정도의 최소 overlap을 적용한다.
- overlap 크기는 `IsometricMetrics` 또는 필드 렌더 설정 한 곳에서 관리하고, 줌에 따라 과도하게 커지지 않게 화면 픽셀 기준인지 월드 픽셀 기준인지 명시한다.
- overlap은 시각 전용이다. `IsometricProjection`의 project/unproject/containsDiamond 수학은 바꾸지 않거나, 바꾸더라도 hit-test와 시각 overlap을 분리한다.
- `cameraZoom`과 letterbox 스케일에서도 과도한 번짐이 없어야 한다.

#### 전략 C — 월드 줌 변환 통일

다음 두 방법 중 하나를 선택하되 첫 번째를 권장한다.

##### C1. 월드 전용 `sf::View` 사용 — 권장

- 타일·캐릭터·오브젝트·hover를 투영된 월드 좌표로 그린다.
- 월드 전용 `sf::View`의 center와 size로 카메라 이동과 zoom을 처리한다.
- 위치와 스프라이트 크기가 SFML의 동일 view 변환으로 함께 확대·축소되게 한다.
- 대화창·UI·로딩 화면은 별도 design/UI view에서 그린다.
- 마우스 입력은 window pixel을 동일한 월드 view로 변환한 후 `unproject()`한다.

##### C2. 현재 design 좌표 변환 유지

- `designFromWorld()`가 위치에 적용하는 배율과 동일한 `cameraZoom`을 모든 월드 drawable의 크기에도 적용한다.
- 타일 스프라이트 scale, 캐릭터 scale과 mirror, 오브젝트 scale, hover diamond 크기, 절벽·경사와 월드 효과를 빠짐없이 포함한다.
- 이 방식을 선택하면 공용 helper를 만들어 draw 함수마다 zoom 계산을 복제하지 않는다.

줌 기능을 이번 수정에서 완성하지 않는다면 `cameraZoom`을 임시로 `1`만 허용하고, `0.5/2` 검증을 성공한 것처럼 보고하지 않는다.

#### 전략 D — 배치 스냅 점검

- `cameraZoom == 1`이고 창==design일 때 정수 스냅이 이음매의 주원인인지 재현으로 확인한다.
- 주원인이 아니면 불필요한 스냅 제거/변경으로 범위를 넓히지 않는다.
- 줌≠1에서만 악화되면, 월드 좌표를 round하기 전에 상대 간격을 보존하는 쪽을 검토한다.
- 각 타일 중심을 개별 `round()`해서 누적 간격이 흔들리는 경우, 월드 view 또는 공통 카메라 변환 이후 일관된 픽셀 스냅 정책을 사용한다.

#### 하지 말 것

- 배경색을 잔디색에 가깝게 바꿔 선을 “숨기는” 임시방편만으로 완료 처리
- 타일 전체를 불투명 사각으로 바꿔 다이아몬드 실루엣을 포기
- 필드만 다른 투영 공식으로 분리
- 타일 스프라이트에만 `cameraZoom`을 적용하고 캐릭터·오브젝트·hover는 그대로 두기
- 네 꼭짓점에 불투명 픽셀 하나씩만 추가해 돌출된 가시를 만들기

### 구현 순서

1. **재현·측정**
   - 대표 타일 PNG 네 변의 alpha와 인접 타일 합성 결과 확인
   - `drawDiamondTile` 배치·origin·smooth 설정 확인
   - clear 색과 실제 선 색 비교
   - zoom 1 / 0.5 / 2에서 타일 중심 간격과 실제 그려지는 타일 크기 측정
2. **백업**
   - 수정 대상 타일 이미지를 날짜 포함 백업 폴더에 복사
3. **수정**
   - 기본 줌의 리소스 이음매에 전략 A 적용. 부족하면 B를 최소 변경으로 추가
   - 전략 C로 월드 위치와 크기의 줌 변환 통일
4. **검증**
   - 필드 기동 후 잔디·길 경계 육안 확인
   - hover/클릭 셀 일치
   - `cameraZoom` 1 / 0.5 / 2에서 타일·캐릭터·오브젝트·hover의 상대 크기와 정렬 확인
   - 창 리사이즈 후 letterbox 상태 확인
   - Debug|x64 빌드

### 완료 조건

- 일반 시야(`cameraZoom=1`, 기본 창 크기)에서 바닥 타일 이음매가 사라지거나 육안으로 식별하기 어려운 수준이다.
- `cameraZoom` 0.5 / 1 / 2에서 타일 중심 간격과 타일 크기가 같은 배율로 변한다.
- 줌 변경 후에도 캐릭터 발, 오브젝트 anchor와 hover가 해당 타일에 고정된다.
- UI와 대화창 크기는 월드 줌에 영향받지 않는다.
- 타일 hit-test와 클릭 이동이 보이는 다이아몬드와 맞다.
- 활성 타일이 계속 `map_info.json` + `images/`를 사용한다.
- 전투 화면과 필드 논리 이동에 회귀가 없다.
- 수정한 리소스/코드와 백업 위치가 보고에 남는다.

### 작업 결과 보고 형식

1. 확정한 원인(리소스 / 렌더 / 스케일 중 무엇)
2. 적용한 전략(A/B/C)과 변경 파일 목록
3. 백업 경로
4. overlap·bleed 수치와 적용 위치
5. 실행한 검증과 결과
6. 남긴 한계(예: 일부 특수 타일만 실루엣 미흡)

### 구현 시 주의할 실패 사례

- 투영 간격을 바꿔 마우스 선택이 한 칸씩 어긋남
- overlap을 너무 크게 줘 타일이 두껍게 겹쳐 보임
- smooth를 켜서 확대 시 이웃 픽셀이 번짐
- 위치에만 zoom을 적용해 확대 시 타일 사이가 벌어짐
- 타일에만 zoom을 적용해 캐릭터·오브젝트가 떠 보임
- 백업 없이 타일 PNG를 일괄 덮어씀
- 배경색 조정만으로 완료 처리
- 필드와 전투 타일 경로를 다시 `*_iso`로 분리

정확한 원인(실루엣 부족)을 유지한 채 최소 수정으로 이음매를 제거하고, 입력·투영 회귀가 없는지 확인하라.

<a id="battle-system"></a>
## 턴제 전투 시스템

스테이지 JSON 예시는 [resources.md](resources.md#battle-stage)에 있다.

### 1. 목표와 전투 감각

이 전투 시스템은 《파랜드 택틱스》 계열의 직관적인 타일 SRPG를 목표로 한다.

- 전장은 기존 2D 정사각 타일 맵을 사용한다.
- 한 라운드 안에서 아군 페이즈와 적군 페이즈가 번갈아 진행된다.
- 유닛은 자기 페이즈에 `이동 1회 + 행동 1회`를 수행한다. 행동 후에는 이동할 수 없다.
- 이동을 취소하면 유닛의 위치와 이동권을 되돌릴 수 있다. 공격·스킬·아이템을 확정하면 되돌릴 수 없다.
- 지형은 이동 가능 여부와 이동 비용을 제공한다. 고저차 전투 보정은 2차 구현으로 확장한다.
- 명중률 난수보다 위치 선정, 사거리, 진형의 판단을 강조한다.

초기 버전의 핵심 루프는 다음과 같다.

`전투 시작 → 아군 페이즈 → 유닛 선택 → 이동 → 행동 → 대기 → 적군 페이즈 → 승패 판정 → 전투 종료`

### 2. 현재 프로젝트와의 결합 원칙

현재 구조의 책임을 유지한다.

| 기존 구성 | 전투에서의 역할 |
|---|---|
| `MapManger` | 타일, 맵 경계, 지형 진입 가능 여부 제공 |
| `ObjectManager` | 오브젝트 점유/충돌 정보 제공 |
| `CharacterManager` | 외형, 애니메이션, 필드 캐릭터 인스턴스 관리 |
| `CharacterService` | 비전투 필드 이동과 NPC 이동 전담 |
| `Game` | 창, 입력, 최상위 모드 전환 및 그리기 |

전투 규칙을 `Game`, `CharacterService`, `CharacterManager::Actor`에 직접 넣지 않는다. 전투 중의 HP, 진영, 행동 완료 여부, 버프는 필드 캐릭터와 수명이 다르므로 `BattleUnit`이 별도로 소유한다.

최상위 모드:

```cpp
enum class GameMode { Field, Dialogue, Battle, Result };
```

**확정된 모드 분기 방식**

1. **1단계:** 기존 `dialogueOpen_`처럼 `Game::play()` / `drawGame()` 안에서 `GameMode`만 분기한다. `BattleController` 클래스는 아직 추출하지 않는다. 전투 규칙 자체는 그래도 `src/battle/`의 `BattleSession` 등에 둔다.
2. **1단계 완료 직후(필수 후속 작업):** `FieldController`와 `BattleController`를 추출하고, `Game`은 모드에 따라 입력·업데이트·그리기만 위임한다. 대화도 같은 시점에 `Dialogue` 모드로 정리하는 것을 권장한다.

이렇게 해야 `Game.cpp`가 전투 입력 상태 머신까지 흡수해 비대해지는 것을 막는다.

### 3. 전투 모듈 구조

```text
src/battle/
  BattleTypes.hpp          좌표, 진영, 상태, 명령 등 값 타입
  BattleDefinition.hpp     스테이지/유닛/직업/스킬 정의
  BattleLoader.*           JSON 로드 및 엄격한 검증
  BattleBoard.*            전장 셀, 점유, 이동/사거리 질의
  BattleUnit.*             전투 중 변경되는 유닛 상태
  BattleSession.*          턴, 명령 실행, 승패를 소유하는 규칙 핵심
  BattlePathfinder.*       이동 가능 영역과 최단 경로
  BattleTargeting.*        공격 범위와 유효 대상 계산
  BattleResolver.*         피해, 회복, 상태 효과 계산
  BattleAI.*               적 유닛 의사 결정
  BattleController.*       입력 상태 머신과 연출 순서
  BattleRenderer.*         커서, 범위, UI, 전투 유닛 렌더링
```

중요한 의존 방향:

```text
Controller/AI → Session → Board/Pathfinder/Targeting/Resolver
Renderer      → Session의 읽기 전용 스냅샷
Session       → SFML에 의존하지 않음
```

규칙 계층에서 SFML, 키보드 입력, 텍스처를 배제한다. 그래야 명령 단위 테스트, 전투 재현, 향후 저장/불러오기가 가능하다.

### 4. 핵심 데이터 모델

#### BattleUnit

```cpp
using BattleUnitId = std::uint32_t;

enum class Team { Player, Enemy }; // Guest(아군 NPC)는 현재 범위 밖. 필요해지면 그때 추가한다.
enum class UnitTurnState { Ready, Moved, Acted, Defeated };

struct BattleStats {
    int maxHp, maxMp;
    int attack, defense, magic, resistance;
    int speed, move, jump;
};

struct BattleUnit {
    BattleUnitId id;
    std::string actorDefinitionId; // 기존 캐릭터 외형 참조
    std::string combatDefinitionId;
    Team team;
    Cell cell;
    std::string direction;
    BattleStats base;
    int hp, mp;
    UnitTurnState turnState;
    std::vector<StatusEffect> effects;
};
```

`BattleUnitId`는 전투 내에서만 유효한 숫자 ID다. JSON과 세이브에서는 안정적인 `instanceId` 문자열도 함께 유지한다. 컨테이너 인덱스를 ID로 쓰지 않는다.

#### BattleBoard

셀마다 다음 정보를 빠르게 조회할 수 있어야 한다.

```cpp
struct BattleCell {
    bool enterable;
    int moveCost;       // 기본 1, 숲/늪 등은 증가
    int elevation;      // 초기에는 0, 고저차 확장용
    int avoidBonus;     // 초기에는 0
    std::optional<BattleUnitId> occupant;
};
```

- `MapManger::walkable()`과 오브젝트 충돌을 이용해 전투 시작 시 셀 캐시를 만든다.
- 점유 정보는 `BattleBoard` 한 곳만 진실의 원천으로 둔다.
- 쓰러진 유닛은 즉시 점유를 해제한다.
- 아군/적군 모두 다른 유닛이 있는 셀에서 정지할 수 없다.
- 1차 버전에서는 다른 유닛을 통과할 수 없다. 이후 직업 특성으로 확장한다.

### 5. 턴 규칙

초기 버전은 속도 기반 개별 턴보다 이해하기 쉬운 진영 페이즈제를 사용한다.

```cpp
enum class BattlePhase {
    Starting,
    PlayerPhase,
    EnemyPhase,
    Victory,
    Defeat,
    Finished
};
```

1. 페이즈 시작 시 해당 진영의 생존 유닛을 `Ready`로 바꾼다.
2. `Ready` 또는 `Moved`인 유닛만 선택할 수 있다.
3. 이동 확정 시 `Ready → Moved`가 된다.
4. 공격/스킬/아이템/대기를 확정하면 `Acted`가 된다.
5. 해당 진영의 모든 생존 유닛이 `Acted`이면 다음 페이즈로 넘어간다.
6. 명령 하나가 끝날 때마다 승리/패배 조건을 검사한다.

행동 순서는 `이동 후 공격`, `제자리 공격`, `이동 후 대기`를 허용한다. 공격 후 이동은 허용하지 않는다. 이 제한은 UI와 AI를 단순하게 만들고, 위치 결정의 의미를 분명하게 한다.

### 6. 입력 상태 머신

`BattlePhase`와 UI 선택 상태를 분리한다.

```cpp
enum class BattleInputState {
    FreeCursor,
    UnitSelected,
    ChoosingMove,
    UnitCommand,
    ChoosingTarget,
    ConfirmingAction,
    Animating,
    EnemyThinking,
    BattleEnded
};
```

대표 흐름:

```text
FreeCursor
  └─ 아군 선택 → UnitSelected
       ├─ 이동 → ChoosingMove → UnitCommand
       ├─ 공격/스킬 → ChoosingTarget → ConfirmingAction → Animating
       └─ 취소 → FreeCursor
```

이동 선택 전의 위치와 방향을 `PendingTurn`에 보관한다. 이동 뒤 취소하면 이 스냅샷으로 복구한다. 행동 확정 후에는 스냅샷을 폐기한다.

```cpp
struct PendingTurn {
    BattleUnitId unit;
    Cell origin;
    std::string originalDirection;
    std::vector<Cell> selectedPath;
};
```

### 7. 이동과 경로 탐색

이동 가능 영역은 가중치가 동일한 초기 버전에서는 BFS, 지형별 비용을 넣는 순간부터 Dijkstra를 사용한다. 처음부터 Dijkstra로 구현하면 규칙 확장이 쉽다.

- 4방향 이동만 허용한다.
- 누적 이동 비용이 유닛의 `move` 이하인 셀을 표시한다.
- 진입 불가 타일, 충돌 오브젝트, 다른 유닛 점유 셀은 차단한다.
- 도착 셀을 선택하면 Dijkstra의 `cameFrom`으로 최단 경로를 복원한다.
- 경로가 확정되면 논리 위치를 먼저 변경하고, 렌더러가 경로를 따라 보간한다.
- 연출 중에는 새 명령을 받지 않는다.

현재 맵 경사 데이터는 이동 가능 타일의 메타데이터이며 실제 높이값을 제공하지 않는다. 따라서 1차 버전은 기존 `canStep` 규칙을 그대로 사용하고, 고저차를 도입할 때 전투용 `elevation` 그리드를 별도 데이터로 추가한다.

### 8. 공격, 반격, 방향

#### 기본 공격

- 근접 무기: 맨해튼 거리 1.
- 원거리 무기: `minRange <= 거리 <= maxRange`.
- 초기 버전은 장애물에 의한 시야 차단을 사용하지 않는다.
- 아군 오사는 허용하지 않는다.
- 대상이 쓰러지면 해당 명령의 후속 효과를 처리한 뒤 승패를 검사한다.

#### 피해 공식

초기 공식은 디버깅 가능한 결정론적 수식을 권장한다.

```text
물리 피해 = max(1, 공격자.attack + 스킬.power - 방어자.defense)
마법 피해 = max(1, 공격자.magic  + 스킬.power - 방어자.resistance)
```

난수 편차, 치명타, 속성 상성은 전투 골격이 안정된 뒤 추가한다. 모든 계산 결과는 `ActionPreview`로 먼저 산출하여 UI에 예상 피해와 명중률을 표시한다.

#### 반격

- 공격을 받은 생존 유닛이 공격자를 자기 기본 공격 사거리 안에 둘 때 1회 반격한다.
- 반격으로 다시 반격하지 않는다.
- 행동 완료 여부와 무관하게 반격할 수 있다.
- 상태 이상으로 행동 불능이면 반격하지 못한다.

#### 방향 보정

1차 버전은 방향을 표시와 애니메이션에만 사용한다. 2차 버전부터 측면/후면 피해 보정을 추가한다. 논리 규칙이 완성되기 전에 방향 보정을 넣으면 AI와 미리보기 검증 비용이 크게 증가한다.

### 9. 스킬과 효과 모델

공격, 회복, 버프를 서로 다른 코드 경로로 만들지 않고 효과 목록으로 통합한다.

```cpp
struct SkillDefinition {
    std::string id;
    std::string name;
    int mpCost;
    RangeShape range;
    AreaShape area;
    TargetFilter target;
    std::vector<EffectDefinition> effects;
};
```

지원할 최초 효과:

- `PhysicalDamage`
- `MagicDamage`
- `Heal`
- `ApplyStatus`
- `RemoveStatus`

범위는 `Single`, `Diamond`, `Cross`부터 시작한다. 스킬 데이터는 규칙만 포함하며 이미지·사운드·애니메이션 키는 연출 섹션에 별도로 둔다.

### 10. 명령과 실행 결과

UI와 AI는 같은 명령 API를 사용한다.

```cpp
using BattleCommand = std::variant<
    MoveCommand,
    AttackCommand,
    SkillCommand,
    ItemCommand,
    WaitCommand
>;

CommandResult BattleSession::execute(const BattleCommand& command);
```

`execute()`는 명령을 다시 검증한다. UI에서 표시된 타일이었다는 이유로 신뢰하지 않는다. 결과에는 HP 변화, 상태 변화, 이동 경로, 사망, 승패 이벤트를 순서대로 담는다.

```cpp
struct BattleEvent {
    BattleEventType type;
    BattleUnitId source;
    std::optional<BattleUnitId> target;
    int value;
    Cell cell;
};
```

렌더러는 이벤트 큐를 소비해 이동, 타격, 숫자 팝업을 재생한다. 규칙 상태는 이벤트 생성 시 이미 확정되어 있으므로 애니메이션 프레임에 따라 결과가 달라지지 않는다.

### 11. 적 AI

초기 AI는 후보 행동을 전부 평가하는 점수 방식으로 한다.

1. 이동 가능 셀을 계산한다.
2. 각 셀에서 가능한 공격 대상을 열거한다.
3. 각 `이동 + 행동` 후보의 점수를 계산한다.
4. 최고 점수 후보를 실행한다.
5. 공격 후보가 없으면 가장 가까운 적에게 접근하고 대기한다.

예시 점수:

```text
처치 가능             +1000
예상 피해              +피해 × 10
받을 반격 피해         -피해 × 6
목표와의 남은 거리      -거리 × 3
위험 타일               -20
```

동점이면 `unitId`, `y`, `x` 순으로 결정하여 실행을 재현 가능하게 한다. 이후 AI 성격 데이터를 `aggressive`, `defensive`, `support`로 확장할 수 있다.

### 13. 전투 진입, 승리·패배, 필드 복귀

#### 13.1 전투 진입 트리거 (확정)

필드에서 **플레이어가 몬스터(적 필드 인스턴스)와 접촉**하면 전투를 시작한다.

- 접촉 판정은 필드 이동/점유 규칙과 같은 셀(또는 인접 접촉 규칙)을 사용한다. 구체 판정은 필드 구현 때 `CharacterService`의 점유 검사와 맞춘다.
- 접촉한 적과, 필요하면 주변 연계 적을 전투 배치로 넘긴다. 1단계는 접촉한 적 1마리 + 테스트용 고정 배치로도 충분하다.
- 대화 이벤트나 맵 스크립트로 전투를 여는 경로는 후순위다. 진입점은 접촉 하나부터 만든다.

#### 13.2 승리·패배

초기 조건:

- 승리: 특정 진영 전멸, 특정 유닛 격파.
- 패배: 주인공 격파, 아군 전멸.

향후 조건:

- 지정 위치 도달/방어.
- 제한 라운드 생존.
- 특정 대상 보호.

#### 13.3 필드 HP 영속 (확정)

필드 캐릭터 HP와 전투 HP는 **영속한다.**

- 필드 쪽에도 `hp` / `maxHp`(필요 시 `mp`)를 둔다. 세이브에 포함한다.
- **전투 시작:** 필드 HP → `BattleUnit.hp`로 복사한다. `maxHp`는 전투 정의와 필드를 일치시키거나, 불일치 시 로더/시작 검증에서 거부한다.
- **전투 중:** `BattleUnit.hp`만 변경한다. 필드 인스턴스 HP는 건드리지 않는다.
- **승리 복귀:** `BattleUnit.hp` → 필드 HP로 다시 쓴다. 전투에서 쓰러진 아군 처리(0 HP 유지, 필드에서 행동 불능 등)는 2단계에서 명시한다. 1단계는 테스트 맵 승패만 보면 되므로 복사 규칙만 고정한다.
- **패배:** 필드 HP를 전투 중 값으로 덮지 않는다. `BattleReturnContext`의 전투 시작 스냅샷을 기준으로 재시작/로드 화면으로 보낸다.

여관·아이템 등 필드 회복 수단은 2단계(필드 복귀)에서 추가한다.

#### 13.4 필드 상태 스냅샷

전투 시작 시 필드 상태를 `BattleReturnContext`에 보관한다. 승리 시 경험치·보상·이벤트 플래그와 영속 HP를 적용하고 필드로 복귀한다. 패배 시 즉시 필드 상태를 오염시키지 말고 재시작/로드 화면으로 보낸다.

### 14. 저장과 재현

전투 중 저장을 지원한다면 정의 데이터가 아닌 변경 상태만 저장한다.

- 스테이지 ID와 데이터 버전.
- 현재 라운드와 페이즈.
- 모든 유닛의 위치, HP/MP, 상태 효과, 행동 상태.
- 소모 아이템과 발동한 이벤트 플래그.
- 난수 생성기 상태 또는 전투 시드.

모든 명령을 로그로 남길 수 있게 하면 동일 시드로 전투 재현과 버그 리플레이가 가능하다.

### 15. 렌더링과 UI

기존 타일과 캐릭터 그리기를 재사용하되 전투 오버레이를 별도 패스로 그린다.

1. 맵 타일.
2. 이동 가능 영역(파랑), 공격 가능 영역(빨강), 효과 범위(주황).
3. 오브젝트와 유닛 Y 정렬.
4. 커서와 선택 유닛 표시.
5. 하단 유닛 정보, 명령 메뉴, 행동 미리보기.

범위 색은 반투명 단색만 쓰지 말고 테두리/패턴을 함께 사용해 겹침과 색각 이상에서도 구분되게 한다. `BattleRenderer`는 `BattleSession`을 변경하지 않는다.

### 16. 테스트 전략

창을 열지 않는 규칙 단위 테스트를 우선한다.

- 이동 비용과 장애물로 이동 가능 영역이 정확한지.
- 최단 경로가 이동력 안에 있고 차단 셀을 통과하지 않는지.
- 공격 최소/최대 사거리와 광역 범위가 정확한지.
- 이동 취소가 위치와 행동 상태를 완전히 복구하는지.
- 피해가 최소 1이며 사망 시 점유가 해제되는지.
- 반격 조건과 반격 연쇄 금지가 지켜지는지.
- 마지막 적 처치 직후 승리 상태가 되는지.
- AI가 동일 상태에서 항상 같은 명령을 고르는지.
- 잘못된 전투 JSON이 구체적인 경로와 이유로 거부되는지.

규칙 테스트용으로 5×5 ASCII 전장을 만드는 `BattleFixture`를 두면 리소스 파일 없이 대부분을 검증할 수 있다.

### 17. 구현 단계

#### 1단계: 플레이 가능한 최소 전투

- `BattleUnit`, `BattleBoard`, `BattleSession`.
- 진영 페이즈와 행동 완료. `Team`은 `Player` / `Enemy`만.
- Dijkstra 이동 영역/경로.
- 단일 대상 기본 공격, 피해, 사망, 승패.
- 커서, 이동/공격 범위, 대기.
- 가장 가까운 적을 공격하는 기본 AI.
- `Game::play()` 안 `GameMode` 분기(컨트롤러 추출 전).

완료 기준: 작은 테스트 맵에서 아군과 적군이 교대로 이동·공격하고 전멸 시 전투가 끝난다.

#### 1단계 직후: 컨트롤러 분리 (확정, 필수)

- `FieldController` / `BattleController` 추출.
- `Game`은 모드 전환과 위임만 담당.
- 이 작업을 2단계 콘텐츠 작업보다 먼저 끝낸다.

#### 2단계: 콘텐츠화 · 필드 연동

- 전투/유닛/스킬 JSON 로더.
- MP, 스킬, 회복, 상태 효과.
- 반격과 행동 미리보기.
- 필드 몬스터 접촉 → 전투 시작.
- 필드 HP 영속(시작 시 복사, 승리 시 반영, 패배 시 미오염).
- 경험치와 보상, 필드 복귀.

#### 3단계: 전술 깊이

- 고저차와 점프.
- 지형 이동 비용/회피 보정.
- 측면/후면, 시야 차단.
- AI 성격과 목표 기반 행동.
- 전투 중 저장과 명령 리플레이.
- (선택) Guest 진영(아군 NPC).

### 18. 확정된 기본값

아래는 구현 전제다. 번복하면 세이브·진입·모드 구조가 함께 바뀐다.

**규칙**

- 진영 페이즈제.
- 이동 후 행동, 행동 후 이동 금지.
- 4방향 이동과 맨해튼 거리.
- 결정론적 피해, 명중률 100%.
- 사거리 안이면 1회 반격.
- 유닛 통과 금지.
- 기존 경사 이동 규칙 사용, 고저차 보정은 보류.
- 전투 중에는 필드 상태를 직접 수정하지 않는다. 승리 확정 시에만 반영한다.

**연동 · 범위 (2026-12-08 확정)**

- **필드 HP 영속:** 한다. 필드 ↔ `BattleUnit` 복사. 패배 시 필드 미오염.
- **전투 진입:** 필드에서 몬스터와 접촉하면 시작.
- **Guest 진영:** 고려하지 않는다. `Team`은 `Player` / `Enemy`만.
- **Game 모드:** 1단계는 `Game::play()` 분기. 1단계 완료 직후 `FieldController` / `BattleController` 분리를 필수 후속으로 고정한다.

이 범위가 전투의 재미를 확인할 수 있는 가장 작은 수직 조각이다. 먼저 1단계 골격을 완성한 뒤 컨트롤러를 분리하고, 그다음 접촉 진입과 HP 영속을 포함한 필드 연동을 얹는다.

<a id="battle-map-pool-behavior"></a>
## 전투 맵 풀 선택과 연동

풀 배치와 `map_pool.json`, `map.json`은 [resources.md](resources.md#battle-map-pool)에 있다.

### 목표

필드 맵과 **분리된** 전투 전용 맵을 여러 장 미리 준비하고, 전투 시작 시 풀에서 **하나를 선택**해 `BattleBoard`와 렌더링에 사용한다.  
접촉 전투(`makeEncounter`)의 빈 8×8 보드를 이 구조로 교체할 수 있게 한다.

필드 `MapManger` 월드 맵을 전투에 직접 쓰지 않는다. 타일 리소스·제작 감각만 필드와 비슷하게 맞춘다.

### 현재 상태 (전제)

- 전투 규칙: `src/battle/BattleSession`, `BattleBoard`, `BattleController`, `BattleRenderer`
- 필드 접촉 → `BattleController::startEncounter` → `BattleSession::makeEncounter` (현재 고정 8×8 빈 보드)
- 필드 맵: `resources/maps/`, `MapManger`
- 설계 문서: [턴제 전투 시스템](#battle-system) (스테이지 JSON은 스토리 전투용; 본 프롬프트는 **랜덤 인카운터용 맵 풀**)

### 설계 원칙

1. **필드 맵 ≠ 전투 맵.** 전투 맵은 별도 폴더·로더와 불변 `BattleMapDefinition` 캐시를 가진다. 유닛 점유가 들어가는 `BattleBoard`는 캐시하지 않고 전투마다 새로 만든다.
2. **비주얼과 규칙 분리.** 타일/배경은 표시용, 이동·장애는 `BattleBoard`가 진실의 원천이다.
3. **완전 난수만 쓰지 않는다.** 풀을 태그로 나누고, 호출 측이 풀(또는 태그)을 고른 뒤 그 안에서만 고른다.
4. **스폰은 맵 데이터에 고정.** 아군/적 시작 칸을 맵마다 명시한다. 런타임에 임의 배치하지 않는다.
5. JSON은 기존 로더와 같이 **알 수 없는 키·범위 오류를 즉시 거부**한다.
6. `BattleSession` 규칙 계층은 SFML에 의존하지 않는다. 맵 로드·타일 텍스처는 로더/렌더러 쪽이다.
7. **선택과 로드는 세션 밖에서 한다.** `BattleController` 또는 `Game`의 전투 진입점이 맵을 선택하고, `BattleSession`에는 검증된 `BattleMapDefinition`만 전달한다.

### 선택 규칙

접촉 전투 시작 시:

1. 풀 id를 정한다. 기본값 `map_pool.json`의 `defaultPool`.
2. (선택) 적/지역 태그로 풀을 바꿀 수 있게 확장 포인트를 둔다. 1단계는 기본 풀만.
3. 풀의 `maps` 배열 순서를 안정적인 후보 순서로 사용하고 그 안에서 **균등 랜덤**으로 하나 고른다.
4. 전투 진입점이 `encounterSeed`를 만들고 여기서 `mapSelectionSeed`와 `battleRandomSeed`를 분리한다. 맵 선택이 전투 피해 난수의 소비 순서에 영향을 주지 않아야 한다.
5. 사용한 `encounterSeed`, `battleRandomSeed`, 선택된 `mapId`를 세션/로그와 향후 세이브 데이터에 기록한다. 불러오기에서는 다시 추첨하지 않고 저장된 `mapId`를 사용한다.

태그 필터 확장(2단계):

- `pick(poolId, tags)` — 지정한 풀 안에서 요구 태그를 모두 가진 맵만 후보. 전체 `maps`를 암묵적으로 검색하지 않는다.
- 후보 0개면 오류(침묵 폴백 금지).

### 코드 연동

#### 추가 모듈 (권장)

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

#### makeEncounter 변경

```text
1. `BattleController` 또는 `Game` 전투 진입점에서 `BattleMapPool::pick(poolId, tags, mapSelectionSeed)` 호출
2. 선택된 `BattleMapDefinition`과 참전 유닛을 `BattleSession::makeEncounter(units, definition)`에 전달
3. `makeEncounter`가 새 `BattleBoard(def.size)`를 만들고 blocked/moveCost 적용
4. 참전 유닛 수와 스폰 수를 확인한 뒤 목록 순서대로 배치
5. 세션에 mapId와 battleRandomSeed 보관
```

고정 8×8 벽 테스트 보드(`makeTestBattle` / self-test)는 **풀과 별개**로 유지해도 된다. 셀프테스트는 리소스 없이 ASCII/하드코드 fixture를 쓰는 현재 방식을 유지.

#### BattleRenderer

- 보드 셀마다 `tiles[y][x]` 타일 텍스처를 그린다(필드 `TilePictures`와 유사, 전투용 캐시).
- 타일 id가 비어 있거나 `tileCatalog`에 없으면 로드 시 거부한다. 단색/체크 폴백은 디버그 전용 코드로도 사용하지 않는다.
- 그 위에 기존처럼 이동/공격 범위, 유닛, 커서, UI.

`BattleSession`은 타일 id를 소유하지 않는다. `BattleController`가 선택된 `BattleMapDefinition`을 보관하고, `BattleRenderer`는 컨트롤러를 통해 렌더용 타일 배열을 읽는다.

필드 `FieldController` 타일 캐시를 전투가 직접 만지지 않는다. 공유하려면 읽기 전용 타일 텍스처 서비스만 공유.

#### Game / 접촉 진입

- `startEncounter` 경로만 풀에서 맵을 고른다.
- `debugMode` self-test는 풀을 필수로 쓰지 않는다.

### 구현 단계

#### A. 데이터 · 로더

- `resources/battles/map_pool.json` + 맵 2~3장 샘플(`plain_01` 등).
- `BattleMapPool` 로드·검증·`pick`.
- 단위 테스트: 잘못된 JSON, 지원하지 않는 version, 빈 풀, 중복 map id/태그/셀, 스폰 겹침, 부족한 스폰, 잘못된 타일 id, blocked와 moveCost 충돌, 스폰 연결 실패 거부.
- 새 `.hpp/.cpp`를 `map_tool.vcxproj`와 `map_tool.vcxproj.filters`에 등록.

#### B. 세션 연동

- 전투 진입점이 풀에서 맵을 고르고, `makeEncounter`는 전달받은 정의로 보드/스폰만 적용.
- 로그에 `battle map <id>` 출력.
- 기존 접촉 → 전투 → 복귀 흐름 유지.

#### C. 렌더

- 전투 타일 그리기.
- 샘플 맵이 필드와 비슷한 타일 톤을 쓰도록 맞춤.

#### D. (후속) 콘텐츠

- 적/지역별 풀·태그.
- 스토리 스테이지 JSON이 **특정 map id를 고정** 참조(랜덤 없음).
- 맵 미리보기 툴.

### 완료 기준

- 접촉 전투 시 매번(시드 없이) 풀 후보 중 하나가 쓰이고, 로그에 map id가 남는다.
- 같은 시드면 같은 맵이 골라진다.
- 맵 후보를 추가하거나 선택 난수를 소비해도 같은 `battleRandomSeed`의 전투 계산 결과는 바뀌지 않는다.
- 스폰·blocked가 보드와 일치하고, 유닛이 막힌 칸에 서지 않는다.
- 참전 유닛보다 스폰이 부족하거나 연결성 검증이 실패하면 구체적인 오류로 중단한다.
- 필드 월드 맵 파일은 전투 로드 경로에서 열리지 않는다.
- `map_pool` / `map.json` 오류는 경로와 이유를 포함한 예외로 실패한다.

### 하지 말 것

- 필드 `character_placements`나 현재 월드 맵 좌표를 전투 보드로 복사하기.
- 풀이 비었을 때 조용히 8×8 빈 보드로 폴백하기.
- `Game.cpp`에 맵 JSON 파싱 넣기.
- 캐시된 `BattleBoard`를 여러 전투에서 재사용하기.
- 저장 불러오기에서 풀을 다시 추첨하기.
- `radius`와 `sight`처럼, 한 맵에 서로 모순된 스폰 모드를 암묵적으로 합치기.

### 관련 문서

- 전투 전체 설계: [턴제 전투 시스템](#battle-system)
- 필드 맵 도구: [맵 폴더, map_info, 챕터 맵](resources.md#map-format)

<a id="battle-map-pool-code"></a>
## 전투 맵 풀 코드 구현

데이터 규격은 [resources.md](resources.md#battle-map-pool)에 있다.

### 작업 목표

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

### 반드시 먼저 확인할 파일

- [전투 맵 풀과 map.json](resources.md#battle-map-pool): 데이터 규격과 설계 원칙
- [턴제 전투 시스템](#battle-system): 전체 전투 시스템 설계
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

### 현재 상태

- 접촉 전투 진입: `Game::startContactBattle()` → `BattleController::startEncounter()` → `BattleSession::makeEncounter()`.
- `BattleSession::makeEncounter()`는 8×8 보드를 만들고 플레이어 `(2,4)`, 적 `(5,4)`를 하드코딩한다.
- `BattleRenderer`는 `BattleBoard`의 크기만 순회하며 단색 사각형을 그린다.
- `BattleBoard`에는 `enterable`, `moveCost`, `occupant`가 이미 있다.
- 전투 맵 JSON은 필드 타일 카탈로그 `resources/maps/map_info.json`의 숫자 타일 ID를 참조한다.
- 생성된 세 맵과 미리보기는 이미 검증되었다. 맵 JSON을 다른 임시 형식으로 바꾸지 않는다.

### 핵심 설계 원칙

1. `BattleSession`은 파일 경로, JSON, SFML, 맵 풀과 난수 선택을 모른다.
2. `BattleMapPool`은 불변 `BattleMapDefinition`만 캐시한다.
3. 유닛 occupant가 들어가는 `BattleBoard`는 전투마다 새로 만든다. 캐시하거나 공유하지 않는다.
4. 맵 선택은 `BattleController::startEncounter()`에서 수행하고 검증된 정의를 `BattleSession::makeEncounter()`에 전달한다.
5. 렌더링 타일 배열은 `BattleMapDefinition`에 있고, 이동·점유 규칙의 진실은 `BattleBoard`에 있다.
6. 필드 월드 `.map`, `character_placements.json`, `ObjectManager`를 전투 맵 구성에 사용하지 않는다.
7. 잘못된 리소스를 빈 8×8 보드로 조용히 대체하지 않는다. 파일 경로와 이유가 포함된 예외로 즉시 실패한다.

### 추가할 파일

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

### 데이터 타입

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

### BattleTileCatalog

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

### BattleMapPool 로드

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

### 엄격한 JSON 검증

프로젝트의 기존 로더처럼 알 수 없는 키를 모두 거부한다. 모든 오류는 파일 경로와 가능한 경우 JSON 필드/배열 인덱스를 포함한다.

#### map_pool.json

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

#### map.json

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

### 재현 가능한 맵 선택

같은 `encounterSeed`, 풀, 태그라면 항상 같은 맵이 선택되어야 한다.

- 후보 순서는 `pools.*.maps` JSON 배열 순서를 그대로 사용한다.
- requiredTags가 있으면 지정 풀 안에서 모든 요구 태그를 가진 후보만 남긴다.
- 후보가 없으면 오류이며 다른 풀로 폴백하지 않는다.
- `encounterSeed`에서 서로 다른 상수를 사용해 `mapSelectionSeed`, `battleRandomSeed`를 파생한다.
- 파생에는 고정된 64비트 혼합 함수(SplitMix64 등)를 사용한다.
- `std::uniform_int_distribution`의 구현 차이에 의존하지 않는다. `std::mt19937_64` 결과와 rejection sampling으로 `[0, candidateCount)`의 안정적인 인덱스를 만든다.
- 후보 목록 변경이 전투 피해 난수 스트림에 영향을 주지 않도록 맵 선택 RNG와 전투 RNG를 공유하지 않는다.

테스트에서 seed를 직접 주입할 수 있어야 한다. 일반 접촉 전투의 seed는 `BattleController`가 보유한 `std::random_device` 기반 생성기 또는 단조 증가 encounter counter와 한 번 생성한 초기 seed를 조합해 만든다. 매번 현재 시각만 직접 seed로 쓰지 않는다.

### BattleSession 변경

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

### BattleController 변경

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

### BattleRenderer 변경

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

### Game 변경 범위

가능하면 `Game`의 변경은 최소화한다.

- 기존 `Game::startContactBattle()` 호출 계약을 유지한다.
- JSON 파싱이나 맵 선택 로직을 `Game.cpp`에 넣지 않는다.
- `BattleController` 내부에서 풀을 소유하도록 구현하면 `Game` 멤버 추가는 필요 없다.
- 기존 승리 시 접촉한 필드 적 제거, 패배 처리와 필드 복귀를 그대로 보존한다.

### 상태 표시

디버깅을 위해 `BattleController::refreshStatus()`의 상태 문자열에 선택된 map ID를 포함한다.

예:

```text
아군 페이즈  R1  plain_01  cursor 1,6
```

사용자 UI용 이름은 나중에 추가한다. 현재는 데이터 ID를 표시한다.

### 테스트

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

### 빌드와 실행 검증

1. Debug x64 빌드를 수행한다.
2. 컴파일 경고와 오류를 해결한다.
3. `debugMode`의 기존 전투 self-test가 통과하는지 확인한다.
4. 게임을 실행해 `1_0.map`의 훈련용 고블린과 접촉한다.
5. 세 맵 중 하나가 실제 타일 이미지로 표시되는지 확인한다.
6. 로그에 map ID, seed, 보드 크기가 남는지 확인한다.
7. 맵 크기에 맞춰 커서가 경계를 넘지 않고, 이동 범위와 AI가 blocked/moveCost를 따르는지 확인한다.
8. 승리 후 고블린이 제거되고 필드로 복귀하는지 확인한다.

GUI 실행을 자동화할 수 없다면 빌드와 비GUI self-test까지 수행하고, 수동 확인이 필요한 항목을 정확히 보고한다.

### 완료 기준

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

### 하지 말 것

- `BattleSession`에서 파일을 열거나 맵을 랜덤 선택하지 않는다.
- `BattleBoard`를 캐시하거나 전투 사이에 재사용하지 않는다.
- 필드 `MapManger`, 월드 `.map`, 오브젝트 배치, 캐릭터 배치를 전투 보드로 복사하지 않는다.
- 맵 로드 실패 시 고정 8×8 보드로 폴백하지 않는다.
- `Game.cpp`에 JSON 파서를 넣지 않는다.
- 타일의 필드 `canEnter` 값을 전투의 blocked 대신 사용하지 않는다.
- `preview.png`의 색이나 표시를 규칙 데이터로 읽지 않는다.
- `tools/render_battle_map_previews.py`를 런타임에 호출하지 않는다. 이 파일은 제작·검증 도구일 뿐이다.
- 기존 전투 규칙이나 필드 복귀 동작을 이유 없이 재설계하지 않는다.

### 결과 보고 형식

작업 완료 후 다음을 간단히 보고한다.

- 추가·수정한 파일
- 맵 로더와 선택 책임의 위치
- seed 재현 검증 결과
- 세 맵별 크기, blocked, 이동 비용, 스폰 적용 결과
- 빌드/self-test 결과
- 직접 실행 확인 여부와 남은 수동 확인 항목

<a id="battle-rendering"></a>
## 전투 캐릭터 배치와 연출

### 목표

현재 `BattleRenderer`가 유닛을 파랑/빨강 원으로 표시하는 부분을 실제 캐릭터 스프라이트 렌더링으로 교체한다.

- `BattleUnit::actorDefinitionId`로 `resources/characters/<id>/character.json`을 조회한다.
- 전투 맵의 각 유닛 칸에 캐릭터를 올바른 앵커와 방향으로 표시한다.
- 아군/적군, 선택 상태, 행동 완료 상태, HP를 캐릭터 이미지를 가리지 않는 방식으로 표현한다.
- 1차 구현은 정지 상태를 안정적으로 표시하는 데 집중한다.
- 이후 이동·공격·피격·퇴장 애니메이션을 붙일 수 있도록 규칙 상태와 화면 연출 상태를 분리한다.

이 문서는 구현 지시서다. 전투 판정이나 맵 풀을 다시 설계하지 말고, 현재 구조에 캐릭터 표시 계층을 추가한다.

### 현재 코드 기준

- 전투 화면: `src/battle/BattleRenderer.*`
  - 전투 맵 타일, 장애물 음영, 이동/공격 범위를 렌더링한다.
  - 유닛은 현재 `sf::CircleShape`와 HP 숫자로만 표시한다.
- 전투 제어: `src/battle/BattleController.*`
  - `BattleSession`, 선택 유닛, 커서, 입력 상태를 소유한다.
  - 명령 성공 후 `CommandResult`를 보관하고 고정 `0.25초` 동안 `Animating` 상태가 된다.
- 전투 규칙: `src/battle/BattleSession.*`, `BattleTypes.hpp`
  - `BattleUnit`은 `actorDefinitionId`, `cell`, `direction`, `team`, HP, 턴 상태를 가진다.
  - 이동 명령은 규칙상 위치를 즉시 목적지로 바꾸며 마지막 이동 방향을 저장한다.
  - 현재 `Moved` 이벤트는 목적지만 저장하고 경로는 저장하지 않는다.
- 캐릭터 리소스: `src/model/Character.*`, `CharacterManager.*`
  - `Character::animation(state, direction)`으로 애니메이션을 찾는다.
  - `Animation`은 이미지, 프레임 수, FPS, 반복 여부를 가진다.
  - 캐릭터 JSON의 `anchor`와 프레임 크기를 사용해야 한다.
- 필드 캐릭터 렌더링: `src/field/FieldController.*`
  - 텍스처 크기 검증, 프레임 사각형, 앵커 적용 방식을 참고한다.
- 캐릭터 예시:
  - 훈련용 고블린·활 고블린은 `battle_idle`을 가진다.
  - 전투에 참가하는 필드 파티 전원도 `battle_idle`과 방향별 이미지가 있어야 한다. 필드용 `idle`만으로는 전투 진입이 불가하다.

### 핵심 원칙

1. `BattleSession`은 전투 규칙의 진실의 원천이다. SFML 타입이나 텍스처를 넣지 않는다.
2. 캐릭터 정의(`Character`)를 전투 유닛별 애니메이션 상태로 직접 변경하지 않는다. 같은 정의를 쓰는 고블린이 여러 마리일 수 있다.
3. 위치·HP·행동 가능 여부는 `BattleUnit`에서 읽고, 프레임 시간·보간 위치·연출 포즈는 유닛별 화면 상태에서 관리한다.
4. 애니메이션 누락을 매 프레임 예외 처리로 숨기지 않는다. 전투 시작 시 `BattlePresentation`과 `BattleCharacterAssets`가 각자 맡은 범위를 검증한다. 대기 포즈는 `battle_idle`만 허용하며 필드 `idle`로 폴백하지 않는다.
5. 64×64 캐릭터가 인접 타일을 덮을 수 있으므로 유닛은 화면 Y좌표 기준으로 안정 정렬한다.
6. 전투 능력과 그림을 결합하지 않는다. 활 스프라이트가 있다고 사거리를 자동으로 늘리지 않는다.

### 1차 구현 범위

이번 단계에서 반드시 구현한다.

1. 전투 전체를 묶는 `BattleScene`
2. `BattleCharacterAssets`
3. `BattlePresentation`과 유닛별 `BattleUnitVisualState` (최소 필드부터)
4. 모든 생존 유닛을 실제 캐릭터 스프라이트로 표시
5. 네 방향 `battle_idle` 표시 (필드 `idle` 폴백 없음)
6. 캐릭터 앵커 및 프레임 적용
7. Y 정렬
8. 아군/적군 링, 선택 링, 행동 완료 명암
9. HP 바
10. 전투 시작 시 캐릭터 ID·애니메이션·방향·이미지·크기 검증
11. 기존 원형 유닛 본체 제거
12. `Game`이 `BattleScene`만 소유하도록 전투 진입·업데이트·그리기 경로 정리

이번 단계에서는 이동 보간, 투사체, 피격 흔들림을 구현하지 않는다. 이동·공격 직후 논리 셀이 바뀌면 스프라이트는 목적지에 **즉시 붙는 것**이 정상이다. `animTimer_ = 0.25초`는 그대로 두어도 된다. 단, 화면 상태 구조와 이벤트 확장 지점을 마련해 다음 단계에서 규칙 코드를 다시 뜯지 않게 한다.

### 애니메이션 선택 규칙

#### 대기 (1차 필수)

1. `battle_idle/<BattleUnit.direction>`
2. 해당 방향이 없으면 오류

필드용 `idle`로 대체하지 않는다. 전투 참가 캐릭터는 네 방향(`up`, `down`, `left`, `right`) 모두 `battle_idle` 애니메이션과 이미지가 있어야 한다. 방향 키만 있고 이미지가 비어 있거나, 없는 방향을 `down`으로 바꾸거나, 다른 방향 이미지를 좌우 반전하지 않는다.

#### 이동 연출 추가 시

1. `battle_walk/<direction>`
2. `walk/<direction>`
3. `battle_idle/<direction>`

#### 공격 연출 추가 시

1. `battle_attack/<direction>`
2. `attack/<direction>`
3. `battle_idle/<direction>`

리소스 오류가 있으면 전투 시작 전에 정확한 캐릭터 ID, 상태, 방향을 포함해 실패시킨다.

애니메이션 탐색은 `Character::animation()`의 실패를 예외 기반 분기로 반복 사용하지 말고, 다음 중 하나로 구현한다.

- `Character`에 `findAnimation(state, direction) -> const Animation*` 같은 비예외 조회 추가
- 또는 전투 전용 resolver가 공개된 `animations` 맵을 안전하게 조회

최종 선택 결과는 유닛의 포즈가 바뀌기 전까지 재사용한다.

### 렌더링 좌표와 앵커

논리 셀 `(x, y)`의 화면 기준점은 다음과 같다.

```text
screenX = origin.x + (x + 0.5) * tileSize
screenY = origin.y + (y + 0.5) * tileSize
```

스프라이트 origin은 캐릭터 JSON의 `anchor.x`, `anchor.y`를 그대로 적용한다. 프레임 크기는 캐릭터 정의에 선언된 값을 사용하고, `frameIndex`에 따라 가로 방향 texture rect를 선택한다.

`fps == 0`이거나 프레임이 1장인 대기 포즈도 정상이다. 이 경우 `animationFrame`은 항상 프레임 `0`을 반환해야 한다. `fps`로 나누거나 모듈로 연산해 NaN/예외가 나지 않게 한다.

캐릭터를 타일 크기에 맞춰 무조건 축소하지 않는다. 현재 64×64 캐릭터가 48px 타일 위로 솟는 표현을 유지한다. 향후 맵별 배율이 필요하면 전투 맵 데이터에 별도 `unitScale`을 추가하며, 이번 구현에서는 암묵적인 자동 배율을 넣지 않는다.

### 유닛 렌더링 순서

한 프레임은 다음 순서로 그린다.

1. 전투 맵 타일
2. 장애물 표시
3. 이동 가능/공격 가능 오버레이
4. 유닛 아래의 진영 링과 선택 링
5. 실제 캐릭터 스프라이트
6. HP 바 및 필요한 상태 표시
7. 커서와 전투 UI

유닛 목록은 다음 키로 안정 정렬한다.

```text
(visualY, visualX, BattleUnitId)
```

1차에서는 `visualX/Y`를 논리 셀과 동기화한다. 이동 보간이 추가되면 보간 좌표를 정렬 키로 사용한다. 벡터 저장 순서나 팀 순서로 그리지 않는다.

### 상태 표현

#### 진영과 선택

- 아군: 발밑의 얇은 파란 링
- 적군: 발밑의 얇은 빨간 링
- 선택된 유닛: 진영 링 바깥에 밝은 선택 링 또는 완만한 펄스
- 원은 캐릭터 본체가 아니라 발밑 표식으로만 사용한다.

링은 캐릭터보다 먼저 그려야 한다. 크기는 `tileSize`를 기준으로 계산해 캐릭터 리소스 크기에 흔들리지 않게 한다.

#### 행동 완료

`UnitTurnState::Acted`인 유닛은 스프라이트 RGB/알파를 약간 낮춘다. 완전히 회색으로 만들어 적·아군 식별이 어려워지지 않게 한다. `Moved`는 아직 공격 또는 대기가 가능하므로 완료 명암을 적용하지 않는다.

#### HP

기존처럼 캐릭터 중앙에 숫자를 겹치지 않는다.

- 작은 배경 바와 현재 HP 비율 바를 캐릭터 머리 위 또는 셀 하단에 표시한다.
- `maxHp <= 0`이면 데이터 오류로 처리한다.
- 최소 1픽셀 이상 보이도록 클램프하되 HP 0은 빈 바로 표시한다.
- 정확한 수치는 선택 유닛 UI에서 보여 주고, 맵 위에는 비율만 표시하는 것을 기본으로 한다.

### 제안 구조

```text
Game
 └─ BattleScene
     ├─ BattleCharacterAssets
     ├─ BattleController
     │   ├─ BattleSession
     │   └─ BattlePresentation
     └─ BattleRenderer
```

#### `BattleScene`

전투 기능의 외부 진입점이자 구성 루트다. `Game`은 전투 내부 객체를 각각 소유하거나 연결하지 않고 `BattleScene`만 사용한다.

```cpp
class BattleScene
{
public:
    explicit BattleScene(CharacterManager& characters);

    void startEncounter(
        const std::vector<BattleParticipant>& allies,
        const std::vector<BattleParticipant>& enemies);
    void update(float deltaSeconds, KeyManager& keys);
    void draw(sf::RenderTarget& target, const sf::Font* font,
        float tileSize, sf::Vector2f origin);
    void leave();

    bool active() const noexcept;
    BattleController::Outcome outcome() const noexcept;
    const std::vector<std::string>& encounterEnemyInstanceIds() const noexcept;

private:
    BattleCharacterAssets assets_;
    BattleController controller_;
    BattleRenderer renderer_;
};
```

멤버 선언과 초기화 순서는 반드시 의존 순서를 따른다.

```cpp
BattleScene::BattleScene(CharacterManager& characters)
    : assets_(characters)
    , controller_(assets_)
    , renderer_(assets_)
{
}
```

`BattleScene::draw()`은 Renderer에 Controller와 Presentation의 읽기 전용 상태를 전달한다. Scene은 상태를 직접 그리거나 전투 규칙을 처리하지 않는다.

`Game`의 기존 `BattleController battle_`, `BattleRenderer battleRenderer_`는 `BattleScene battle_` 하나로 교체한다. `startContactBattle`, 메인 update/draw 분기, `returnFromBattle`은 Scene의 공개 API만 호출한다.

#### `BattleController`

입력과 규칙 진행을 담당한다. `BattleSession`과 `BattlePresentation`을 소유하되 `BattleCharacterAssets`와 `BattleRenderer`는 소유하지 않는다.

```cpp
explicit BattleController(BattleCharacterAssets& assets);
const BattlePresentation& presentation() const noexcept;
```

Controller는 전투 시작 시 Session 생성 후 Presentation 초기화를 요청하고, 매 프레임 Presentation을 갱신하며, 전투 종료 시 정리한다. 그리기 함수와 SFML 텍스처를 갖지 않는다.

#### `BattlePresentation`

규칙(`BattleSession`)·입력(`BattleController`)과 그리기(`BattleRenderer`) 사이에 둔다. 다음을 소유·수행한다.

- 유닛 ID별 `BattleUnitVisualState` 저장소
- 전투 시작 시 초기화와 캐릭터 ID·포즈·방향의 **의미 검증**
- 매 프레임 `elapsed` 갱신
- 규칙 셀/방향과 화면 상태 동기화 (1차: 즉시 맞춤)
- 전투 종료·`leave()` 시 화면 상태 정리

`BattleController::startEncounter`에서 맵·유닛 생성이 끝난 뒤 `BattlePresentation`을 초기화한다. Presentation은 캐릭터 ID, `battle_idle` 상태와 네 방향 항목 같은 의미적 계약을 `BattleCharacterAssets`를 통해 검증한다. `BattleRenderer`는 검증이 끝난 visual 상태와 세션을 읽어 그리기만 한다.

#### `BattleUnitVisualState`

```cpp
struct BattleUnitVisualState
{
    BattleUnitId unitId = 0;
    std::string pose = "battle_idle";
    std::string direction = "down";
    float elapsed = 0.f;
    float visualX = 0.f;
    float visualY = 0.f;
    float alpha = 255.f;
    bool visible = true;
};
```

이 구조에는 `sf::Sprite`, `sf::Texture`, `sf::Vector2f`를 넣지 않는다. 전투 규칙·제어 계층이 SFML에 의존하지 않도록 단순 값만 둔다.

1차부터 이 구조를 둔다. 단계 1에서 원만 바꾸고 단계 2에서 visual state를 나중에 추가하지 않는다. 전투 시작 시 각 유닛의 셀과 방향으로 초기화하고, 매 프레임 `elapsed`만 증가시킨다. 규칙 셀·방향이 바뀌면(이동·공격 직후 포함) 연출 큐가 없는 1차에서는 즉시 `visualX/Y`·`direction`을 논리 값에 맞춘다.

#### `BattleCharacterAssets`

`CharacterManager&`를 받아 전투 캐릭터 정의와 그래픽 리소스를 한곳에서 관리한다. `BattleScene`이 소유하고 Controller/Presentation과 Renderer가 같은 인스턴스를 참조한다.

- `actorDefinitionId`로 불변 캐릭터 정의 조회
- `battle_idle` 등 전투 포즈 해석
- 프레임 크기와 텍스처 경로 제공
- 전투 시작 시 필요한 방향/포즈 존재 여부 조회
- 이미지 파일 로드, SFML 텍스처 캐시
- 이미지 폭 `frameWidth * frames`와 높이 `frameHeight` 검증

의미 검증과 이미지 검증의 책임은 다음처럼 나눈다.

```text
BattlePresentation
  캐릭터 ID, 포즈, 방향, visual 상태 초기화 검증

BattleCharacterAssets
  파일 존재, 이미지 로드, 실제 크기, 텍스처 캐시 검증
```

`BattlePresentation`에는 `sf::Texture`, `sf::Image`, `sf::Sprite`를 넣지 않는다. `BattleCharacterAssets`는 화면 리소스 계층이므로 SFML 텍스처를 사용할 수 있다.

캐릭터 정의의 `state`, `direction`, `elapsed`를 변경하지 않는다. 프레임은 다음처럼 계산한다.

```cpp
const Animation& animation = resolvedAnimation(...);
const int frame = animationFrame(animation, visual.elapsed);
```

#### `BattleRenderer`

`BattleCharacterAssets`를 참조하고 Controller/Presentation 상태를 읽어서 출력만 한다.

```cpp
explicit BattleRenderer(BattleCharacterAssets& assets);
```

Renderer는 텍스처를 직접 다시 로드하거나 별도 캐시를 만들지 않는다. `BattleCharacterAssets`가 반환한 검증된 텍스처와 애니메이션 정보를 사용한다. HP·위치·포즈·시간을 변경하지 않는다.

### 전투 시작 시 초기화와 검증

`BattleScene::startEncounter`가 Controller로 전투 시작을 위임한다. `BattleController::startEncounter`에서 맵과 유닛 생성이 끝난 뒤 `BattlePresentation`이 화면 상태를 초기화하고 `BattleCharacterAssets`를 통해 검증한다.

각 유닛에 대해 다음을 검증한다.

1. `actorDefinitionId`가 비어 있지 않다.
2. 해당 캐릭터 정의가 존재한다.
3. `up`, `down`, `left`, `right` 네 방향 모두 `battle_idle` 애니메이션 항목이 있다. 여러 방향이 같은 이미지 파일을 참조하는 것은 허용한다.
4. 각 방향의 이미지 파일이 존재하고 로드된다.
5. 각 방향 이미지 폭은 `frameWidth * frames`, 높이는 `frameHeight`와 일치한다.
6. 앵커가 유한한 값이며 프레임에서 터무니없이 벗어나지 않는다.
7. 현재 유닛 방향의 `battle_idle`로 visual 상태를 초기화할 수 있다.

검증 실패는 전투 도중 조용히 원으로 대체하지 않는다. 어떤 유닛과 파일이 문제인지 포함한 명확한 오류를 남긴다. 개발 편의를 위한 마젠타 오류 스프라이트를 쓰려면 디버그 전용 옵션으로만 제공한다.

전투 종료 또는 `BattleScene::leave()` 시 Controller가 `BattlePresentation`의 화면 상태를 모두 비운다. `BattleCharacterAssets`의 텍스처 캐시는 Scene이 살아 있는 동안 다음 전투에서도 재사용한다.

### 후속 애니메이션 설계

현재 명령은 규칙 상태를 즉시 확정한 뒤 고정 시간만 기다린다. 실제 연출을 붙일 때도 이 결정론은 유지하고, `CommandResult.events`를 화면 연출 큐로 변환한다.

#### 이동 이벤트 확장

현재 `Moved` 이벤트는 목적지만 있어 자연스러운 이동을 재생할 수 없다. 다음 중 경로 전체를 이벤트에 보존하는 방식을 사용한다.

```cpp
struct BattleEvent
{
    // 기존 필드
    std::vector<Cell> path;
};
```

- `BattleSession::executeMove`가 이미 계산한 `path`를 `Moved` 이벤트에 넣는다.
- 화면 상태는 각 경로 구간을 약 `0.10~0.14초`에 보간한다.
- 구간 델타로 방향을 갱신하고 `battle_walk` 폴백을 사용한다.
- 마지막 칸에 도착하면 `battle_idle`로 돌아간다.
- 프레임 드롭 시 여러 구간을 한 번에 넘길 수 있도록 남은 시간을 반복 소비한다.
- 논리 점유와 판정은 이미 목적지에 확정되어 있으며 입력은 연출 종료까지 잠근다.

플레이어의 `PendingTurn::selectedPath`에만 의존하지 않는다. 적 AI 이동도 동일한 이벤트 경로가 필요하다.

1차에서는 이 보간을 구현하지 않는다. 이동 직후 스프라이트가 목적지에 바로 나타나는 것을 허용한다.

#### 공격·피격·퇴장

이벤트 큐는 순서대로 재생한다.

1. 공격자의 방향을 목표 쪽으로 설정
2. `battle_attack` 재생
3. 타격 시점에 `Damaged` 이벤트를 시각화
4. 대상 짧은 점멸/흔들림
5. `Defeated`면 페이드 후 숨김
6. 생존자는 대기 포즈로 복귀

현재 세션은 패배 유닛을 즉시 `Defeated`로 만들고 보드에서 제거한다. 렌더러가 단순히 패배 유닛을 건너뛰면 퇴장 연출이 불가능하므로, 화면 상태의 `visible`이 false가 될 때까지 스프라이트를 유지한다.

활 고블린의 `battle_attack` 이미지는 공격 포즈에만 사용한다. 사거리 판정과 화살 투사체는 별도 규칙/이벤트 작업이다. 투사체를 추가할 때는 공격 이벤트에 `attackKind` 또는 시각 효과 ID를 명시하며 캐릭터 ID 문자열로 추측하지 않는다.

#### 고정 타이머 제거

후속 단계에서 `BattleController::animTimer_ = 0.25f`는 연출 큐가 끝났는지를 기준으로 교체한다.

```text
명령 실행 → 이벤트를 연출 큐로 변환 → 큐 재생 → 큐가 비면 finishAnimating()
```

`EnemyThinking` 지연은 연출 큐와 별개로 유지할 수 있다.

### 구현 순서

#### 단계 1: 표시 + 화면 상태 (이번 범위)

1. 비예외 애니메이션 조회 API 추가
2. `BattleCharacterAssets`와 텍스처 캐시·크기 검증 추가
3. `BattlePresentation`과 `BattleUnitVisualState` 저장소 추가
4. `BattleController`가 Presentation을 소유하고 Assets를 참조하도록 연결
5. `BattleRenderer`가 Assets만 참조하도록 변경
6. `BattleScene`을 추가해 Assets, Controller, Renderer를 의존 순서대로 소유
7. `Game`의 기존 Controller/Renderer 멤버를 Scene 하나로 교체
8. 전투 시작/종료 생명주기, 네 방향 `battle_idle` 검증
9. 유닛별 대기 애니메이션의 frame 계산 (`fps == 0` 포함)
10. 앵커 적용 및 Y 정렬
11. 기존 본체 원을 제거하고 링/HP 바로 교체
12. 규칙 셀 변경 시 visual 좌표·방향 즉시 동기화 (이동 스냅 허용)

#### 단계 2: 이벤트 기반 연출 (후속)

1. `Moved` 이벤트에 경로 보존
2. 이동 보간과 걷기 포즈
3. 공격 방향과 공격 포즈
4. 피격 점멸, HP 바 변화, 패배 페이드
5. 고정 애니메이션 타이머를 큐 완료 조건으로 교체

### 테스트 항목

#### 단위 테스트

- 네 방향 `battle_idle`이 모두 있으면 검증이 통과한다.
- `battle_idle`이 한 방향이라도 없으면 캐릭터 ID·상태·방향이 포함된 오류가 발생한다.
- 필드 `idle`만 있고 `battle_idle`이 없으면 전투 시작 검증이 실패한다.
- `fps == 0` 또는 프레임 1장인 애니메이션에서 `animationFrame`은 항상 `0`이다.
- `fps > 0`이고 여러 프레임이면 loop/non-loop 계산이 정확하다.
- 동일한 캐릭터 정의를 쓰는 두 유닛의 elapsed와 방향이 독립적이다.
- Y 정렬 키가 같을 때 유닛 ID로 결과가 고정된다.
- HP 비율이 0~1 범위로 클램프된다.

#### 통합 확인

- 전투 맵 진입 시 아군과 훈련용 고블린이 원이 아닌 실제 이미지로 보인다.
- 필드 파티 전원이 네 방향 `battle_idle`로 전투 시작 검증을 통과하고 스프라이트로 표시된다.
- 활 고블린도 자신의 `actorDefinitionId` 이미지로 보인다.
- 네 방향에서 올바른 프레임/방향을 사용한다.
- 같은 종류 고블린 여러 마리가 서로 프레임 상태를 공유하지 않는다.
- 64×64 스프라이트가 겹쳐도 아래쪽 유닛이 앞에 그려진다.
- 선택 링, 이동/공격 범위, HP 바가 캐릭터를 심하게 가리지 않는다.
- 행동 완료 유닛만 약하게 어두워진다.
- 이동 직후 스프라이트가 목적지에 바로 붙는다 (1차에서 보간 없음이 정상).
- 전투 종료 후 필드 캐릭터의 상태나 프레임이 변하지 않는다.
- 기존 맵 풀 선택, 장애물, 이동 판정, 승패 판정 테스트가 그대로 통과한다.

### 완료 기준

- `BattleRenderer`의 유닛 본체용 색상 원이 실제 캐릭터 스프라이트로 교체된다.
- `Game`은 전투 내부 객체 대신 `BattleScene` 하나만 소유하고 사용한다.
- `BattleScene`은 `BattleCharacterAssets`, `BattleController`, `BattleRenderer`를 의존 순서대로 소유한다.
- `BattleController`는 `BattleSession`과 `BattlePresentation`을 소유하지만 Renderer를 소유하지 않는다.
- `BattlePresentation`은 화면 상태와 의미 검증을, `BattleCharacterAssets`는 이미지 로드·크기 검증·텍스처 캐시를 담당한다.
- `BattleRenderer`는 상태를 읽어 그리기만 한다.
- 캐릭터는 `BattleUnit::actorDefinitionId`와 `direction`을 사용한다.
- 전투 참가 캐릭터는 네 방향 `battle_idle`이 필수이며 필드 `idle` 폴백에 의존하지 않는다.
- 앵커, 프레임(`fps == 0` 포함), 반복 재생, Y 정렬이 적용된다.
- 동일 정의의 여러 유닛이 독립적으로 표현된다.
- 진영·선택·행동 완료·HP 정보가 스프라이트와 분리되어 읽기 쉽다.
- 전투 규칙 계층에 SFML 의존성이 추가되지 않는다.
- `Game`의 전투 진입·update·draw·종료 경로가 모두 `BattleScene` 공개 API를 통해 정상 동작한다.
- 이후 이동/공격 연출이 `CommandResult.events` 기반으로 확장 가능한 구조다.

### 금지 사항

- 캐릭터 정의 객체의 `state`, `direction`, `elapsed`를 여러 전투 유닛이 공유하게 만들지 않는다.
- 캐릭터 ID별 `if/else`로 이미지나 전투 사거리를 하드코딩하지 않는다.
- 없는 방향을 무조건 `down`으로 대체하지 않는다.
- 대기 포즈를 필드 `idle`로 조용히 폴백하지 않는다.
- 유닛 벡터 순서 그대로 렌더링하지 않는다.
- 텍스처를 매 프레임 다시 로드하지 않는다.
- 캐릭터를 타일 크기에 자동으로 강제 축소하지 않는다.
- 리소스 오류를 기존 색상 원으로 조용히 숨기지 않는다.
- `BattleRenderer`에서 전투 시작 검증이나 HP·위치 같은 전투 규칙 값을 변경하지 않는다.
- `BattleController`가 `BattleCharacterAssets` 또는 `BattleRenderer`를 소유하지 않는다.
- `BattleRenderer`가 별도의 캐릭터 텍스처 캐시를 중복 소유하지 않는다.

<a id="isometric-battle"></a>
## 전투 대각선 쿼터뷰

전투 타일과 절벽 이미지는 [resources.md](resources.md#battle-tiles)에 있다.

### 목표

현재 정사각형 탑다운 방식의 전투 화면을 고정 카메라 기반의 대각선 쿼터뷰 전투 화면으로 전환한다.

- 논리 전투 보드는 기존 `Cell{x, y}` 사각 격자와 상하좌우 4방향 이동을 유지한다.
- 화면에 표시할 때만 다이아몬드 타일 좌표로 투영한다.
- 셀별 높이, 절벽 측면과 방향성 경사를 지원한다.
- 캐릭터 전투 이미지는 전면 대각선·후면 대각선 원본 두 방향과 수평 반전으로 네 방향을 표현한다.
- 필드 시스템과 필드 캐릭터 리소스는 변경하지 않는다.
- 기존 전투 리소스를 복구 가능하게 백업한 뒤 단계적으로 교체한다.

특정 게임의 이미지나 코드를 복제하지 않는다. 대각선 SRPG의 좌표계와 전술적 높이 표현만 구현한다.

### 현재 코드 기준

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

### 범위

#### 이번 구현에 포함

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

#### 이번 구현에서 제외

- 카메라 회전
- 8방향 논리 이동
- 점프, 비행과 낙하 피해
- 배후 공격과 고저 명중 보정
- 복잡한 자동 지형 연결
- 여러 층이 겹치는 동굴/다리
- 마우스 클릭 이동
- 필드 맵의 대각선 전환

### 절대 원칙

1. 대각선 화면 때문에 `BattleSession`의 논리 좌표계를 바꾸지 않는다.
2. `BattleAI`, 타기팅과 승패 판정은 화면 좌표를 사용하지 않는다.
3. 전투 규칙 계층에 SFML 타입을 추가하지 않는다.
4. `BattleRenderer`는 규칙 상태를 변경하지 않는다.
5. 높이 이동 가능 여부는 Renderer가 아니라 Board/Pathfinder가 판단한다.
6. 필드용 `idle`, `walk`와 필드 Renderer는 변경하지 않는다.
7. 기존 리소스를 바로 삭제하거나 이동하지 않는다. 백업 복사와 새 리소스 검증 후 활성 경로를 교체한다.
8. 방향별 복제 이미지를 불필요하게 저장하지 않고 전투 Renderer의 수평 반전을 지원한다.
9. 알 수 없는 JSON 키, 크기 불일치, 잘못된 높이·경사 데이터는 로드 시 즉시 거부한다.

### 1. 기존 리소스 백업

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

### 2. 대각선 좌표 체계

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

### 3. 화면 bounds와 중앙 배치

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

### 4. 맵 데이터 확장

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

### 5. Board와 경로 탐색 높이 규칙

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

### 7. Renderer 구조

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

### 8. 다이아몬드 오버레이와 커서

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

### 9. 캐릭터 대각선 방향과 반전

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
  "front": { "image": "sprites/battle_idle/front.png", "frames": 4, "fps": 4, "loop": true },
  "back": { "image": "sprites/battle_idle/back.png", "frames": 4, "fps": 4, "loop": true }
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

### 10. 캐릭터 화면 위치와 정렬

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

### 11. 절벽과 경사 렌더링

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

### 12. 단계별 구현 순서

#### 단계 A: 안전장치와 투영

1. 전투 리소스를 `resources/backup/orthogonal_battle_20261210`에 복사
2. 백업 manifest 작성 및 파일 수 확인
3. `BattleViewMetrics`, `BattleProjection` 추가
4. projection/unprojection 단위 테스트
5. board bounds 계산과 Game 중앙 배치 변경

#### 단계 B: 평면 대각선 전투

1. elevation 0인 다이아몬드 바닥 렌더링
2. 다이아몬드 이동·공격 오버레이와 커서
3. 기존 유닛을 투영 위치에 렌더링
4. 투영된 발 위치 기반 정렬
5. 기존 맵 세 개가 평면 대각선으로 정상 동작하는지 검증

#### 단계 C: 캐릭터 두 방향+반전

1. `ResolvedBattleAnimation`과 방향 매핑 추가
2. `front`, `back` 리소스 검증
3. 우측 두 방향 런타임 반전
4. 선택·행동 완료 tint, 애니메이션 frame 유지
5. 비대칭 앵커 반전 테스트

#### 단계 D: 높이와 절벽

1. map version/elevations 로드
2. Session이 Board elevation을 채우도록 연결
3. 절벽 측면 반복 렌더링
4. 높이를 포함한 draw command 정렬
5. 맵 외곽과 높이 2 이상 테스트

#### 단계 E: 경사 이동

1. slope 데이터와 검증 추가
2. `canTraverse`/`traversalCost` 추가
3. Pathfinder와 연결성 검증이 공용 이동 규칙 사용
4. 경사 윗면 렌더링
5. 동일 높이·경사·절벽 이동 테스트

#### 단계 F: 리소스 교체와 정리

1. 대각선 타일·캐릭터 리소스 활성 경로 적용
2. 기존 맵 세 개를 version 2로 변환
3. 미사용 정사각 전투 리소스가 backup에 존재하는지 재확인
4. 런타임이 backup 파일을 참조하지 않는지 검사
5. 전체 빌드와 전투 통합 테스트

각 단계는 독립적으로 빌드·테스트 가능해야 한다. 모든 기능을 한 번에 구현한 뒤 처음 빌드하지 않는다.

### 13. 테스트 요구사항

#### 투영 테스트

- `(0,0)`, `(1,0)`, `(0,1)`, 맵 모서리 좌표가 예상 화면 위치로 투영된다.
- `unproject(project(cell))`이 허용 오차 안에서 원 좌표를 반환한다.
- elevation 1 증가 시 Y가 정확히 `elevationStep`만큼 감소한다.
- 직사각형 맵에서도 bounds가 모든 타일을 포함한다.

#### 맵 로더 테스트

- elevation 배열 크기 불일치 거부
- 음수 및 최대 범위 초과 높이 거부
- 잘못된 slope 방향 거부
- 맵 밖으로 향하는 slope 거부
- 높이 차이가 1이 아닌 slope 거부
- blocked와 slope 중복 거부
- 기존/신규 맵 버전 정책 확인

#### 이동 테스트

- 같은 높이 인접 셀 이동 가능
- 일반 경계의 높이 차이 1 이동 불가
- 올바른 slope를 통한 높이 차이 1 양방향 이동 가능
- 높이 차이 2 이상 이동 불가
- Pathfinder reachable 결과가 위 규칙과 일치
- 스폰 연결 검증이 같은 규칙 사용

#### 렌더·방향 테스트

- 논리 down/right가 front 원본과 반전 쌍으로 표시
- 논리 left/up이 back 원본과 반전 쌍으로 표시
- 중앙이 아닌 anchor도 반전 후 같은 셀 중심에 고정
- 높은 셀 캐릭터가 elevation만큼 위에 표시
- 앞쪽 낮은 지형과 뒤쪽 높은 유닛이 올바른 순서로 겹침
- 오버레이와 커서가 해당 높이의 윗면에 붙음
- 절벽 측면이 높이 차이만큼 정확히 반복

#### 회귀 테스트

- 맵 풀 seed 결정론 유지
- 스폰 순서와 점유 유지
- 이동력과 moveCost 유지
- 공격 대상과 승패 판정 유지
- 전투 종료 후 필드 복귀 유지
- 필드 캐릭터와 필드 맵 렌더링에 변화 없음

### 14. 완료 기준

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

### 금지 사항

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

<a id="render-parts"></a>
## 오브젝트 렌더 파트

한 장의 스프라이트는 깊이도 하나다. 집 앞의 주인공이 앞벽 픽셀보다 앞에 있어도, 그 집의 정렬점이 앞쪽 모서리면 지붕과 벽이 함께 주인공 위에 그려진다. `renderParts`가 있는 오브젝트는 논리 오브젝트 하나를 유지하고, 파트마다 `WorldDraw`를 따로 쌓는다. 캐릭터는 파트 사이에 들어갈 수 있다.

이미지 경로와 필드 이름은 [resources.md](resources.md#render-parts)에 있다.

### 배치와 정렬

- 배치 발은 오브젝트 `sortAnchor`다. 모든 파트는 이 발과 같은 픽셀 `anchor`로 같은 캔버스에 그린다.
- 파트 `sortAnchor`는 그 파트의 정렬점이다. 화면 좌표는 `project(position + part.sortAnchor)`다.
- `renderParts`가 없으면 로더가 파트 하나를 만든다. 그 파트의 정렬은 충돌 칸의 맨 앞인 `objectFrontSample`이다. 배치 발을 정렬 깊이로 쓰지 않는다.
- 한 집의 파트가 연속으로 그려진다고 가정하지 않는다. 정렬 키는 깊이, 종류, 투영 X, `instanceId`, 파트 인덱스다. 같은 깊이에서는 오브젝트가 캐릭터보다 먼저다.

### 로드

- 빈 배열, 이름 중복, 이미지 누락, 오브젝트 앵커와 다른 파트 앵커, 발자국 밖의 파트 `sortAnchor`, 원본과 다른 캔버스는 실패다.
- 파트 `occlusion`의 `mask`는 없어도 된다. 있으면 발자국 크기를 검사한다.
- 알 수 없는 키는 실패다.

### 가림

페이드 상태는 `(instanceId, partIndex)`다. 그 파트의 정렬 Y가 주인공 발보다 앞이고, 그 파트에서 알파가 128 이상인 픽셀이 32x60 몸통의 30%(576픽셀) 이상일 때만 그 파트를 흐린다. 배치 발은 공유 발이다. 다른 파트는 그대로 둔다. 30% 기준은 바꾸지 않는다.

### 유지

전투 렌더, 한 장짜리 오브젝트, 나무와 바위, 카메라, 투영, 막힌 칸은 그대로다. 집 충돌을 렌더 때문에 줄이지 않는다. 디버그 표시는 충돌 칸과 함께, 파트가 있는 오브젝트의 파트 정렬점을 파트마다 다른 색으로 그린다.

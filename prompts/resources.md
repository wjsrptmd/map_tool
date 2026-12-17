# 리소스 규격과 제작 기준

`resources/`는 게임 데이터, `prompts/`는 Cursor 참고 문서와 시안이다. **`resources/` 전체는 Git에서 추적하지 않는다.** 번역 카탈로그와 대화 파일도 로컬에서 관리한다. `tools/`의 파일은 로컬에서 확인한다. [개발 원칙](principles.md) · [코드 구현 기준](code.md) · [전투 규칙과 전용 리소스](battle_system.md)

<a id="map-format"></a>
## 필드 맵·타일·높이

| 파일 | 규격 |
|---|---|
| `resources/config/game_config.json` | 시작 챕터·맵인 `startMap`, 주인공 `character.id`, 필드 속도·카메라, `occlusion.alpha`·`fadeSpeed`, 접촉 전투의 `battleRadius`, 시작 검증용 `debugMode` |
| `resources/maps/map_info.json` | 최상위 `globalConfig`. 뷰 크기·타일 기준 크기·여백·프레임 속도·배경색 설정. 현재 타일 기준 크기는 64 |
| `resources/maps/world/chapter{n}/y_x.map` | `kind-world`, `name`, `width`, `height`의 키-값 헤더와 단독 `-` 구분선. 이후 하이픈으로 나눈 숫자 문자열 타일 ID를 행별로 기록. 크기는 헤더와 일치해야 한다 |
| `resources/maps/world/chapter{n}/elevation/y_x.elevation` | 선택 높이 레이어. `kind-elevation`, 원본과 같은 크기, 칸마다 0~255 정수. 레이어가 없으면 높이는 0 |
| `resources/tiles/{id}/info.json` | `id`, `name`, 상대 `image`, `canEnter`, 선택 `movementEdges`. ID는 폴더명과 일치해야 하며 앞의 0을 보존한다 |

<a id="slope-schema"></a>
타일 이미지는 해당 ID 폴더 안에 둔다. 과거의 `map_info.json.tiles`와 `maps/images/`를 활성 타일 데이터로 사용하지 않는다. `movementEdges`는 논리 북·동·남·서인 `north`, `east`, `south`, `west` 중 중복 없는 목록이다. 진입 가능 타일에서 생략하면 네 방향이 열린다. 진입 불가 타일에는 목록을 두지 않는다. 2칸 폭 경사는 나란한 두 칸의 맞닿은 변을 서로 열어야 한다.

<a id="render-parts"></a>
## 오브젝트와 렌더 파트

- `resources/objects/{id}/info.json`의 `id`, `name`, `image`, `anchor`, `size`, `sortAnchor`, `collision`, `isOcclusion`을 사용한다. `image`는 정의 폴더 기준이며 `objects/` 내부의 공유 이미지는 참조할 수 있다.
- `collision`은 `size.y`개 문자열로 이루어지고 각 줄의 길이는 `size.x`다. `0`은 통과, `1`은 차단이다. 배치는 챕터의 `object_placements.json`에 맵별 `instanceId`, `objectId`, 0부터 시작하는 로컬 `position`으로 기록한다.
- 선택 `renderParts`의 필드는 `name`, `image`, `anchor`, `sortAnchor`, `isOcclusion`이다. 이름은 오브젝트 안에서 고유하고, 앵커와 캔버스는 원본과 같으며, 각 정렬점은 footprint 내부에 둔다. 충돌은 오브젝트에만 둔다.
- 선택 `groundImage`는 오브젝트와 같은 캔버스와 앵커를 사용하는 바닥 이미지다. 마당, 디딤돌, 기단 그림자 등을 담으며 충돌과 캐릭터 가림 판정에는 포함되지 않는다. 단차에 걸친 계단은 배치 지점의 높이와 방향에 맞춰 그린다.
- 집을 분할할 때는 지붕과 앞쪽 좌우 벽을 합성한 결과가 바닥 이미지를 제외한 원본과 같아야 한다. `00000007` 오두막은 한 장이며 `00000008` 주택은 `00000005`와 별도의 이미지를 쓴다. [코드 정렬 규칙](code.md#render-parts)

<a id="character-generation"></a>
## 캐릭터·배치·대화

- `resources/characters/character_info.json`은 전역 프레임 크기·기본 FPS·보간 설정과 `id`, `name`, `definition` 색인을 가진다. 각 `character.json`에는 식별자, 기본 상태·방향, `anchor`, `collisionRadius`, `animations`가 있다.
- 애니메이션은 상태·방향별 `image`, `frames`, `fps`, `loop`를 사용한다. 현재 프레임은 64×64이고 시트는 가로로 이어 붙인다. 정지는 `frames: 1`, `fps: 0`이다. `frameAnchors`가 있으면 프레임 수와 맞추고 몸통 중심과 발바닥을 기준으로 한다. 생략하면 캐릭터 기본 앵커를 사용한다.
- 필드 캐릭터는 작은 실루엣과 발 위치가 읽히는 픽셀아트를 사용한다. `idle/walk`의 앞·뒤 원본과 수평 반전으로 방향을 맞추고 실제 스프라이트가 향한 쪽을 확인한다. [1장 샘플](../chapter1/README.md)의 단비 `00000101`은 임시로 루안 `00000001`의 시트를 참조한다. 정식 이미지를 가져오면 [단비 원화와 동작 제작 기준](danbi_02_satchel.md#게임-적용)에 맞춰 단비의 정의와 시트를 교체한다.
- 챕터의 `character_placements.json`은 `playerStart`와 맵별 `actors`를 기록한다. 플레이어 ID와 시작 맵은 게임 설정, 플레이어 착지 칸과 방향은 배치 파일을 사용한다. NPC에는 `instanceId`, `characterId`, 맵 내부 `position`, 방향·상태·충돌·활성 여부·상호작용 ID 및 선택 `dialogueSetId`를 둔다.
- NPC의 `move`는 양수 `speed`와 `route` 또는 `radius` 중 하나를 가진다. 경로는 최초 위치 기준 좌표이고 첫 점은 (0, 0), 연속한 점은 한 칸 인접해야 한다. `loop`가 참이면 끝과 처음도 인접해야 한다. 반경은 최초 위치 기준 맨해튼 거리이며 0이면 이동하지 않는다. `move`가 없으면 자동 이동하지 않는다.
- 대화는 `resources/dialogues/korean/{dialogueSetId}/`의 `flow.json`과 다섯 자리 숫자 파일명인 UTF-8 대사로 구성한다. `start` 및 각 노드의 `next`는 존재하는 노드를 가리킨다. 한 상호작용은 반드시 `end`에 도달해야 하며 다음 상호작용은 그 노드의 `next`부터 재개한다. `next`가 없으면 시작으로 돌아간다.

## 챕터 사건과 장면

`resources/maps/world/chapter{n}/story.json`은 선택 파일이다. 버전 1의 최상위에는 `version`, 순서가 있는 `events`가 필요하다. `explicitExits`가 참이면 지정한 출구를 통해서만 맵을 바꾼다. 좌표는 맵과 칸 모두 [x, y] 순으로 쓴다. [1장 제작 예시](../chapter1/scenario.py)

- 사건마다 고유 `id`와 `map`을 지정한다. `after`의 플래그가 모두 있고 `until`의 플래그가 하나도 없을 때 열린다. 한 번 완료하면 같은 이름의 플래그가 생긴다. `repeat`는 이력에 남지 않는 대화, 왕복 이동, 전투 회상에 쓴다.
- `trigger`의 기본값은 `interact`다. `area`는 한 칸 이내 접근, `auto`는 맵과 선행 조건 충족 시 실행한다. 자동 사건 외에는 `at`을 지정하고, 경계 이동을 제외한 상호작용에는 표시 이름 키 `label`도 둔다. 인물이 있으면 `actor`에 캐릭터 ID를 넣는다. `to`에는 도착할 `map`과 `at`을 둔다.
- `explicitExits`를 사용하는 챕터에서 걷기만 해도 건너가는 경계는 `trigger: "boundary"`와 `repeat: true`로 정의한다. `at`은 출발 맵 가장자리 칸이다. `to.map`은 연결할 맵이고 `to.at`은 맞은편 가장자리에서 가로 이동 시 y, 세로 이동 시 x가 같은 칸이다. 왕복할 때는 역방향도 등록한다. `after`와 `until`로 개방 조건을 정한다. `label`은 생략할 수 있고 인물, 클릭 영역, 대사, 전투, 효과음은 넣지 않는다.
- `boundary`의 `wholeEdge`는 선택 사항인 불리언이다. 생략하거나 `false`이면 지정한 칸만 연결한다. `true`이면 `at`과 `to.at`은 마주 보는 변을 정하는 기준점이다. 두 기준점은 맵 안에서 서로 정렬돼야 하고, 그 칸에 장애물이 있어도 나머지 칸의 연결은 유지된다. 두 맵에서 같은 행이나 열에 있는 칸 중 통행 가능한 쌍만 열린다. 한 변 전체에 같은 `after`와 `until`이 적용된다. 별도 개방 조건이 필요한 칸이 있으면 그 변은 칸별로 지정한다.
- 구역을 자유롭게 오가는 길은 출구마다 `repeat: true`와 `to`를 지정한다. 반복 사건은 `area`나 `auto`로 발동할 수 없다. `hit`은 사건 칸의 투영점 기준으로 [왼쪽, 위, 너비, 높이]를 지정한 네 정수다. 배율을 적용하기 전 픽셀 단위이고 너비와 높이는 양수다. 클릭 영역이 있으면 별 표식을 생략한다.
- `trigger`가 `door`인 출입구에는 `repeat: true`, `at`, `hit`, `to`, 통과 방향 `facing`이 필요하다. `facing`은 문턱을 밟아 출입할 때의 이동 방향과 도착 후 바라보는 방향을 함께 정한다. 값은 `up`, `down`, `left`, `right` 중 하나다. 문에는 인물, 대사, 전투를 넣지 않는다. `sound`에는 효과음 키를 넣을 수 있다.
- `disguise`는 인물이 자기 대사를 시작하기 전까지 대신 표시할 시트다. `image`는 `resources/maps/interiors/` 기준 상대 경로다. `frames`는 1 이상의 정수, `fps`는 양수다.
- `lines`는 `speaker`와 `text` 번역 키를 담은 대사 배열이다. `when`은 필요한 플래그 하나, `unless`는 표시를 막는 플래그 하나다. `objective`는 다음 목표의 번역 키다. `item`은 단서 ID이며 `item.{id}.name`과 `item.{id}.description`을 사용한다.
- `companions.members`는 시작 파티와 같은 형식이다. 사건의 `join`으로 임시 합류시킨다. `invite`와 두 개의 `options` 번역 키로 동행을 묻는다. 첫 선택은 `{id}.yes`, 둘째는 `{id}.no`를 남긴다. `depart`에서 약속한 동료만 남기고 `rest`에서 파티의 HP와 MP를 채운다.
- `battle`은 `battles`의 키를 참조한다. 각 전투에 전장 ID `arena`, 순서가 있는 캐릭터 ID 배열 `allies`, `enemies`와 선택 승리 대사 `victory`를 둔다. `replay`는 당시 편성으로 다시 싸울 때 쓴다.
- `scenes`의 각 장면은 `map`과 선택 조건 `when`, `unless`를 사용한다. `tint`는 RGBA 네 정수, `actors`는 `actor`, `at`, `direction`을 가진 연출용 인물 배열이다. 연출용 인물은 이동을 막지 않는다. `backdrop`에는 해당 맵에 배치한 실내 배경 오브젝트의 ID를 지정한다. 배경이 타일을 대신 그리는 동안에도 맵의 이동과 충돌 규칙은 유지된다.

## 민첩과 기본 공격 사거리

전투 민첩은 파티 프로필의 `stats.agi`를 우선한다. 프로필이 없으면 `resources/config/combat.json`의 `characters`에 지정한 `agi`를 사용하고 생략하면 진영별 기본값을 사용한다. `agi`는 0 이상의 정수다. 1장 샘플에서 단비는 10, 나루는 13이다.

`resources/config/combat.json` 버전 1에서 `defaults.ally`, `defaults.enemy`, `characters.{id}`에 `basicAttack`으로 적 대상 기술 ID를 지정한다. 캐릭터 설정을 우선하며 진영 기본값도 생략하면 `basic_melee`를 사용한다. 캐릭터에 사거리나 이동 후 공격 가능 여부를 지정하지 않는다.

기본 공격과 보유 기술은 모두 `skills.{id}`에 정의한다. `range`는 1 이상의 정수, `cost`는 0 이상의 MP 비용이며, `canAttackAfterMove`는 불리언으로 생략하면 `true`다. `false`인 기술은 이동하지 않은 턴에만 쓸 수 있다. `primary`를 생략하면 `none`이다.

| 기술 ID | 사거리 | 이동 후 사용 | MP |
|---|---:|---|---:|
| `silver_stroke` | 3 | 가능 | 0 |
| `basic_melee` | 1 | 가능 | 0 |
| `basic_bow` | 3 | 불가 | 0 |
| `power_strike` | 1 | 가능 | 4 |
| `cover` | 1 | 가능 | 3 |
| `fireball` | 3 | 불가 | 3 |

<a id="party-data"></a>
## 공용 파티 데이터

- `resources/config/start_member.json`의 `members`는 배치·표시 순서다. 첫 멤버 ID는 `game_config.json`의 `character.id`와 같아야 한다. 객체 멤버는 `id`, `classId`, `stats`, `resources`, `skills`를 가진다. 기존 문자열 ID도 같은 배열에 넣을 수 있다.
- `stats`는 `str`, `agi`, `vit`, `end`, `int`, `wil`이다. `resources.hp`와 `resources.mp`에 `current`와 `max`를 두고 `mp`에 `regenPerTurn`을 둔다. HP 최대치는 양수, MP 최대치와 회복량은 0 이상이며 현재치는 0부터 최대치까지다.
- `skills`는 보유 기술 ID의 순서 있는 배열이며 빈 목록을 허용한다. [기술 정의와 검증 규칙](battle_system.md#능력치와-기술-정의)

### 기술명 리소스

언어별 카탈로그에서 `skill.{id}.name`과 `skill.{id}.description`을 사용한다. 분할 구성에서는 `resources/locales/{code}/skills.json`, 1장 샘플의 단일 파일 구성에서는 `resources/locales/{code}.json`에 둔다. 설명의 `{cost}`, `{range}`, `{power}`는 `combat.json`에서 읽은 수치로 치환한다. [상태 화면과 전투 메뉴의 이름 조회](battle_system.md#기술명-json-연동)

## 게임별 저장 설정

`resources/config/save_config.json`은 `gameId`와 `slots`를 양의 정수로 지정한다. 설정 파일이 없으면 게임 ID 1과 슬롯 3개를 사용한다. 서로 다른 게임은 별도 ID를 지정하고, 같은 게임의 업데이트에서는 ID를 유지한다.

프로젝트 루트에서 `resources/`와 `saves/`는 같은 단계에 둔다. 예를 들어 게임 ID 1의 첫 슬롯은 `saves/1/slot-01.json`, 백업은 `saves/1/slot-01.json.bak`이다. 개인 저장 파일은 Git과 배포용 리소스 묶음에서 제외한다. [이전 및 복구 동작](code.md#저장과-불러오기)

## 언어 리소스

`resources/locales/languages.json`의 `default`에 기본 언어 코드를 지정한다. `languages`의 각 항목은 `code`, 언어 선택 화면에 표시할 `name`, `dialogueFolder`를 가진다. 새 언어를 추가할 때 이 목록에 등록하고 `locales/{code}/`의 번역 파일과 `dialogues/{dialogueFolder}/`의 대화 세트를 준비한다. 현재 기본 언어는 `ko`다.

언어 폴더 바로 아래의 모든 JSON 파일을 파일명 순으로 합친다. 파일은 UTF-8, `version` 1, `strings` 객체를 사용한다. 선택 항목 `font`에는 `resources/fonts/`에 있는 TTF 또는 OTF 파일명을 지정한다. 한 언어에 서로 다른 글꼴을 중복 지정할 수 없다.

```json
{
  "version": 1,
  "strings": {
    "skill.fireball.name": "화염구",
    "skill.fireball.description": "MP {cost}를 소모해 {range}칸 이내의 적 하나에게 마법 피해를 줍니다."
  }
}
```

| 파일 | 용도 및 키 예시 |
|---|---|
| `common.json` | 공통 버튼, 키 이름, 미리보기 표시 |
| `ui.json` | 필드 메뉴와 상태 화면 등 `ui.menu.title` |
| `system.json` | 게임 제목, 저장 슬롯, 환경 설정 |
| `battle.json` | 전투 명령과 상태 설명 |
| `skills.json` | 일반 공격 및 기술의 이름과 설명 |
| `characters.json` | `character.00000001.name` |
| `classes.json` | `class.warrior.name`, `stat.agi.name` |
| `items.json` | 소지품과 장비의 `item.{id}.name`, `item.{id}.description` 및 수첩의 `journal.{id}.title`, `journal.{id}.body` |
| `maps.json` | `map.{chapter}.{y}_{x}`로 필드, 메뉴, 저장 목록에서 같은 지역명을 조회 |

- 표시 문구는 번역 카탈로그에서 관리한다. 캐릭터 색인과 정의의 `name`에는 같은 번역 키를 쓴다. 맵 헤더와 UI의 이름·라벨에도 키를 기록한다.
- 번역할 때 `{name}`, `{current}` 등의 토큰과 각 토큰의 개수를 보존한다. 순서는 바꿀 수 있다. 빈 문구나 토큰 불일치는 해당 항목을 제외하고 기본 언어를 조회한다. 기본 언어에도 없으면 키를 표시하고 로그를 남긴다. 같은 언어의 중복 키나 잘못된 JSON은 카탈로그 로드를 거절한다.
- `resources/config/user_settings.json`은 버전 1에서 선택 언어(`language`), 배경 밝기 ID(`shade`), 전체화면 여부(`fullscreen`, 불리언)를 저장한다. 밝기가 없거나 지원하지 않는 값이면 UI 설정의 기본값을 사용한다. 전체화면 여부가 없으면 창 모드로 시작한다. 선택한 카탈로그를 읽거나 설정을 저장하지 못하면 이전 언어를 유지한다. 대화는 각 언어의 폴더에서 동일한 세트 ID와 노드 ID를 사용하고 누락된 세트는 기본 언어에서 읽는다.
- `resources/`는 Git 제외 경로다. 새 체크아웃과 배포에는 갱신된 UI, 맵, 캐릭터, 언어 파일을 함께 포함한다.

## 시작 화면

`resources/ui/title.png`와 필드 메뉴가 있으면 게임에서 첫 사건을 진행하기 전에 시작 화면을 연다. 배경은 가로세로 비율을 유지하며 1768×1000 영역에 맞춘다. 배경이 없으면 필드에서 바로 시작한다. `title_scene.json`이 없으면 정지 배경과 버튼만 표시한다.

움직이는 화면은 `resources/ui/`에 다음 파일을 함께 둔다. 로고와 버튼을 위해 화면 왼쪽 40%의 위쪽 77%를 비워 둔다.

| 파일 | 내용 |
|---|---|
| `title.png` | 풍경만 그린 배경 |
| `title_actor.png` | 배경과 크기 및 좌표가 같은 투명 인물 레이어 |
| `title_blink_half.png`, `title_blink_closed.png` | `blink`를 설정했을 때 필요한 반쯤 감은 눈과 감은 눈 그림 |
| `title_logo_{언어 코드}.png` | 선택 사항인 투명 로고. 1장에는 같은 크기의 `title_logo_ko.png`와 `title_logo_en.png`를 함께 배포한다. 파일이 없는 언어에서는 `ui.title.name`을 글꼴로 그린다. |
| `title_scene.json` | `version`이 1인 설정. 좌표와 길이는 원본 그림의 픽셀 단위다. |

### 시작 화면 애니메이션

[실행용 설정](../resources/ui/title_scene.json)은 시작 화면을 열 때 한 번 읽는다. 값을 바꾼 뒤 게임을 다시 실행한다. 1장을 재설치할 때도 변경을 유지하려면 [설치 원본](../chapter1/title_scene.json)에 같은 값을 반영한다.

- `periodSeconds`는 전체 동작이 한 번 반복되는 시간이다. 초 단위의 양수이며 소수도 허용한다. 생략한 기존 파일에는 8초를 적용한다. 주기가 짧을수록 같은 동작이 더 빠르게 반복된다.
- `star.enabled`는 별 표시 여부다. `false`로 설정하거나 `star` 항목 전체를 생략하면 별, 주변 빛과 입자, 손에 더하는 반사광을 그리지 않는다. 배경과 인물 이미지, 로고와 메뉴에 그려진 장식은 유지한다.
- `star`가 있고 `enabled`를 생략하면 기존 파일처럼 별을 표시한다. 표시할 때만 `center`와 `reflection`에 별 중심과 반사광의 [x, y] 좌표, `radius`에 양수인 반지름, `bob`에 0 이상인 상하 진폭을 지정한다. 별은 한 주기에 두 번 오르내린다.
- `wind`는 움직이는 부분의 배열이다. 생략하면 바람 효과를 쓰지 않는다. 각 항목의 `box`는 [왼쪽, 위, 오른쪽, 아래] 범위다. `anchor`와 `tip`은 서로 다른 시작점과 끝점으로 각각 [x, y]를 쓴다. `bend`는 옆으로 휘는 크기, `depth`는 앞뒤 깊이, `delay`는 라디안 단위의 위상차다.
- `blink`는 선택 사항이다. 사용 시 `phases`와 `starts` 중 하나만 지정한다. `phases`는 한 주기에서의 시작 비율(0 이상 1 미만)이다. 예를 들어 `[0.2, 0.785]`는 8초 주기에서 1.6초와 6.28초, 4초 주기에서 0.8초와 3.14초에 눈을 깜빡인다. 기존 `starts`는 초 단위(0 이상 `periodSeconds` 미만)이며 주기를 바꿔도 시작 시각이 고정된다. `eyes`는 두 표정 파일에서 가져올 [왼쪽, 위, 오른쪽, 아래] 영역 목록이다. 각 영역은 너비와 높이가 각각 12픽셀 이상이어야 하고 바깥 5픽셀은 원래 얼굴과 자연스럽게 섞인다. 눈 주변의 위치를 원본과 일치시킨다.
- `breathing`은 선택 사항이다. `shoulders`는 화면 왼쪽에서 오른쪽 순서로 놓인 어깨 두 지점의 [x, y] 좌표 목록이다. `radius`는 가로와 세로 방향으로 움직임이 점차 줄어드는 거리다. `rise`는 어깨가 올라가는 최대 높이다.

다음 예시는 별을 끄고 4초마다 반복하는 설정이다. 기존 파일의 `wind`, `breathing`, `blink`를 유지하려면 `periodSeconds`와 `star.enabled` 값만 바꾼다.

```json
{
  "version": 1,
  "periodSeconds": 4,
  "star": { "enabled": false },
  "breathing": {
    "shoulders": [[1156, 487], [1361, 511]],
    "radius": [112, 173],
    "rise": 5.5
  }
}
```

### 시작 화면 문구

- 언어별 카탈로그에 `ui.title.name`, `ui.title.newGame`, `ui.title.quit`, `ui.title.noRecord`, `ui.title.loadFailed`를 등록한다. 불러오기는 `ui.saveLoad.labels.load`, 환경 설정은 `ui.menu.settings`를 공유한다.
- 화면 모드에는 `ui.settings.display`, `ui.settings.windowed`, `ui.settings.fullscreen`을 사용한다. 전환 또는 저장에 실패하면 각각 `ui.settings.displayError`, `ui.settings.saveError`를 표시한다.

[루나 그림과 생성 프롬프트](title_screen.md) · [시작 화면 동작](code.md#시작-화면)

## 필드 메뉴 리소스

| 파일 | 역할 |
|---|---|
| `resources/ui/ui_config.json` | UI 진입점. 캔버스, 글꼴, 색상, 9분할 프레임, 아이콘, 입력, 음원, 미리보기 설정 |
| `battle_ui.json` | 전장 표시와 전투 HUD의 디자인. `ui_config.json`의 `battleHud.style`에서 파일 지정 |
| `field_menu.json` | 제목, 앵커와 폭, 행 높이, 그룹 간격, 위치 표시, 항목 순서·활성 여부·단축키, 필드 스타일 경로 |
| `field_ui.json` | 탐색 중 지역명과 메뉴 버튼, 대화창, 필드 메뉴 및 상세 화면의 디자인 |
| `inventory.json`, `equipment.json`, `journal.json` | 탭, 목록과 설명 배치, 사용·착용·빈 상태 문구 |
| `status.json` | 파티 목록과 멤버 상세, 초상화 크롭, 게이지, 능력치 라벨과 순서 |
| `save_load.json`, `settings.json` | 저장·불러오기 확인, 단축키 표시 및 배경 어둡기 옵션 |
| `samples/field_preview.json` | 미리보기 전용 캐릭터·소지품·장비·수첩. `preview.enabled` 기본값은 `false` |

- UI 파일은 `resources/ui/` 기준 상대 경로, UTF-8, 버전 1을 사용한다. 시작 시 로드해 에셋을 캐시하고 폴더 밖 경로, 잘못된 크기·프레임·아이콘 영역, 중복 ID, 잘못된 색상 참조를 검사한다. 필수 설정이 없으면 메뉴를 비활성화하고, 선택 아이콘·음원이 없으면 텍스트·무음으로 처리한다.
- 색상은 `#RRGGBB` 또는 `#RRGGBBAA`다. 프레임 PNG는 투명 중앙과 `slice` 경계를 사용하고, `pattern`은 `frames/grain.png`를 반복한다. 아이콘 및 초상화 크롭은 `[x, y, width, height]` 픽셀 단위다. 크롭이 프레임을 벗어나면 프레임 전체를 사용한다. 공용 글꼴은 필요하면 대화 글꼴로 대체한다.
- 화면 전용 키는 `field_menu.items[].shortcut`에 둔다. 키 충돌 시 기존 게임 바인딩을 유지하고 충돌한 메뉴 키만 비활성화한다. `audio.enabled`는 열기·이동·확정·복귀 음원과 0~100 음량을 사용한다. `labels`의 중괄호 토큰은 실제 값으로 치환한다.
- [왼쪽 필드 메뉴 시안](field_ui/menu.png) · [소지품 창 시안](field_ui/inventory.png)

`field_ui.json`과 `battle_ui.json`에서 녹색 보석 두 종류를 독립적으로 설정한다. 기본값은 둘 다 `false`다.

- `gem.showCorners`는 필드 창·대화창과 전투 상태 카드 모서리의 보석을 제어한다.
- `gem.showAccent`는 필드의 지역명 나침반 중앙, 메뉴 선택 행과 구분선, 로딩 표시를 제어한다. 금색 장식은 유지된다.
- `gem.visible`을 끄면 해당 화면의 보석을 색상과 관계없이 모두 숨긴다.

### 게임별 필드 UI 리소스

`resources/ui/field_menu.json`의 `style`에 UI 폴더 기준 상대 경로를 지정한다. 생략하면 `field_ui.json`을 찾는다. 버전 1의 UTF-8 JSON이며 게임을 시작할 때 읽는다. 색은 `#RRGGBB`, `#RRGGBBAA` 또는 `ui_config.json`에 등록한 색상 이름으로 지정한다. 사용자 설정을 저장해도 디자인 파일은 유지된다.

| 바꿀 부분 | 설정 |
|---|---|
| 탐색 화면 | `hud.showLocation`과 `hud.showMenu`로 양쪽 표시를 각각 켠다. `margin`, `height`, `padding`, `menuWidth`, `maxLocationWidth`, `cut`은 UI 캔버스 단위다. 메뉴 버튼을 숨겨도 키보드로 열 수 있다. |
| 왼쪽 메뉴 | `field_menu.json`의 `left`, `width`, `rowHeight`, `groupGap`으로 배치한다. `rowHeight`를 생략하면 공통 행 높이를 쓴다. `showLocation`은 메뉴 하단의 지역명만 제어한다. |
| 창과 선택 표시 | `window`, `button`, `selected`, `key`, `inset`에서 `top`, `bottom`, `trim`, `stroke`, `cut`을 지정한다. `selectedText`는 선택 글자색이다. `usePanelTextures`를 켜면 메뉴 창과 버튼은 공용 9분할 텍스처와 `onSelect`를 쓴다. |
| 장식과 상태 | `gem`, `cornerRadius`, `starRadius`, `rule`은 보석, 모서리 장식 크기, 별 크기, 구분선 색이다. 상태 게이지의 기본색은 `status.json`의 항목별 `color`, 아래쪽 명암과 윗줄은 `gaugeBottom`과 `gaugeHighlight`로 정한다. |
| 메뉴 아이콘 | `icons` 아래에 메뉴 항목의 `icon`과 같은 키를 둔다. `viewBox`는 정사각형 한 변, `paths`는 경로별 좌표 배열, `stroke`는 선 두께다. `sprite`를 지정하면 공용 아이콘을 먼저 쓴다. 경로와 스프라이트가 없으면 기존 아이콘 시트를 쓴다. |
| 대화 | `dialogue.showSpeaker`는 화자 이름표를 제어한다. `heightTiles`, `gapTiles`, `paddingTiles`, `textTiles`는 타일 크기를 기준으로 계산한다. `nameScale`과 `markerScale`은 본문 글자 크기 대비 비율이다. |

### 게임별 전투 UI 리소스

전투 UI를 바꿀 때는 `resources/ui/ui_config.json`과 `resources/ui/battle_ui.json`을 함께 복사한다. 공용 폰트·아이콘·프레임을 포함한 `resources/ui/` 폴더를 기준으로 경로를 해석한다. 이 저장소의 `resources/`는 Git 추적에서 제외되므로 게임을 배포할 때 리소스도 따로 포함한다.

- `ui_config.json`의 `battleHud`에서 패널·버튼 크기, 여백, 간격을 정한다. `style`은 UI 폴더 안의 상대 경로다. 예를 들어 `themes/winter.json`으로 바꾸면 그 파일을 읽는다. 생략하면 `battle_ui.json`을 찾는다.
- 스타일 파일은 UTF-8 JSON이며 `version`은 1이다. 게임 시작 때 한 번 읽고, 변경 후 재시작하면 반영한다. 사용자 환경설정 메뉴와 `user_settings.json`은 이 파일을 읽거나 덮어쓰지 않는다.
- 색상은 `#RRGGBB`, `#RRGGBBAA` 또는 `ui_config.json`의 `colors` 키를 쓴다. 마지막 두 자리는 투명도이며 `00`은 투명, `FF`는 불투명이다. 좌표 보정값은 `[x, y]`로, 양수는 오른쪽과 아래쪽으로 이동한다.

| 바꿀 부분 | 스타일 파일의 키 | 적용 방법 |
|---|---|---|
| 유닛 머리 위 체력과 선택 화살표 | `unitHp`, `arrow` | `widthRatio`는 타일 폭 기준이다. `offset`은 전장 좌표 단위다. 화살표의 기준은 HP 막대 상단 중앙이며 `layers` 순서대로 그린다. 각각 `visible`로 표시 여부를 정한다. |
| 격자, 이동·공격 범위, 마름모 커서 | `tiles` | `cursorAlly`와 `cursorEnemy`가 아군·적군 포커스다. `fill`은 내부색, `outline`은 선 색, `thickness`는 두께다. 음수는 안쪽, 양수는 바깥쪽 선이다. |
| 패널 위치와 장식 | `layout`, `frame`, `gem`, `phase` | HUD 캔버스 단위로 배치한다. `phase`는 전투 종료 시 승패 표시에서만 사용한다. `actorOffset`, `targetOffset`, `commandOffset` 등은 기본 위치에 더한다. 마우스 클릭 영역도 같은 배치를 쓴다. |
| 초상화와 이름 | `card`, `actor`, `target` | `actor`는 선택 유닛, `target`은 대상이다. `titleAbovePortrait`가 참이면 이름을 초상화 위에 왼쪽 정렬한다. `titleOffset`으로 조정한다. |
| 자원과 상태 | `gauge`, `status`, `tooltip` | 게이지 색상, 높이, 수치 구분자, 상태 아이콘 크기와 툴팁 간격을 바꾼다. 자원명은 상태 화면의 번역 키 `ui.status.gauges.*`를 공유한다. |
| 명령·안내·기술 | `command`, `context`, `hint`, `skills` | 버튼 글꼴 크기, 선택 테두리, 안내 배경, 단축키 위치와 기술 목록 행 수 등을 조정한다. |
| 명령·상태 아이콘 | `icons` | `attack`, `skill`, `defend`는 명령 버튼, `wait`, `cover`는 상태 표시다. |

초상화의 `animation`은 캐릭터의 동작 이름이며 기본은 `battle_idle`이다. `direction`은 `up`, `down`, `left`, `right` 중 하나다. `frameIndex`는 0부터 시작한다. 전투용 `crop`은 한 프레임에 대한 `[x, y, 너비, 높이]` 비율이다. 예를 들어 `[0.125, 0, 0.75, 0.75]`는 좌우를 각각 12.5% 자르고 위쪽 75%를 쓴다.

아이콘의 `viewBox`는 정사각형 좌표계의 한 변 길이다. `paths`는 점을 순서대로 잇는 경로들의 배열이다. `stroke`가 양수면 선을 그리고 0이면 볼록 다각형을 채운다. 공용 이미지로 교체하려면 해당 아이콘에 `"sprite": "equipment"`처럼 `ui_config.json`의 `icons.regions`에 등록된 키를 넣는다. 유효한 이미지가 우선하며, 이미지가 없으면 경로를 쓴다.

예를 들어 기존 파일에서 `tiles.move.fill`을 `"#55A0FF80"`으로 바꾸면 이동 칸이 반투명 파란색으로 바뀐다. `actor.titleOffset`을 `[8, -3]`으로 바꾸면 이름과 상태 표시가 오른쪽 8, 위쪽 3만큼 이동한다.

잘못된 설정값은 로그에 기록하고 해당 항목의 기본값을 유지한다. 파일을 읽지 못하거나 버전이 맞지 않으면 기본 배치와 색상을 쓴다. 아이콘 경로가 없으면 명령은 글자로 표시하고, 화살표 레이어가 없으면 화살표를 그리지 않는다.

<a id="party-status-assets"></a>
### 상태 화면 리소스

- 이름과 초상화는 캐릭터 에셋을 참조하고, 병과는 `classId`의 표시명으로 출력한다.
- [파티 목록 확정 시안](field_ui/party-status.png)과 [상세 기술 탭 시안](field_ui/party-status-skills.png)은 구현 참고 이미지다. 미라와 테오는 레이아웃용 예시다. 실행 시 실제 파티와 필드 화면을 그린다.

<a id="forge-workflow"></a>
## 에셋 제작과 등록

- 활성 게임 에셋을 기준으로 팔레트, 광원, 아이소메트릭 실루엣과 픽셀 밀도를 맞춘다. 마스터에서 프레임을 자르고 투명 배경·발 정렬·이음매를 확인한 뒤 승인된 결과를 등록한다. 교체 전 원본은 `resources/backup/`에 두고 활성 로더 검색 대상에서 제외한다.
- Forge 작업은 `tools/forge/jobs/`의 JSON과 `run_job.py`를 사용한다. 먼저 `--dry-run`으로 입력·출력 경로와 시드를 확인한다. 후보는 `tools/forge/out/`에 둔다. 승인 후 필요한 에셋과 JSON만 반영한다.
- 캐릭터용 로컬 diffusers API는 7861 포트를 사용한다. Forge WebUI의 일반 API는 7860이다. 서버 시작, 모델 파일과 실행 예시는 [캐릭터 API README](../tools/forge/diffusers_api/README.md)를 따른다.

## 스토리 문서

[전체 설정](../story/story.md) · [제1장 대본과 진행표](../story/chapter1_story.md) · [이벤트 원본](../chapter1/scenario.py) · [적용과 검사](../chapter1/README.md)

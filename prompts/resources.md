# 리소스 규격과 제작 기준

[개발 원칙](principles.md) · [코드 동작과 검증](code.md) · [이미지 제작](#이미지-제작) · [필드](#필드와-오브젝트) · [사건](#챕터-사건) · [전투](#파티와-전투) · [화면](#언어와-화면) · [캐릭터](#캐릭터-제작) · [1장](#1장-제작과-확인)

게임 데이터 경로는 `resources/` 기준이다. **`resources/` 전체는 Git 추적 대상에서 제외된다.** 배포할 때 실행 파일과 함께 게임 데이터·번역·이미지·음원을 준비한다. `prompts/`의 시안은 제작 참고용이고, 개인 저장 기록은 배포에서 제외한다.

## 이미지 제작

캐릭터, 오브젝트, 타일, UI 등 게임에 필요한 이미지는 **Codex가 내장 이미지 생성 도구(`image_gen`)로 직접 생성하고 수정한다.** 로컬 이미지 생성 서버나 외부 생성 API는 사용하지 않는다.

기존 원화와 게임 화면을 참고해 픽셀 밀도·광원·팔레트를 맞춘다. 교체 전 원본은 `resources/backup/`에 보관하고, 적용할 때는 이미지 크기와 투명 배경, 발 위치와 시트 배열을 확인한다.

## 설정과 저장

| 파일 | 핵심 항목 |
|---|---|
| `config/game_config.json` | `startMap`의 챕터와 월드 좌표, `character.id`와 속도, `cameraZoom`(기본 1, 휠 한 칸당 0.2, 범위 0.2~4, 야외에서 변경하면 저장), `occlusion.alpha`·`fadeSpeed`, `battleRadius`, `debugMode` |
| `config/start_member.json` | `members`가 시작 편성과 표시 순서다. 첫 ID는 `character.id`와 같아야 한다. |
| `config/combat.json` | 진영 기본값, 캐릭터별 전투 설정, 기술 정의 |
| `config/save_config.json` | 양의 정수 `gameId`와 `slots`. 파일이 없으면 1과 3을 사용한다. 게임마다 ID를 구분하고 같은 게임의 업데이트에서는 유지한다. |
| `config/user_settings.json` | 버전 1. `language`, 배경 밝기 `shade`, 전체화면 여부 `fullscreen`을 저장한다. |

`saves/`는 프로젝트 루트에서 `resources/`와 나란히 둔다. 1장은 `gameId=102`, 슬롯 3개다. 첫 슬롯은 `saves/102/slot-01.json`, 백업은 같은 이름 뒤에 `.bak`을 붙인다. [저장과 복원](code.md#사건과-저장)

## 필드와 오브젝트

맵 설정은 `maps/map_info.json`의 `globalConfig`에서 읽는다. 챕터 파일은 `maps/world/chapter{n}/`에 둔다. **맵 파일명은 `y_x`, 사건 좌표는 `[x, y]` 순서**이며 좌표는 0부터 센다.

- `y_x.map`은 `kind-world`, `name`, `width`, `height` 헤더와 단독 `-` 줄 다음에 타일 ID를 하이픈으로 구분해 쓴다. `elevation/y_x.elevation`은 `kind-elevation` 헤더를 쓰고 원본 맵과 같은 크기로 0~255 정수를 채운다. 없으면 높이는 0이다.
- `tiles/{id}/info.json`에는 `id`, `name`, 상대 경로 `image`, `canEnter`를 둔다. ID는 앞의 0까지 폴더명과 일치시킨다. 진입 가능 타일의 `movementEdges`는 `north/east/south/west` 중 중복 없이 지정하고 생략하면 모두 열린다. 진입 불가 타일에는 넣지 않는다. 경사면의 맞닿은 변은 양쪽을 연다.
- `tileSize`는 타일의 기준 폭인 128px이다. 일반 타일은 128×64px, 높은 경사 타일은 128×118px다. 창과 대화창의 크기를 계산할 때는 타일 높이인 64px를 한 단위로 쓴다. 절벽 띠는 정사각형 패널 8개를 가로로 붙인 768×96px다.
- `objects/{id}/info.json`에 `id`, `name`, `image`, `size`, 기준 픽셀 `anchor`, 칸 기준 `sortAnchor`, `collision`, `isOcclusion`을 둔다. 충돌은 폭만큼의 문자열을 높이만큼 쌓고 `0`은 통과, `1`은 차단으로 쓴다. `object_placements.json`에서 맵별 `instanceId`, `objectId`, 점유 영역 좌상단 `position`을 정한다.
- 오브젝트 본체·마당·분할 이미지와 전투 소품은 필드 타일과 같은 배율로 제작한다. 현재 배율은 1이며 `anchor`는 원본 이미지의 픽셀 좌표다.
- `renderParts`의 각 파트는 고유 `name`, `image`, 공통 `anchor`, 점유 범위 안의 `sortAnchor`와 `isOcclusion`을 갖는다. 원본 캔버스와 배치 발을 공유하며 충돌은 본체에만 둔다. 지붕과 벽을 합치면 원본과 같아야 한다. `groundImage`는 충돌·가림에서 제외한다.

## 인물과 대화

- `characters/character_info.json`은 전역 프레임 설정과 `id/name/definition` 색인이다. 각 `character.json`에 기본 상태·방향, `anchor`, `collisionRadius`, 상태·방향별 `animations`를 둔다. 색인과 정의는 같은 이름 키를 쓴다.
- 챕터의 `character_placements.json`에 `playerStart`의 착지 칸·방향과 맵별 `actors`를 둔다. NPC는 `instanceId`, `characterId`, `position`, 방향, 상태, 충돌·활성 여부, 상호작용과 대화 세트를 지정한다.
- `move`는 양수 `speed`와 `route` 또는 `radius` 중 하나를 쓴다. 경로는 최초 위치 기준 (0, 0)에서 시작해 한 칸씩 잇고 반복 시 끝과 처음도 인접시킨다. 반경은 최초 위치부터의 맨해튼 거리다. `move`가 없거나 반경이 0이면 정지한다.
- 일반 대화는 `dialogues/{dialogueFolder}/{dialogueSetId}/` 아래 `flow.json`과 다섯 자리 숫자 이름의 UTF-8 대사 파일을 쓴다. `start`와 `next`는 실제 노드를 가리켜야 한다. 각 대화는 `end`에 도달하고 다음 대화는 해당 노드의 `next` 또는 시작점에서 재개한다.

## 챕터 사건

챕터의 선택 파일 `story.json`은 버전 1이다. `events`를 실행 우선순위대로 둔다. 각 사건에 고유 `id`와 `map`을 넣고 `after`가 모두 충족되고 `until`이 하나도 충족되지 않으면 연다. 완료한 사건 ID가 플래그가 된다.

| `trigger` | 필요한 정보와 제약 |
|---|---|
| `interact` | 기본값. `at`과 `label`을 지정한다. `actor`는 인물 ID, `hit`은 투영점 기준 확대 전 픽셀 `[왼쪽, 위, 너비, 높이]`다. |
| `area` / `auto` | 각각 `at`에서 한 칸 이내 접근 또는 맵·조건 충족 시 실행한다. `area`에는 `label`도 필요하다. 두 방식 모두 반복할 수 없다. |
| `boundary` | `explicitExits: true`에서 `repeat: true`, 가장자리 `at`, 맞은편 같은 행·열의 `to.map`과 `to.at`을 지정한다. `wholeEdge: true`는 두 기준점이 정한 변의 통행 가능한 모든 쌍을 연다. 인물·클릭 영역·대사·전투·효과음은 제외한다. |
| `door` | `repeat: true`, `at`, `label`, `hit`, `to`, `facing`이 필요하다. `facing`은 통과·도착 방향이다. `sound`는 선택 사항이며 인물·대사·전투는 제외한다. |

- 마을 집 10채의 현관 입장은 `doorOpen`(door_open.wav), 퇴장은 `doorClose`(door_close.wav)로 구분한다. 계단 이동과 층 전환은 무음이다. 계단 이벤트에는 `stairs.stepSound`와 `sound`를 지정하지 않는다. WAV 원본은 `chapter1/interiors/`, 게임에서 읽는 경로는 `resources/ui/sounds/`이다.
- `focus.object`에 해당 맵의 오브젝트 ID를 지정하면 마우스를 올렸을 때 불투명한 부분의 바깥에 금빛 테두리가 생긴다. 분할 건물은 `focus.part`로 대상 파트를 지정한다. 문이나 벽 장식처럼 그림에 포함된 부분은 `focus.path`에 원본 이미지 왼쪽 위 기준의 확대 전 좌표 `[x, y]`를 3개 이상 순서대로 넣는다. 이 윤곽은 클릭과 이동 판정에 영향을 주지 않는다.
- `door`에서 `hitPolygon`을 쓰면 클릭 영역을 `hit` 사각형 안의 볼록다각형으로 좁힐 수 있다. 문턱 투영점 기준으로 확대 전 픽셀 `[x, y]`를 화면상 시계 방향으로 3개 이상 나열한다. 마지막에 시작점을 반복하지 않는다.
- 왕복 이동은 양방향을 등록한다. `repeat`는 이동·재대화·전투 회상에 쓰며 이력, 보상, 합류, 목표 변경을 남기지 않는다.
- `lines`는 `text`와 선택 `speaker` 번역 키, `when/unless` 조건, `effect`를 담는다. `objective`는 목표 키, `item`은 단서 ID다. `disguise`는 해당 인물의 첫 대사 전까지 표시할 `maps/interiors/` 기준 시트와 `frames/fps`를 받는다.
- `scenes`는 `map`과 `when/unless` 조건에 따라 RGBA `tint`, 통행을 막지 않는 `actors`, 배치된 실내 배경 `backdrop`을 지정한다. 실내에서도 맵과 오브젝트 충돌은 유지한다.
- `companions.members`는 시작 파티와 같은 형식이다. `join`으로 임시 합류하고 `invite`와 두 `options`로 동행을 묻는다. 선택은 `{id}.yes` 또는 `{id}.no`로 남긴다. `depart`는 약속한 임시 동료만 남기고 `rest`는 파티의 HP·MP를 채운다.
- `battle`은 `battles`의 키다. `arena`와 참가 순서대로 `allies/enemies`를 지정한다. `zoom`은 0.5~3, `victory`는 승리 대사, `replay`는 회상에 쓴다. 양 진영 인원은 각 시작 칸 수 이하여야 한다.
- 첫 행동을 지정하는 `opening`에는 `actor`, `skill`, `hint`와 선택 대사 `cast/afterCast`를 둔다. 첫 행동자가 처음부터 쓸 수 있는 기술이어야 한다. `replacement`는 원래 기술과 대상 진영이 같고 사거리가 짧아지지 않으며 비용이 늘지 않는 다른 기술이어야 한다.

## 파티와 전투

- 파티 멤버는 문자열 ID 또는 `id`, `classId`, `stats`, `resources`, `skills`를 가진 객체다. 능력치는 `str/agi/vit/end/int/wil`이다. `resources.hp`와 `resources.mp`에 `current`와 `max`, MP에는 `regenPerTurn`도 지정한다. HP 최대치는 양수, MP 최대치와 회복량은 0 이상이다. 현재치는 0부터 최대치까지다.
- `combat.json` 버전 1에서 `characters.{id}`가 `defaults.ally/enemy`보다 우선한다. 민첩은 파티의 `stats.agi`를 먼저 쓴다. `basicAttack`에는 `strike` 또는 `spell` 기술 ID를 넣는다. 보유 `skills`는 표시 순서대로 쓰며 빈 목록은 허용하고 중복·미등록 ID는 거부한다.
- `skills.{id}`의 필수값은 `effect`, MP 비용 `cost`(0 이상), `range`(1 이상)다. `primary`는 최대 하나로 기본값은 `none`이다. `power`와 `canAttackAfterMove`의 기본값은 각각 0과 `true`다. `projectile`은 `fire` 또는 `star`를 쓴다.
- `heal`은 최대 HP까지 회복하고 `cover`는 인접 아군을 엄호한다. `empower/expose`는 각각 다음 공격·받는 피해에 위력을 더한다. `haste/slow`는 대상의 행동 종료까지 이동력을 보정한다. 같은 보정은 마지막 값으로 교체한다.
- 고정 전장은 `battles/map_pool.json` 버전 1에 풀과 맵을 등록한다. `battles/maps/{id}/map.json` 버전 2에는 크기, 타일, 차단 칸, 이동 비용, 높이·경사, `playerSpawns/enemySpawns`를 둔다. 시작 칸은 통행 가능한 서로 다른 칸으로 잡고 `requireSpawnConnectivity`에 따라 연결성을 검사한다. [전투 동작](code.md#전투)

## 언어와 화면

`locales/languages.json`에 `default`와 언어별 `code/name/dialogueFolder`를 등록한다. 현재 기본 언어는 `ko`다. `locales/{code}/` 바로 아래 JSON을 파일명 순으로 합치며 단일 `locales/{code}.json`도 지원한다.

- 번역 파일은 UTF-8, 버전 1, `strings` 객체와 선택 `font`(`fonts/`의 TTF·OTF)를 쓴다. 중복 키, 잘못된 JSON, 한 언어 안의 서로 다른 글꼴 지정은 허용하지 않는다.
- `character.{id}.name`, `map.{chapter}.{y}_{x}`, `skill.{id}.name`과 `.description`처럼 표시 문구를 키로 관리한다. `{cost}`·`{range}`·`{power}` 등 토큰 종류와 개수를 보존한다. 누락·빈 문구·토큰 오류는 기본 언어로 대체하고, 기본값도 없으면 키를 표시하고 로그를 남긴다.

### 필드 메뉴와 전투 HUD

`ui/` 안에서 상대 경로를 사용한다. 기본 시안은 차콜 바탕에 금색 테두리다. 색은 `#RRGGBB`, `#RRGGBBAA` 또는 공용 색상 키로 지정한다. 설정은 시작 시 읽으며 변경 후 재실행한다.

| 파일 | 조정할 내용 |
|---|---|
| `ui_config.json` | 1768×1000 캔버스, 글꼴·색상, 9분할 프레임, 아이콘, 음원, `fieldMenu`와 `battleHud`. `preview.enabled` 기본값은 `false`다. |
| `field_menu.json` → `field_ui.json` | 항목 순서·활성 여부·단축키·간격, `style`이 가리키는 탐색 HUD·대화창·선택 표시·장식. 키 충돌 시 기존 조작을 우선한다. |
| `inventory.json`, `equipment.json`, `journal.json` | 탭, 목록, 설명과 확인 문구. 저장·설정은 `save_load.json`과 `settings.json`에서 정한다. |
| `status.json` | 파티 행·상세 탭·게이지·초상화. 필드 크롭은 픽셀 `[x, y, 너비, 높이]`다. 현재 1장은 HP와 MP를 표시한다. |
| `battle_ui.json` | `battleHud.style`로 연결한다. `tiles`, `unitHp`, `arrow`, `layout`, `actor/target`, `gauge`, `command`, `skills`, `tooltip`을 설정한다. 전투 초상화 크롭은 한 프레임에 대한 비율이다. |

`gem.showCorners`와 `gem.showAccent`는 기본으로 끄며 `gem.visible`을 끄면 보석 전체를 숨긴다. 필수 설정이 없으면 메뉴를 비활성화한다. 선택 아이콘과 음원은 누락돼도 텍스트와 무음으로 조작할 수 있어야 한다.

[메뉴](field_ui/menu.png) · [소지품](field_ui/inventory.png) · [파티 목록](field_ui/party-status.png) · [기술 상세](field_ui/party-status-skills.png) · [이전 상태 시안](field_ui/status.png)

### 시작 화면

- `ui/title.png`와 필드 메뉴가 있으면 타이틀을 연다. 배경이 없으면 필드에서 시작하고 `title_scene.json`이 없으면 정지 배경을 쓴다. 로고와 버튼을 위해 왼쪽 40%의 위쪽 77%를 비워 둔다.
- 1장 타이틀 오른쪽에는 손 위 금빛 별을 바라보는 루나를 둔다. 풍경과 같은 캔버스에 투명 `title_actor.png`, 반쯤 감은 눈 `title_blink_half.png`, 감은 눈 `title_blink_closed.png`를 맞춘다. 별은 별도로 그린다.
- `title_logo_{code}.png`는 투명 PNG다. 한국어는 ‘별의 마녀 / 루나’, 영어는 ‘Luna, / the Star Witch’ 두 줄로 이름을 크게 쓴다. 해당 언어 로고가 없으면 `ui.title.name`을 그린다.
- `title_scene.json` 버전 1의 `periodSeconds`는 양수이며 기본 8초다. 1장은 한 주기에 별과 호흡이 두 번 반복된다. `star.enabled`를 끄거나 `star`를 빼면 별·입자·반사광이 함께 사라진다. 켤 때는 `center/reflection/radius/bob`을 둔다.
- `wind`는 영역·고정점·끝점과 휘어짐을, `breathing`은 양 어깨·반경·상승량을 지정한다. `blink.eyes`에 눈 영역을 맞추고 `phases`(주기 비율)와 `starts`(초) 중 하나로 시점을 정한다. 1장은 20%·78.5% 지점에서 각각 0.19초간 깜빡인다.

## 캐릭터 제작

`sprites/{동작}/front.png`와 `back.png`는 투명 PNG다. 같은 크기의 프레임을 간격 없이 가로로 잇는다. 정지 한 장은 `frames: 1`, `fps: 0`으로 정의할 수 있다. 앞은 화면 왼쪽 아래, 뒤는 왼쪽 위를 향하고 수평 반전으로 네 방향을 맞춘다. 각 방향에 `image/frames/fps/loop`를 두고 `frameAnchors`를 쓰면 프레임 수와 맞춘다.

기준 프레임은 `character_info.json`의 128×128px이다. `cameraZoom`이 1이면 원본 한 프레임을 설계 화면에 1:1로 그린다. 시트 폭을 `frames`로 나눈 한 프레임의 폭과 시트 높이는 기준 크기의 동일한 양의 정수 배여야 한다. 현재 캐릭터 18종은 모두 기준 크기를 쓴다. 루나·나루의 한 방향 대기 시트는 14464×128px, 4프레임 시트는 512×128px다. `anchor`, `frameAnchors`, `collisionRadius`, 상태창 크롭은 128×128 기준 픽셀로 적는다.

| 1장 인물 | 외형과 장비 | 시작 능력과 기술 |
|---|---|---|
| 루나 `00000001` | 은백색 단발, 푸른 눈, 별 핀이 달린 남색 리본, 푸른 망토, 닫힌 갈색 옆가방 | HP 40, MP 12, 민첩 14. 파이어볼에서 별똥별로 변경 |
| 나루 `00000121` | 바깥으로 뻗친 흰 단발, 호박색 눈, 붉은 리본, 청록 망토, 갈색 백팩 하나 | HP 42, MP 12, 민첩 10. 치유의 손길만 보유 |

두 사람은 작은 흰여우 귀와 꼬리 하나를 유지하고 손은 비운다. 루나의 새 원화는 `characters/00000001/sources/`의 `luna_field_128.png`와 `luna_battle_128.png`다. 필드 원화에는 꼬리를 따로 합성하고 전투 원화에는 꼬리가 포함된다. 나루와 다른 캐릭터·오브젝트·지면의 원화 및 생성 설정은 `sampleImages/world2x/`에 둔다. `danbi_*`는 이전 제작 자료다. 앞뒤 각 4개 동작에서 크기·색·발 위치와 반전 방향을 확인한다.

| 동작 | 프레임과 속도 | 발 앵커와 동작 기준 |
|---|---|---|
| `idle` | 113장, 14.4fps 반복 | (70, 124). 꼬리가 두 번 왕복한 뒤 정지한다. 이동 후 멈추면 처음부터 재생한다. |
| `walk` | 4장, 8fps 반복 | (64, 120). 양발을 번갈아 내딛고 반대쪽 팔을 내민다. |
| `battle_idle` | 4장, 4fps 반복 | (64, 120). 발을 고정하고 가볍게 호흡한다. |
| `battle_hurt` | 4장, 10fps 한 번 | (64, 120). 움찔 → 최대 반동 → 중심 회복 → 대기 복귀를 담는다. 수치·효과·쓰러짐은 넣지 않는다. |

**꼬리와 눈** — 0부터 세어 자세 0을 10프레임 유지하고 1~4 → 5~40 두 번 → 41~48 → 0을 19프레임 유지한다. 한 왕복은 2.5초, 전체 주기는 약 7.85초다. 뿌리를 고정하고 끝이 중간보다 약 2프레임 늦게 따라오게 한다. 앞에서는 몸 뒤로, 뒤에서는 허리 위로 지나가며 나루의 뿌리는 백팩 바로 아래에 둔다. 앞모습만 17~18·68·104번에 감은 눈, 19·69~70·105~106번에 반쯤 뜬 눈을 합성한다.

[앞 자세](danbi_idle_tail/frontKeys.png) · [뒤 자세](danbi_idle_tail/backKeys.png) · [꼬리 동작 미리보기](danbi_idle_tail/danbi_sway.gif)

마을 주민 시안은 128×128px 프레임에 최대 폭 112px, 높이 120px로 배치하고 위 여백을 6px로 둔다. 대기와 보행에서 발 높이가 일치하는지 확인한다.

## 1장 제작과 확인

**별의 마녀 루나 · 제1장 별을 주우러 가자!** [전체 이야기](../story/story.md) · [장면별 대본](../story/chapter1_story.md)

루나는 별의 돌에 닿은 뒤 불씨를 피울 수 없게 된다. 나루를 지키려는 순간 처음으로 황금색 별을 쏜다. 아래는 설치된 1장의 필수 진행 경로다.

| 사건 | 진행과 확인할 결과 |
|---|---|
| `wish` → `pack` | 샘물 언덕 집에서 루나 혼자 시작한다. 꽃창 골목 또는 빵집 광장을 지나 강가 나루터의 돌다리를 건넌다. 별바라기 언덕 파란 지붕 집에서 탁자 밑 꼬리를 조사한다. 첫 대사에 나루가 나타나며 합류와 지도 지급은 한 번뿐이다. |
| `uphill` → `creek` → `pine` → `ridge` | 물슬라임 둘을 물리치고 그을린 솔가지를 얻는다. 부러진 나무를 조사해 능선으로 향한다. |
| `stone` → `wake` → `spark` | 금빛 실이 루나의 손에 닿는다. 나루가 치료한 뒤 무늬가 사라진 돌을 손수건에 싸서 챙긴다. 차를 데우려 해도 불꽃이 나오지 않는다. |
| `fall` | 산늑대 둘과 싸운다. 두 전투 모두 루나가 이동 전 파이어볼을 고른다. 늑대전 첫 대상 확정 때 같은 슬롯이 별똥별로 바뀌며 승리해야 저장에 남는다. |
| `descent` → `tea` → `home` → `letter` | 하산 후 빵집 광장 스승의 집에서 등잔을 확인하고 소개장을 받는다. `wake`와 `letter`에서 두 사람의 HP·MP를 모두 회복한다. |
| `morning` → `road` | 다음 날 샘물 언덕에서 만나 강가 나루터 남쪽 길로 왕도를 향해 떠난다. 다음 목적지 ‘물안개 나루’를 표시하면 1장이 끝난다. |

- **전투 수치** — 세 기술 모두 MP 3이다. `fireball`은 사거리 3·위력 3으로 이동 전만 가능하다. `meteor`는 사거리 4·위력 8, `touch`는 사거리 3·HP 16 회복이며 둘 다 이동 후 사용 가능하다.
- **맵과 집** — 마을 네 구역과 별바라기 언덕은 각각 24×20칸이다. 이끼 지붕 집 아홉 채와 금색 별이 있는 파란 지붕 집 한 채를 구분한다. 실내 맵 좌표와 오브젝트 ID는 저장 호환을 위해 유지한다. 탁자와 흰 꼬리는 클릭 영역을 공유하고 꼬리는 24장·9fps로 반복한다.
- **실내 크기** — 소형은 7×7칸(나루·나무 조각가·약초꾼·양봉가), 중형은 8×8칸(루나·직조공·낚시꾼), 대형은 9×9칸(지도 할아버지·빵집·스승)이다. 13개 실내 배경 모두 1288×1016px 투명 캔버스를 써서 입장 시 같은 배율로 보인다. 화면과 저장 목록에는 크기·층수를 붙이지 않고 양쪽 층에 같은 집 이름을 쓴다. 중앙 러그는 유지하고 현관은 매트 없이 나무 계단만 둔다.
- **층 이동** — 루나·지도 할아버지·낚시꾼 집의 위층은 각각 `5_3.map`·`5_2.map`·`5_11.map`이다. 오른쪽 모서리(`houses.py`의 `stair_origin`)에 1층은 난간이 있는 2칸 계단(`00000154`·`00000158`, Y0~1), 2층은 난간 없는 1칸 입구(`00000159`, 128×64px, Y0)를 둔다. 1층 계단은 두 칸 모두 통과 가능하며 꼭대기 기준점은 `[164, 88]`이다. `stairs.base`인 Y2에서 Y1을 거쳐 Y0까지 높이 0→1→2로 직접 걷는다. 계단참 중심은 꼭대기 칸보다 오른쪽 24px, 위쪽 32px이다. 보행과 클릭은 같은 `stairs.topOffset`을 쓴다. 필드 경사로와 같은 속도로 이동하며 클릭은 가리킨 칸까지만 이동한다. 상호작용 키 없이 꼭대기에 도착하면 2층 입구 바로 왼쪽에 선다. 2층 입구는 중앙 기준점 `[64, 32]`에 충돌이 없는 바닥이다. 왼쪽 또는 Y1에서 계단 칸까지 이동을 마쳐야 내려간다(`stepOn: true`). 배경에 계단이나 계단 충돌을 넣지 않는다.
- **제작 원본** — 프로젝트 루트의 로컬 `chapter1/`에서 `dialogue.py`는 한·영 대사와 효과(`stars/blackout/healing`), `scenario.py`는 사건·전투·검사 경로, `world.py`·`village.py`·`houses.py`는 지형·연결·출입구, `install.py`는 설치·수치·번역을 맡는다. 타이틀 변경을 재설치 후에도 유지하려면 `chapter1/` 원본에도 반영한다.

기존 리소스와 루나 팩이 설치된 프로젝트에서 대사·사건만 갱신할 때 다음 명령을 쓴다. `--story-only`는 맵·건물·전투 수치를 유지한다. 옵션을 빼면 시작 설정·맵·건물·전투·타이틀도 재설치한다. 변경 전 파일은 `backups/chapter1-날짜-시각/`에 보관된다.

```powershell
python -B chapter1/install.py --story-only
```

[자동 검사](code.md#변경-후-검증)에서 열 채의 현관 출입·조사, 세 집의 계단 왕복과 층별 저장·복원, 두 전투의 패배와 재도전, 첫 시전 비용·피해와 치유량을 확인한다. 마지막 기록 복원 후 루나는 별똥별, 나루는 치유의 손길을 보유하고 지도·솔가지·별의 돌·소개장은 하나씩 있어야 한다.

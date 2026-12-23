# 리소스 규격과 제작 기준

[개발 원칙](principles.md) · [코드 동작과 검증](code.md) · [이미지 제작](#이미지-제작) · [별빛 도트](#별빛-도트) · [필드](#필드와-오브젝트) · [사건](#챕터-사건) · [전투](#파티와-전투) · [화면](#언어와-화면) · [캐릭터](#캐릭터-제작) · [1장](#1장-제작과-확인)

게임 데이터 경로는 `resources/` 기준이다. **`resources/` 전체는 Git 추적 대상에서 제외된다.** 배포할 때 실행 파일과 함께 게임 데이터·번역·이미지·음원을 준비한다. 개인 저장 기록은 배포에서 제외한다.

`prompts/`에는 문서와 프롬프트만 둔다. 대본과 생성 기록에서는 `resources/sources/chapter1/`에 있는 1장 제작 원본을 직접 참조한다. 참고용 이미지·영상·음원과 [화풍 비교 화면](../resources/references/scene_spark/pixels.html) 같은 미리보기는 `resources/references/`에 둔다.

## 이미지 제작

캐릭터, 오브젝트, 타일, UI 등 게임에 필요한 이미지는 **Codex가 내장 이미지 생성 도구(`image_gen`)로 직접 생성하고 수정한다.** 로컬 이미지 생성 서버나 외부 생성 API는 사용하지 않는다.

기존 원화와 게임 화면을 참고해 픽셀 밀도·광원·팔레트를 맞춘다. 교체 전 원본은 `resources/backup/`에 보관하고, 적용할 때는 이미지 크기와 투명 배경, 발 위치와 시트 배열을 확인한다.

### 별빛 도트

**《별의 마녀 루나》의 기본 화풍은 ‘01 별빛 루나 원안’을 따른 별빛 도트(Starlight Pixel Art)다.** 새 챕터에서도 캐릭터·몬스터·오브젝트·타일·실내 배경을 만들거나 고칠 때 이 기준을 적용한다. 포근한 동화풍 색감과 또렷한 사각 픽셀을 함께 유지한다.

**작업 전 참고 자료**

- [01 별빛 루나 원안](../resources/characters/00000001/sources/luna_starlight_01.png)에서 비율·색면·윤곽을, [게임용 동작 시트 미리보기](../resources/characters/00000001/previews/luna_128.png)에서 실제 크기와 앞뒤 모습을 확인한다. 원래 생성 지시는 [루나 제작 기록](../resources/characters/00000001/sources/luna_128.imagegen.json)의 `starlight_01`에 있다.
- 배경은 [루나의 128×128px 프레임](../resources/sampleImages/world2x/starlight-world/tone/luna.png)을 옆에 두고 [환경 팔레트](../resources/sampleImages/world2x/starlight-world/tone/palette.png)와 비교한다. 팔레트는 위부터 목재·길·나뭇잎·풀·물·푸른 지붕·돌·꽃 순이며 오른쪽으로 갈수록 밝다.
- 실내의 선명도는 [루나의 집 1층](../resources/objects/00000133/prop.png)을 기준으로 삼는다. 목재의 경우 팔레트에서 그늘은 `#4A2C41`, 중간색은 `#CA856D`, 빛을 받는 모서리는 `#FDDEBC`를 참고한다.

| 대상 | 그리는 기준 |
|---|---|
| 인물 | 큰 머리와 짧은 몸으로 약 2등신의 비율을 잡는다. 작은 화면에서도 눈과 실루엣이 또렷하게 보이도록 한다. 다른 인물과 몬스터는 고유한 체형·복장·색을 살린다. |
| 빛과 색 | 위에서 받는 따뜻한 크림빛과 연보라·남색 계열의 차가운 그림자를 쓴다. 캐릭터는 소재마다 밝은 면·기본색·그림자의 세 단계를 중심으로 나눈다. 루나의 머리끝과 꼬리 아래에는 옅은 청록 반사광을, 별 장식에는 소량의 금빛을 둔다. |
| 윤곽과 질감 | 밝은 가장자리는 면의 색으로 마무리하고, 그늘과 겹치는 곳만 해당 소재의 짙은 색으로 구분한다. 검은 테두리, 흐린 경계, 거친 노이즈와 과한 발광을 피한다. 흰색 포커스 테두리는 게임에서 표시하므로 원화에 그리지 않는다. |
| 지형과 건물 | 2:1 아이소메트릭 시점에서 타일 경사와 오브젝트의 바닥선을 맞춘다. 지면은 넓고 차분한 색면으로 묶고, 목재 이음새·돌 모서리·가구 아래의 그림자는 선명하게 남긴다. 배경이 흐려지거나 인물만 유독 진하게 튀지 않도록 한다. |

**이미지 생성용 공통 문구** — 원안과 대상에 가까운 게임 이미지를 함께 참조하고, 아래 문구에 대상의 외형·시점·자세·크기·배경 처리 조건을 덧붙인다.

> 별빛 도트 스타일로 [대상]을 그린다. 루나 원안의 색면 표현과 게임 화면의 픽셀 밀도에 맞추고 [대상]의 고유한 실루엣을 유지한다. 따뜻한 파스텔 빛과 차가운 그림자를 또렷한 사각 픽셀로 나눈다. 그늘과 겹침에만 가는 색 윤곽을 쓰고 밝은 점은 드물게 둔다. 검은 외곽선, 흐림, 디더링, 매끈한 그라데이션과 번지는 광채는 피한다.

**적용 후 확인** — 야외는 `cameraZoom=1`, 실내는 입장 직후의 맞춤 배율에서 루나와 새 리소스를 한 화면에 놓고 비교한다. 색 대비·픽셀 크기·그림자 방향이 어울리는지, 발과 바닥이 맞닿는지, 포커스가 실제 대상과 일치하는지 확인한다. 프레임과 타일 크기는 [캐릭터 제작](#캐릭터-제작)과 [필드와 오브젝트](#필드와-오브젝트)를 따른다.

## 설정과 저장

| 파일 | 핵심 항목 |
|---|---|
| `config/game_config.json` | `startMap`의 챕터와 월드 좌표, `character.id`와 속도, `cameraZoom`(기본 1, 환경설정과 야외 휠 조작에서 선택한 `cameraZoomPresets` 값 저장), `occlusion.alpha`·`fadeSpeed`, `battleRadius`, `debugMode` |
| `config/start_member.json` | `members`가 시작 편성과 표시 순서다. 첫 ID는 `character.id`와 같아야 한다. |
| `config/combat.json` | 진영 기본값, 캐릭터별 전투 설정, 기술 정의 |
| `config/save_config.json` | 양의 정수 `gameId`와 `slots`. 저장을 사용하려면 두 값 모두 필요하다. 누락된 설정으로 공용 슬롯을 생성하지 않는다. 게임마다 ID를 구분하고 같은 게임의 업데이트에서는 유지한다. |
| `config/user_settings.json` | 버전 1. `language`, 배경 밝기 `shade`, 전체화면 여부 `fullscreen`, 필드 동료 표시 `showFollowers`를 저장한다. `showFollowers`가 없으면 `true`로 처리한다. |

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
- 사건에 배치한 주민은 `character.json`의 `defaultDirection`으로 시작한다. `dialogueFacing`을 생략하거나 `player`로 두면 플레이어를 향한다. `fixed`는 자세와 방향을 유지하고, `temporary`는 대화 중에만 플레이어를 향한 뒤 기본 방향으로 돌아간다.
- 우물가 아이는 우물 앞에서 `up`과 `temporary`를, 강가 낚시꾼은 `right`와 `fixed`를 쓴다. 둘 다 `move`를 생략한다. 낚시꾼은 [낚시 대기 시트](../resources/sources/chapter1/characters/00000128/sprites/idle/fishing_motion.png)를 좌우 반전해 강 쪽을 본다.
- 낚시 동작은 24fps로 48프레임을 2초마다 반복한다. 찌가 위아래로 약 3px 움직이고 낚싯줄 끝이 따라간다. 찌가 잠기는 지점에서 두 겹의 잔물결이 퍼진다. 대화 중에도 낚시꾼과 낚싯대는 그대로 두고 동작을 이어 간다. [제작 코드](../resources/sources/chapter1/characters/00000128/sources/FishingMotion.cpp)는 [기본 자세](../resources/sources/chapter1/characters/00000128/sprites/idle/fishing.png)를 시트 안에서 오른쪽으로 6px, 위로 3px 옮겨 잔물결을 그릴 공간을 확보한다. 모든 프레임의 발 앵커는 `[97, 95]`다. [원화 제작 기록](fishing.imagegen.json)에 참조 이미지와 생성 지시가 있다.
- 일반 대화는 `dialogues/{dialogueFolder}/{dialogueSetId}/` 아래 `flow.json`과 다섯 자리 숫자 이름의 UTF-8 대사 파일을 쓴다. `start`와 `next`는 실제 노드를 가리켜야 한다. 각 대화는 `end`에 도달하고 다음 대화는 해당 노드의 `next` 또는 시작점에서 재개한다.

## 챕터 사건

챕터의 선택 파일 `story.json`은 버전 1이다. `events`를 실행 우선순위대로 둔다. 각 사건에 고유 `id`와 `map`을 넣고 `after`가 모두 충족되고 `until`이 하나도 충족되지 않으면 연다. 완료한 사건 ID가 플래그가 된다.

| `trigger` | 필요한 정보와 제약 |
|---|---|
| `interact` | 기본값. `at`과 `label`을 지정한다. `actor`는 인물 ID, `hit`은 투영점 기준 확대 전 픽셀 `[왼쪽, 위, 너비, 높이]`다. |
| `area` / `auto` | 각각 `at`에서 한 칸 이내 접근 또는 맵·조건 충족 시 실행한다. `area`에는 `label`도 필요하다. 두 방식 모두 반복할 수 없다. |
| `boundary` | `explicitExits: true`에서 `repeat: true`, 가장자리 `at`, 맞은편 같은 행·열의 `to.map`과 `to.at`을 지정한다. `wholeEdge: true`는 두 기준점이 정한 변의 통행 가능한 모든 쌍을 연다. 인물·클릭 영역·대사·전투·효과음은 제외한다. |
| `door` | `repeat: true`, `at`, `label`, `hit`, `to`, `facing`이 필요하다. `facing`은 통과·도착 방향이다. `sound`는 선택 사항이며 인물·대사·전투는 제외한다. |

- 마을 집 10채의 현관에는 [04 나뭇잎 사이로](../resources/references/house_sounds/index.html)를 쓴다. 입장 시 `doorOpen`(`door_open.wav`)으로 잎새 소리가 잦아들고, 퇴장 시 `doorClose`(`door_close.wav`)로 바람 소리가 선명해진다. 두 음원은 각각 0.55초다. [효과음 모음](../resources/references/house_sounds/all_10.wav)에서 후보 10개의 입장음과 퇴장음을 차례로 들을 수 있다. 계단 이동과 층 전환은 무음이다. 계단 이벤트에는 `stairs.stepSound`와 `sound`를 지정하지 않는다. WAV 원본은 `resources/sources/chapter1/interiors/`, 게임에서 읽는 경로는 `resources/ui/sounds/`이다.
- `focus.object`에 해당 맵의 오브젝트 ID를 지정하면 마우스를 올렸을 때 불투명한 부분의 바깥에 흰색 테두리가 생긴다. 분할 건물은 `focus.part`로 대상 파트를 지정한다. 문이나 벽 장식처럼 그림에 포함된 부분은 `focus.path`에 원본 이미지 왼쪽 위 기준의 확대 전 좌표 `[x, y]`를 3개 이상 순서대로 넣는다. 이 윤곽은 클릭과 이동 판정에 영향을 주지 않는다.
- `door`에서 `hitPolygon`을 쓰면 클릭 영역을 `hit` 사각형 안의 볼록다각형으로 좁힐 수 있다. 문턱 투영점 기준으로 확대 전 픽셀 `[x, y]`를 화면상 시계 방향으로 3개 이상 나열한다. 마지막에 시작점을 반복하지 않는다.
- `thresholdOffset`은 실내 현관 타일의 투영 중심에서 실제 표시 중심까지의 확대 전 픽셀 차이 `[x, y]`다. `resources/sources/chapter1/houses.py`의 `FRONT_STEPS`에 집별로 마지막 줄의 열, 바닥과 윗계단이 만나는 선의 중점, 클릭 윤곽을 둔다. 128×64 타일의 왼쪽 아래 변 중점 `[-32, 16]`을 문턱에 맞춘다. `hit`과 `hitPolygon`은 보정된 중심 기준으로 바닥 밖의 나무 계단만 감싼다.
- 왕복 이동은 양방향을 등록한다. `repeat`는 이동·재대화·전투 회상에 쓰며 이력, 보상, 합류, 목표 변경을 남기지 않는다.
- `lines`는 `text`와 선택 `speaker` 번역 키, `when/unless` 조건, `effect`를 담는다. 조건은 사건 ID 또는 선택 플래그를 가리킨다. 효과는 생략하거나 `stars`, `healing`, `pickup`, `blackout`, `threads` 중 하나를 쓴다. `objective`는 목표 키, `item`은 단서 ID다. `disguise`는 해당 인물의 첫 대사 전까지 표시할 `maps/interiors/` 기준 시트와 `frames/fps`를 받는다.
- `scenes`는 `map`과 `when/unless` 조건에 따라 RGBA `tint`, 통행을 막지 않는 `actors`, 배치된 실내 배경 `backdrop`을 지정한다. 실내에서도 맵과 오브젝트 충돌은 유지한다.
- `itemOption`은 `options` 두 개 중 `item`을 받을 선택의 번호(0 또는 1)다. 다른 쪽은 소지품에 추가하지 않는다. 두 선택 모두 사건 완료와 선택 플래그가 저장된다.
- `growth.member`는 보상을 받을 파티원 ID다. `growth.points`는 추가 능력치 포인트이며 `growth.unlockHeart`는 수치와 설명을 감춘 일곱 번째 능력치 배분을 연다. 반복 사건에는 지정할 수 없다.
- `story.json`의 `partyFollows`는 기본값이 `false`다. `true`이면 현재 파티에서 플레이어를 제외한 동료를 편성 순으로 필드에 표시한다. 각 동료에 네 방향의 `idle`과 `walk`가 필요하다. 해당 맵에서 같은 인물이 사건이나 장면에 별도로 등장할 때는 그 배치를 우선한다. 1장의 나루는 지도 할아버지 집에서 합류한 뒤 루나를 따라간다. 다음 날 집 앞에서는 대화를 기다리고 대화가 끝나면 다시 동행한다.
- `companions.members`는 시작 파티와 같은 형식이다. `join`으로 임시 합류하고 `invite`와 두 `options`로 동행을 묻는다. 선택은 `{id}.yes` 또는 `{id}.no`로 남긴다. `depart`는 약속한 임시 동료만 남기고 `rest`는 파티의 HP·MP를 채운다.
- `battle`은 `battles`의 키다. `arena`와 참가 순서대로 `allies/enemies`를 지정한다. `zoom`은 필드 배율에 곱하는 선택값이다. 범위는 0.5~3이며 기본값은 1이다. 1장의 물슬라임전과 산늑대전에서는 `zoom`을 생략해 필드 배율을 그대로 유지한다. `victory`는 승리 대사, `replay`는 회상에 쓴다. 양 진영 인원은 각 시작 칸 수 이하여야 한다.
- 첫 행동을 지정하는 `opening`에는 `actor`, `skill`, `hint`와 선택 대사 `cast/afterCast`를 둔다. 첫 행동자가 처음부터 쓸 수 있는 기술이어야 한다. `replacement`는 원래 기술과 대상 진영이 같고 사거리가 짧아지지 않으며 비용이 늘지 않는 다른 기술이어야 한다.

### 장면 일러스트

장면 전체를 그릴 때는 `story.json`의 각 대사에 `"illustration": "illustrations/01.png"`처럼 해당 챕터 폴더 기준의 상대 경로를 넣는다. 절대 경로와 상위 폴더 참조는 허용하지 않는다. 일반 대사와 전투의 `opening.cast`, `opening.afterCast`, `victory`에서 같은 형식을 쓴다. 같은 그림이 이어지는 대사마다 경로를 넣고, 평소 화면으로 돌아갈 대사부터 생략한다. [표시와 누락 처리](code.md#필드-메뉴와-언어)

- 1장 제작 원본은 `resources/sources/chapter1/illustrations/NN.png`다. [대본의 일러스트 번호](../story/chapter1_story.md#일러스트-목록)는 두 자리로 적는다. `resources/sources/chapter1/dialogue.py`에서 해당 줄 끝에 `|illustration=NN`을 붙인다. 그림은 한·영 공용이며 하단 대화창 위에 주요 동작이 보이도록 제작한다.
- 설치 시 `resources/maps/world/chapter1/illustrations/`에 준비된 파일을 복사한다. 01은 루나가 나루를 기다리다 찻잔 두 개를 챙기는 동안 혼잣말 네 줄에 걸쳐 유지한다. 02는 낚싯줄을 묻는 대사부터 뒷산에 별이 떨어졌다는 나루의 답까지 네 줄에 표시한다. 03~11은 경로가 등록되어 있어 해당 번호의 원본 PNG를 추가한 뒤 `--story-only`로 설치할 수 있다. `resources/references/`의 시안은 자동으로 설치하지 않는다.

## 파티와 전투

- 파티 멤버는 문자열 ID 또는 `id`, `classId`, `stats`, `resources`, `skills`를 가진 객체다. 능력치는 `str/agi/vit/end/int/wil`이다. `resources.hp`와 `resources.mp`에 `current`와 `max`, MP에는 `regenPerTurn`도 지정한다. HP 최대치는 양수, MP 최대치와 회복량은 0 이상이다. 현재치는 0부터 최대치까지다.
- `config/combat.json`은 필수다. `defaults.ally`와 `defaults.enemy` 각각에 `maxHp`, `maxMp`, `attack`, `defense`, `magic`, `resistance`, `agi`, `move`, `basicAttack`을 지정한다. 기본 공격을 포함한 모든 기술을 `skills`에 정의한다. 인물별 기술 목록에서도 중복과 미등록 참조를 거부한다.
- 구형 1장 묶음을 갱신할 때는 생략했던 `agi`에 아군 5, 적군 3을 지정한다. 기본 공격 정의가 이전 실행 파일에만 있었다면 해당 기술의 효과·비용·사거리를 옮긴다. 저장 기록을 이어 쓰려면 기존 게임의 ID를 유지한다. 예전에 설정을 생략해 `saves/1/`에 저장했다면 해당 기록의 게임을 확인하고 그 게임에만 1을 지정한다.
- `combat.json` 버전 1에서 `characters.{id}`가 `defaults.ally/enemy`보다 우선한다. 민첩은 파티의 `stats.agi`를 먼저 쓴다. `basicAttack`에는 `strike` 또는 `spell` 기술 ID를 넣는다. 보유 `skills`는 표시 순서대로 쓰며 빈 목록은 허용하고 중복·미등록 ID는 거부한다.
- `skills.{id}`의 필수값은 `effect`, MP 비용 `cost`(0 이상), `range`(1 이상)다. `primary`는 최대 하나로 기본값은 `none`이다. `power`와 `canAttackAfterMove`의 기본값은 각각 0과 `true`다. `projectile`은 `fire` 또는 `star`를 쓴다. `usesHeart`가 참인 기술은 피해 계산 시 위력에 시전자의 마음 수치를 더한다.
- `heal`은 최대 HP까지 회복하고 `cover`는 인접 아군을 엄호한다. `empower/expose`는 각각 다음 공격·받는 피해에 위력을 더한다. `haste/slow`는 대상의 행동 종료까지 이동력을 보정한다. 같은 보정은 마지막 값으로 교체한다.
- 고정 전장은 `battles/map_pool.json` 버전 1에 풀과 맵을 등록한다. `battles/maps/{id}/map.json` 버전 2에는 크기, 타일, 차단 칸, 이동 비용, 높이·경사, `playerSpawns/enemySpawns`를 둔다. 시작 칸은 통행 가능한 서로 다른 칸으로 잡고 `requireSpawnConnectivity`에 따라 연결성을 검사한다. [전투 동작](code.md#전투)

### 전투 순서와 위치 보정

[전투 설정](../resources/config/combat.json)의 최상위 `tactics`를 수정한 뒤 게임을 다시 시작한다. 1장 [설치 스크립트](../resources/sources/chapter1/install.py)의 `combat()`은 빠진 항목만 아래 초깃값으로 채운다. 이미 조정한 값은 전체 재설치 후에도 유지된다.

| 항목 | 1장 초깃값 | 적용 기준 |
|---|---|---|
| `turnOrder` | `"team"` | 아군과 적군이 번갈아 행동한다. `"agility"`는 진영과 무관하게 민첩 순으로 행동한다. |
| `sideBonus` | 20 | 상대가 보는 방향과 직각인 위치에서 물리 공격 시 추가 피해율(%) |
| `rearBonus` | 40 | 상대 등 뒤에서 물리 공격 시 추가 피해율(%) |
| `highGroundBonus` | 15 | 공격자 칸이 더 높을 때 한 번만 적용하는 물리 공격 추가 피해율(%) |
| `dashSteps` | 3 | 한 방향으로 연속 이동해야 하는 최소 칸 수. 0이면 돌진을 끈다. |
| `dashBonus` | 50 | 직선 이동 직후 전방의 인접한 적에게 물리 기본 공격을 할 때 추가 피해율(%) |
| `counterFromRear` | `false` | 후방 물리 기본 공격을 받았을 때 반격을 허용할지 정한다. |

정수 설정은 0~1000이다. 생략한 항목은 엔진에서 민첩 순서, 수치 0, 후방 반격 허용으로 해석한다. 측면과 후방은 동시에 적용되지 않는다. 보정률을 합산해 기본 피해에 곱하고 반올림한 뒤 대기 방어를 적용한다. 기본 피해가 10이면 후방 돌진은 19, 대기 중인 상대에게는 10이다. 휘어진 이동 경로에는 돌진이 붙지 않는다. 주문과 치유에는 위치 보정이 없다.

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
| `inventory.json`, `equipment.json`, `journal.json` | 탭, 목록, 설명과 확인 문구. 저장 화면은 `save_load.json`에서 정한다. |
| `status.json` | 파티 행·상세 탭·게이지·초상화. 필드 크롭은 픽셀 `[x, y, 너비, 높이]`다. 현재 1장은 HP와 MP를 표시한다. |
| `settings.json` | 환경설정 창 크기와 배경 밝기 선택지. `cameraZoomPresets`는 환경설정과 마우스 휠에서 공유한다. 기본값과 1장 설정은 `[0.5, 1, 2, 3, 4]`다. 이 목록 안에서 1을 포함해 중복 없이 오름차순으로 지정한다. |
| `battle_ui.json` | `battleHud.style`로 연결한다. `tiles`, `unitHp`, `arrow`, `layout`, `actor/target`, `gauge`, `command`, `skills`, `tooltip`을 설정한다. `unitHp.offset`은 캐릭터의 보이는 맨 윗부분에서 체력바 채움 영역의 아래쪽 중앙까지의 거리다. 1장은 `arrow.visible`을 `false`로 두고 `unitHp.visible`은 `true`로 유지한다. 아군 초상화 크롭은 한 프레임에 대한 비율이다. 체형이 다양한 적은 프레임 전체를 쓴다. |

`field_ui.json`의 `hover`에서 적·상호작용·이동 가능·이동 불가 타일의 강조 색을 각각 `enemy`, `interactable`, `walkable`, `blocked`로 설정한다. 투명도를 포함한 색상이나 공용 색상 키를 쓸 수 있다.

`status.json`의 `effectKinds`에 기술 효과별 설명 키를 둔다. 개별 기술 설명을 기본 언어에서도 찾지 못하면 해당 효과의 설명을 사용한다. `strike`, `spell`, `cover`는 필수다. `heal`, `empower`, `expose`, `haste`, `slow`를 생략하면 해당 효과는 공통 미등록 문구를 쓴다.

대화 초상화는 `field_ui.json`의 `dialogue.portraits`에 화자 이름 키와 이 파일 기준의 상대 경로로 등록한다. `portraitHeightTiles`는 기본 5.75칸이며 0이면 숨긴다. `portraitMaxWidthRatio`는 대화창 너비 대비 최대 폭(기본 0.25)이며 원본 비율을 유지한다. `portraitAlignment`는 남는 공간에서 왼쪽 0, 가운데 0.5, 오른쪽 1로 지정한다. 두 값 모두 0~1 범위다. 이름표가 초상화를 따라간다.

- 1장은 `character.00000001.name`에 `portraits/luna.png`, `character.00000121.name`에 `portraits/naru.png`를 쓴다. 설치 원본은 `resources/sources/chapter1/portraits/`에 둔다.
- 대화용 초상화는 중학생 또래의 정면 상반신을 그린다. 귀 끝까지 들어오는 1254×1254 투명 PNG에 눈높이를 맞춘다. 루나는 [타이틀 원화](../resources/sources/chapter1/title_source.png)를 기준으로 푸른 눈과 부드러운 턱선, 볼 쪽으로 말리는 은빛 단발을 살린다. 정면을 바라보며 살짝 미소 짓는 표정으로 말한다. 나루는 [루나의 대화 초상화](../resources/references/field_ui/dialogue_luna.png)에 도트 크기와 선 굵기, 머리카락의 명암을 맞춘다. 호박색 눈과 바깥으로 뻗는 짧은 머리, 정수리의 둥글게 말린 머리카락과 두 개의 술이 달린 붉은 매듭을 살린다. 나루는 루나보다 조금 더 활짝 웃으며 말한다. 나루의 얼굴에는 주근깨를 넣지 않는다. [루나 대화 화면](../resources/references/field_ui/dialogue_luna.png) · [나루 대화 화면](../resources/references/field_ui/dialogue_naru.png) · [일러스트 생성 프롬프트](dialogue_portraits.imagegen.json)

`gem.showCorners`와 `gem.showAccent`는 기본으로 끄며 `gem.visible`을 끄면 보석 전체를 숨긴다. 필수 설정이 없으면 메뉴를 비활성화한다. 선택 아이콘과 음원은 누락돼도 텍스트와 무음으로 조작할 수 있어야 한다.

[메뉴](../resources/references/field_ui/menu.png) · [소지품](../resources/references/field_ui/inventory.png) · [파티 목록](../resources/references/field_ui/party-status.png) · [기술 상세](../resources/references/field_ui/party-status-skills.png) · [이전 상태 시안](../resources/references/field_ui/status.png)

### 새로시작 오프닝

- 시작 챕터의 `maps/world/chapterN/opening.json`은 선택 사항이다. `version`은 1이며 `image`는 첫 그림, `chapterKey`와 `titleKey`는 장 번호와 장 제목의 번역 키다. 모든 파일 경로는 해당 챕터 폴더 기준이며 상위 경로는 허용하지 않는다.
- 시간은 새로시작을 누른 순간부터 초 단위로 센다. `fadeSeconds`는 첫 그림이 완전히 밝아지는 시점, `cardAt`은 장 제목을 띄우기 시작하는 시점, `revealAt`은 다음 그림을 여는 시점, `duration`은 첫 사건으로 넘어가는 시점이다. 앞에서부터 양수로 오름차순을 지킨다.
- `cardFadeInSeconds`와 `cardFadeOutSeconds`는 장 제목이 나타나고 사라지는 데 걸리는 시간이다. 두 값은 양수이고 합이 `revealAt - cardAt` 이하여야 한다. 남은 시간 동안 제목을 선명하게 유지한다. 생략하면 각각 전체 제목 구간의 28%, 21%를 쓴다.
- `nextImage`는 첫 대사 직전에 보여 줄 그림이다. `effect`는 첫 그림에 적용하는 프래그먼트 셰이더로 `texture`와 `seconds`를 받고 정점 색의 알파를 유지한다. `soundtrack`은 전체 연출의 음향 파일이며 UI 효과음의 사용 여부와 볼륨을 따른다. 셋 모두 생략할 수 있다. 효과를 쓸 수 없으면 원화를 그대로 보여 준다.
- 1장은 `resources/sources/chapter1/opening.json`에서 00과 01을 연결한다. 1초에 밤 장면이 완전히 보인다. 5.9초부터 0.6초 동안 장 제목이 나타나고 1.1초간 유지된다. 7.6초부터 3초간 페이드아웃한 뒤 10.6초에 01이 밝아지기 시작한다. 11.8초에 첫 대사를 띄운다. `opening.frag`의 좌표는 1672×941 원화 기준이다. `opening.wav`는 그대로 설치한다. 음향을 바꿀 때만 NumPy가 설치된 환경에서 `python -B resources/sources/chapter1/opening_audio.py`로 다시 만든다. 오프닝 원본과 번역은 `python -B resources/sources/chapter1/install.py --story-only`로 설치한다.

### 시작 화면

- `ui/title.png`와 필드 메뉴가 있으면 타이틀을 연다. 배경이 없으면 필드에서 시작하고 `title_scene.json`이 없으면 정지 배경을 쓴다. 정지 배경에도 메뉴 설정을 적용하려면 `title_scene.json`에서 `animated`를 `false`로 지정한다.
- `title_scene.json`의 선택 항목 `style`은 1768×1000 좌표를 사용한다. `logoCenter`, `logoSize`, `buttonOrigin`, `buttonSize`는 두 숫자의 배열이며 순서대로 로고 중심·최대 크기·첫 버튼 좌상단·버튼 크기다. `buttonStep`은 버튼 사이의 세로 이동량이며 버튼 높이 이상이어야 한다. 네 버튼이 모두 화면에 들어와야 한다.
- `style`의 `fontSize`, `showStars`, `selectedStar`, `shadow`, `logoText`, `logoOutline`은 버튼 글자 크기, 버튼 별 장식 표시, 선택 별 색, 그림자, 대체 로고 글자와 테두리 색이다. `normal`과 `selected`에서 `top/bottom/edge/inset/accent/text`로 위쪽·아래쪽·테두리·안쪽 선·장식·문자 색을 지정한다. 기본 배치는 1장과 같다.
- 1장 타이틀은 [2번 굵은 도트](../resources/references/scene_spark/spark-pixel-2.png) 스타일을 쓴다. [타이틀 원화](../resources/sources/chapter1/title_source.png) 속 루나는 화면 오른쪽에서 손 위의 별을 올려다보며 살짝 미소 짓는다. 이 얼굴을 [대화 초상화](../resources/references/field_ui/dialogue_luna.png)의 기준으로 삼는다. [얼굴 수정 프롬프트](title_pixel_2/title.imagegen.json) · [게임 화면](../resources/references/title_pixel_2/in-game.png) · [8초 반복 영상](../resources/references/title_pixel_2/title-motion.mp4) · [레이어 생성 프롬프트](title_pixel_2/animation.imagegen.json)
- 1장에서는 1672×941 크기의 배경 `title.png`, 투명 인물 `title_actor.png`, 반쯤 감은 눈 `title_blink_half.png`, 감은 눈 `title_blink_closed.png`를 같은 좌표에 맞춘다. 게임이 별과 반사광을 그리므로 배경과 인물에는 손 위의 별을 넣지 않는다.
- `title_logo_{code}.png`는 투명 PNG다. 한국어는 ‘별의 마녀 / 루나’, 영어는 ‘Luna, / the Star Witch’ 두 줄로 이름을 크게 쓴다. 해당 언어 로고가 없으면 `ui.title.name`을 그린다.
- `title_scene.json` 버전 1의 `periodSeconds`는 양수이며 기본 8초다. 1장은 한 주기에 별과 호흡이 두 번 반복된다. `star.enabled`를 끄거나 `star`를 빼면 별·입자·반사광이 함께 사라진다. 켤 때는 `center/reflection/radius/bob`을 둔다.
- `wind`는 영역·고정점·끝점과 휘어짐을, `breathing`은 양 어깨·반경·상승량을 지정한다. `blink.eyes`에 눈 영역을 맞추고 `phases`(주기 비율)와 `starts`(초) 중 하나로 시점을 정한다. 1장은 20%·78.5% 지점에서 각각 0.19초간 깜빡인다.

## 캐릭터 제작

`sprites/{동작}/front.png`와 `back.png`는 투명 PNG다. 같은 크기의 프레임을 간격 없이 가로로 잇는다. 정지 한 장은 `frames: 1`, `fps: 0`으로 정의할 수 있다. 앞은 화면 왼쪽 아래, 뒤는 왼쪽 위를 향하고 수평 반전으로 네 방향을 맞춘다. 각 방향에 `image/frames/fps/loop`를 두고 `frameAnchors`를 쓰면 프레임 수와 맞춘다.

기준 프레임은 `character_info.json`의 128×128px이다. `cameraZoom`이 1이면 원본 한 프레임을 설계 화면에 1:1로 그린다. 시트 폭을 `frames`로 나눈 한 프레임의 폭과 시트 높이는 기준 크기의 동일한 양의 정수 배여야 한다. 현재 소품을 포함한 캐릭터 정의 22종은 모두 기준 크기를 쓴다. 루나·나루의 한 방향 대기 시트는 14464×128px, 4프레임 시트는 512×128px다. `anchor`, `frameAnchors`, `collisionRadius`, 상태창 크롭은 128×128 기준 픽셀로 적는다.

| 1장 인물 | 외형과 장비 | 시작 능력과 기술 |
|---|---|---|
| 루나 `00000001` | 은백색 단발, 푸른 눈, 별 핀이 달린 남색 리본, 푸른 망토, 닫힌 갈색 옆가방 | HP 40, MP 12, 민첩 14. 파이어볼에서 별똥별로 변경 |
| 나루 `00000121` | 바깥으로 뻗친 흰 단발, 호박색 눈, 붉은 리본, 청록 망토, 갈색 백팩 하나 | HP 42, MP 12, 민첩 10. 치유의 손길만 보유 |

두 사람은 작은 흰여우 귀와 꼬리 하나를 유지하고 손은 비운다. 루나의 필드·전투 동작 원화는 `characters/00000001/sources/`의 `luna_field_128.png`와 `luna_battle_128.png`다. 필드 원화에는 꼬리를 따로 합성하고 전투 원화에는 꼬리가 포함된다. 나루와 다른 캐릭터·오브젝트·지면의 원화 및 생성 설정은 `sampleImages/world2x/`에 둔다. `danbi_*`는 이전 제작 자료다. 앞뒤 각 4개 동작에서 크기·색·발 위치와 반전 방향을 확인한다.

| 동작 | 프레임과 속도 | 발 앵커와 동작 기준 |
|---|---|---|
| 루나 `idle` | 113장, 14.4fps | (70, 124). 3초 대기 후 2회 왕복한다. 한 왕복은 2.5초다. |
| 나루 `idle` | 113장, 35fps | (70, 124). 2초 대기 후 3회 왕복한다. 한 왕복은 약 1.03초다. |
| `walk` | 4장, 8fps 반복 | (64, 120). 양발을 번갈아 내딛고 반대쪽 팔을 내민다. |
| `battle_idle` | 4장, 4fps 반복 | (64, 120). 발을 고정하고 가볍게 호흡한다. |
| `battle_hurt` | 4장, 10fps 한 번 | (64, 120). 움찔 → 최대 반동 → 중심 회복 → 대기 복귀를 담는다. 수치·효과·쓰러짐은 넣지 않는다. |

**필드 대기 모션** — `character.json` 최상위의 선택 항목 `idlePlayback`은 모든 `idle` 방향에 적용한다. 각 방향은 `loop: true`와 양수 `fps`를 쓴다. `waitSeconds`는 대기 시간(초), `waitFrames`는 대기 중 한 번 재생할 구간, `motion`은 이어서 재생할 구간의 배열이다. 구간은 0부터 세어 양 끝을 포함한 `[첫 프레임, 마지막 프레임]`으로 적는다. 모든 구간은 시트 안에 있어야 하며 대기 시간은 `waitFrames`를 재생하기에 충분해야 한다.

**꼬리** — 두 사람 모두 `waitFrames: [0, 0]`으로 쉰다. 10~13번으로 움직이기 시작하고 14~49번과 50~85번으로 한 번씩 왕복한다. 나루는 50~85번을 한 번 더 재생한다. 86~92번으로 돌아온 뒤 다시 대기한다.

꼬리 뿌리를 고정하고 끝이 중간보다 약 2프레임 늦게 따라오게 한다. 앞에서는 몸 뒤로, 뒤에서는 허리 위로 지나가며 나루의 뿌리는 백팩 바로 아래에 둔다.

**눈 깜빡임** — `animations.idle.front.blink`에서 앞모습의 눈을 지정한다. `rect`는 기준 프레임 안의 불투명한 영역 `[x, y, 너비, 높이]`다. 두 사람 모두 같은 시트의 0번에서 뜬 눈(`open`), 105번에서 반쯤 감은 눈(`half`), 104번에서 감은 눈(`closed`)을 가져온다. 모든 자세에서 눈 위치가 일치해야 한다.

| 인물 | 눈 영역 | 9초 주기 내 시작 시각(`starts`) | 한 번의 길이(`duration`) |
|---|---|---|---|
| 루나 | `[49, 53, 36, 14]` | 1.6초, 4.8초, 7.6초 | 0.20초 |
| 나루 | `[50, 55, 32, 11]` | 0.8초, 2.8초, 5.8초, 8.4초 | 0.16초 |

`periodSeconds`와 `duration`은 양수다. `starts`에는 한 주기 안에서 겹치지 않고 끝나는 시작 시각을 초 단위로 한 개 이상 오름차순으로 넣는다.

[앞 자세](../resources/characters/00000001/sources/danbi_idle_front_keys.png) · [뒤 자세](../resources/characters/00000001/sources/danbi_idle_back_keys.png) · [이전 꼬리 동작 참고](../resources/characters/00000001/previews/danbi_idle.gif)

마을 주민 시안은 128×128px 프레임에 최대 폭 112px, 높이 120px로 배치하고 위 여백을 6px로 둔다. 대기와 보행에서 발 높이가 일치하는지 확인한다.

## 1장 제작과 확인

**별의 마녀 루나 · 제1장 별을 주우러 가자!** [전체 이야기](../story/story.md) · [장면별 대본](../story/chapter1_story.md)

루나는 돌에서 풀린 금빛 실이 손에 닿은 뒤 불씨를 피울 수 없게 된다. 나루를 지키려는 순간 처음으로 황금색 별을 쏜다. 아래는 설치된 1장의 필수 진행 경로다.

| 사건 | 진행과 확인할 결과 |
|---|---|
| `wish` → `pack` | 샘물 언덕 집에서 루나 혼자 시작한다. 꽃창 골목 또는 빵집 광장을 지나 강가 나루터의 돌다리를 건넌다. 별바라기 언덕 파란 지붕 집에서 탁자 밑 꼬리를 조사한다. 첫 대사에 나루가 나타나며 합류와 지도 지급은 한 번뿐이다. |
| `uphill` → `creek` → `pine` → `ridge` | 물슬라임 둘을 물리치고 그을린 솔가지를 얻는다. 부러진 나무를 조사해 능선으로 향한다. |
| `stone` → `wake` → `spark` | 금빛 실이 루나의 손에 닿는다. 나루가 치료한 뒤 무늬가 사라진 돌을 손수건에 싸서 챙긴다. 차를 데우려 해도 불꽃이 나오지 않는다. |
| `fall` | 산늑대 둘과 싸운다. 두 전투 모두 루나가 이동 전 파이어볼을 고른다. 늑대전 첫 대상 확정 때 같은 슬롯이 별똥별로 바뀌며 승리해야 저장에 남는다. |
| `descent` → `tea` → `home` → `letter` | 하산 후 빵집 광장 스승의 집에서 등잔을 확인하고 소개장을 받는다. `wake`와 `letter`에서 두 사람의 HP·MP를 모두 회복한다. |
| `morning` → `road` | 다음 날 샘물 언덕에서 만나 강가 나루터 남쪽 길로 왕도를 향해 떠난다. 다음 목적지 ‘물안개 나루’를 표시하면 1장이 끝난다. |

- **뒷산 왕복** — 나루 합류 후 `hill_to_forest`와 `forest_to_hill`이 별바라기 언덕 동쪽과 소나무 숲 서쪽의 통행 가능한 같은 행을 연결한다. 두 칸 폭의 흙길은 10·11행에서 이어진다. 방향키로 경계를 넘거나 끝 칸을 클릭해 이동하며 별표는 표시하지 않는다. 숲에 처음 도착할 때만 `uphill` 대화가 자동으로 열린다. 옛 소나무 대화를 마치고 언덕으로 돌아오면 `home`이 한 번만 스승 방문 목표를 설정한다.
- **개울 돌다리** — 소나무 숲의 개울은 맵 위아래 끝까지 이어진다. `world.py`의 `CREEK_SPAN`은 폭 한 칸인 돌다리의 두 칸 `[11, 14]`와 `[12, 14]`를 지정한다. 동서로만 열리는 타일 `00000601` 위에 [돌다리](../resources/sources/chapter1/objects/00000160/bridge.png)를 놓는다. [생성 기록](creek_bridge.imagegen.json)에 원화와 배율을 남긴다. 첫 칸에서 두 번째 칸을 지키는 물슬라임과 대사 없이 전투를 시작한다. 전장 `ch1_creek`에서도 다리로만 건널 수 있다. 첫 주문과 승리 대사는 유지하며 승리 후에는 자유롭게 왕복한다.
- **능선 왕복** — 능선을 한 번 방문하면 동쪽 `[31, 12]`에서 `ridge_back`으로 숲에 돌아가고, 숲의 동쪽 능선에서 `ridge_again`으로 다시 오른다. 서쪽 산길의 `descent`를 완료하면 그 자리도 `descent_again`으로 다시 이용할 수 있다. 반복 이동은 진행 목표나 보상을 바꾸지 않는다.
- **주민과 선택 사건** — 마을 어귀의 버섯꾼과 꽃창 골목 아주머니는 자유롭게 만날 수 있다. 늑대전 승리 후 하산 전까지 능선 서쪽 `[0, 13]`에 당근이 있다. 먹으면 사라지고 안 먹으면 보관한다. 어느 쪽이든 뽑은 자리에서 서쪽으로 넘어가면 숨은 공터(`1_5.map`)가 나온다. 당근을 지나쳐도 하산할 수 있다.
- **별의 흔적** — 공터의 갈라진 바위는 처음 조사했을 때만 기억과 1점(잠정)을 준다. 기억을 본 경우에만 스승에게 바위 이야기를 한다. 루나의 `마음: ???`는 늑대전 이후 상태창에 나타나며 배분 즉시 별똥별 위력에 반영된다.
- **전투 수치** — 세 기술 모두 MP 3이다. `fireball`은 사거리 3·위력 3으로 이동 전만 가능하다. `meteor`는 사거리 4·위력 8, `touch`는 사거리 3·HP 16 회복이며 둘 다 이동 후 사용 가능하다.
- **맵과 집** — 마을 네 구역과 별바라기 언덕은 각각 24×20칸이다. 이끼 지붕 집 아홉 채와 금색 별이 있는 파란 지붕 집 한 채를 구분한다. 실내 맵 좌표와 오브젝트 ID는 저장 호환을 위해 유지한다. 탁자와 흰 꼬리는 클릭 영역을 공유하고 꼬리는 24장·9fps로 반복한다.
- **실내 크기** — 소형은 7×7칸(나루·나무 조각가·약초꾼·양봉가), 중형은 8×8칸(루나·직조공·낚시꾼), 대형은 9×9칸(지도 할아버지·빵집·스승)이다. 13개 실내 배경은 방마다 원화 한 장을 만들어 1288×1016px 투명 캔버스에 맞춘다. 작은 시트에서 방을 잘라 확대하면 가구보다 배경이 흐려진다. 배경을 교체한 뒤에는 지도·지구본·망원경·모형 돛단배의 클릭 영역과 흰색 테두리를 새 그림에 맞춘다. 화면과 저장 목록에는 크기·층수를 붙이지 않고 양쪽 층에 같은 집 이름을 쓴다. 중앙 러그는 유지하고 현관은 매트 없이 나무 계단만 둔다.
- **야외 돌계단** — 루나·낚시꾼·스승·나무 조각가·지도 할아버지 집 앞은 `yard.png`에 돌계단만 얹는다. 길과 풀은 마을 지형에서 그린다. 실내 원화와 돌계단의 집별 위치는 `sampleImages/world2x/starlight-world/village-detail/`의 원본과 `imagegen.json`에 남긴다.
- **층 이동** — 루나·지도 할아버지·낚시꾼 집의 위층은 각각 `5_3.map`·`5_2.map`·`5_11.map`이다. 오른쪽 모서리(`houses.py`의 `stair_origin`)에 1층은 난간이 있는 2칸 계단(`00000154`·`00000158`, Y0~1), 2층은 난간 없는 1칸 입구(`00000159`, 128×64px, Y0)를 둔다. 1층 계단은 두 칸 모두 통과 가능하며 꼭대기 기준점은 `[164, 88]`이다. `stairs.base`인 Y2에서 Y1을 거쳐 Y0까지 높이 0→1→2로 직접 걷는다. 계단참 중심은 꼭대기 칸보다 오른쪽 24px, 위쪽 32px이다. 보행과 클릭은 같은 `stairs.topOffset`을 쓴다. 필드 경사로와 같은 속도로 이동하며 클릭은 가리킨 칸까지만 이동한다. 상호작용 키 없이 꼭대기에 도착하면 2층 입구 바로 왼쪽에 선다. 2층 입구는 중앙 기준점 `[64, 32]`에 충돌이 없는 바닥이다. 왼쪽 또는 Y1에서 계단 칸까지 이동을 마쳐야 내려간다(`stepOn: true`). 배경에 계단이나 계단 충돌을 넣지 않는다.
- **제작 원본** — `resources/sources/chapter1/`에서 `dialogue.py`는 한·영 대사와 효과(`stars/blackout/healing/pickup/threads`), `scenario.py`는 사건·전투·검사 경로, `world.py`·`village.py`·`houses.py`는 지형·연결·출입구, `install.py`는 설치·수치·번역을 맡는다. 당근 획득에는 `pickup`, 바위 회상에는 `threads`를 지정한다. 타이틀 변경을 재설치 후에도 유지하려면 `resources/sources/chapter1/` 원본에도 반영한다.

기존 리소스와 루나 팩이 설치된 프로젝트의 루트에서 다음 명령으로 대사·사건과 장면 일러스트를 갱신한다. `--story-only`는 맵·건물·전투 수치를 유지한다. 전체 설치 명령인 `python -B resources/sources/chapter1/install.py`를 실행하면 시작 설정·맵·건물·전투·타이틀도 갱신한다. 두 방식 모두 기존 파일의 내용이 바뀔 때만 변경 전 파일을 `resources/backup/chapter1-날짜-시각/` 아래에 원래 폴더 구조대로 보관한다.

```powershell
python -B resources/sources/chapter1/install.py --story-only
```

[자동 검사](code.md#변경-후-검증)에서 열 채의 현관 출입·조사, 세 집의 계단 왕복과 층별 저장·복원, 두 전투의 패배와 재도전, 첫 시전 비용·피해와 치유량을 확인한다. 마지막 기록 복원 후 루나는 별똥별, 나루는 치유의 손길을 보유하고 지도·솔가지·별의 돌·소개장은 하나씩 있어야 한다. 당근을 지나치는 경로와 두 선택 경로를 끝까지 확인하고 공터 재방문, 배분 전후 저장 복원, 별똥별 피해 증가도 검사한다.

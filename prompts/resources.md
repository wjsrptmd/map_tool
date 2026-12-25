# 리소스 규격과 제작 기준

[개발 원칙](principles.md) · [코드 동작과 검증](code.md) · [이미지 제작](#이미지-제작) · [별빛 도트](#별빛-도트) · [필드](#필드와-오브젝트) · [사건](#챕터-사건) · [연출](#맵과-이벤트-화면-연출) · [대화](#표정과-대사-연출) · [전투](#파티와-전투) · [화면](#언어와-화면) · [캐릭터](#캐릭터-제작) · [1장](#1장-제작과-확인)

게임 데이터 경로는 `resources/` 기준이다. **`resources/` 전체는 Git 추적 대상에서 제외된다.** 배포할 때 실행 파일과 함께 게임 데이터·번역·이미지·음원을 준비한다. 개인 저장 기록은 배포에서 제외한다.

`prompts/`에는 [이미지 보관 대원칙](principles.md#이미지-보관-대원칙)에 따라 문서와 프롬프트만 둔다. 대본과 생성 기록에서는 `resources/sources/chapter1/`에 있는 1장 제작 원본을 직접 참조한다. 참고용 이미지·영상·음원과 [화풍 비교 화면](../resources/references/scene_spark/pixels.html) 같은 미리보기는 `resources/references/`에 둔다.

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

**적용 후 확인** — 야외와 실내 모두 `cameraZoom=1`에서 루나와 새 리소스를 한 화면에 놓고 비교한다. 색 대비·픽셀 크기·그림자 방향이 어울리는지, 발과 바닥이 맞닿는지, 포커스가 실제 대상과 일치하는지 확인한다. 프레임과 타일 크기는 [캐릭터 제작](#캐릭터-제작)과 [필드와 오브젝트](#필드와-오브젝트)를 따른다.

## 설정과 저장

| 파일 | 핵심 항목 |
|---|---|
| `config/game_config.json` | `startMap`의 챕터와 월드 좌표, `character.id`와 속도, `cameraZoom`(기본 1, 환경설정과 실내외 휠 조작에서 선택한 `cameraZoomPresets` 값 저장), `occlusion.alpha`·`fadeSpeed`, `battleRadius`, `debugMode` |
| `config/start_member.json` | `members`가 시작 편성과 표시 순서다. 첫 ID는 `character.id`와 같아야 한다. |
| `config/combat.json` | 진영 기본값, 캐릭터별 전투 설정, 기술 정의 |
| `config/save_config.json` | 양의 정수 `gameId`와 `slots`. 저장을 사용하려면 두 값 모두 필요하다. 누락된 설정으로 공용 슬롯을 생성하지 않는다. 게임마다 ID를 구분하고 같은 게임의 업데이트에서는 유지한다. |
| `config/user_settings.json` | 버전 1. 언어 `language`, 배경 밝기 `shade`, 전체화면 여부 `fullscreen`, 필드 동료 표시 `showFollowers`, 그림자 효과 `shadowsEnabled`를 저장한다. 마스터 볼륨은 `masterEnabled`와 `masterVolume`, 배경음악은 `musicEnabled`와 `musicVolume`, 효과음은 `effectsEnabled`와 `effectsVolume`, 환경음은 `ambienceEnabled`와 `ambienceVolume`에 저장한다. 동료 표시와 그림자, 소리는 기본으로 켜져 있고 각 음량은 0~100의 정수로 기본값은 100이다. 환경음 설정이 없는 이전 파일은 효과음의 켬·끔과 음량을 환경음 초깃값으로 사용한다. |

`saves/`는 프로젝트 루트에서 `resources/`와 나란히 둔다. 1장은 `gameId=102`, 슬롯 3개다. 첫 슬롯은 `saves/102/slot-01.json`, 백업은 같은 이름 뒤에 `.bak`을 붙인다. [저장과 복원](code.md#사건과-저장)

## 필드와 오브젝트

맵 설정은 `maps/map_info.json`의 `globalConfig`에서 읽는다. 챕터 파일은 `maps/world/chapter{n}/`에 둔다. **맵 파일명은 `y_x`, 사건 좌표는 `[x, y]` 순서**이며 좌표는 0부터 센다.

- `y_x.map`은 `kind-world`, `name`, `width`, `height` 헤더와 단독 `-` 줄 다음에 타일 ID를 하이픈으로 구분해 쓴다. `elevation/y_x.elevation`은 `kind-elevation` 헤더를 쓰고 원본 맵과 같은 크기로 0~255 정수를 채운다. 없으면 높이는 0이다.
- `tiles/{id}/info.json`에는 `id`, `name`, 상대 경로 `image`, `canEnter`를 둔다. ID는 앞의 0까지 폴더명과 일치시킨다. 진입 가능 타일의 `movementEdges`는 `north/east/south/west` 중 중복 없이 지정하고 생략하면 모두 열린다. 진입 불가 타일에는 넣지 않는다. 경사면의 맞닿은 변은 양쪽을 연다.
- `tileSize`는 타일의 기준 폭인 128px이다. 일반 타일은 128×64px, 높은 경사 타일은 128×118px다. 창과 대화창의 크기를 계산할 때는 타일 높이인 64px를 한 단위로 쓴다. 절벽 띠는 정사각형 패널 8개를 가로로 붙인 768×96px다.
- `objects/{id}/info.json`에 `id`, `name`, `image`, `size`, 기준 픽셀 `anchor`, 칸 기준 `sortAnchor`, `collision`, `isOcclusion`을 둔다. 충돌은 폭만큼의 문자열을 높이만큼 쌓고 `0`은 통과, `1`은 차단으로 쓴다. `object_placements.json`에서 맵별 `instanceId`, `objectId`, 점유 영역 좌상단 `position`을 정한다.
- 오브젝트 본체·마당·분할 이미지와 전투 소품은 필드 타일과 같은 배율로 제작한다. 현재 배율은 1이며 `anchor`는 원본 이미지의 픽셀 좌표다.
- `renderParts`의 각 파트는 고유 `name`, `image`, 공통 `anchor`, 점유 범위 안의 `sortAnchor`와 `isOcclusion`을 갖는다. 원본 캔버스와 배치 발을 공유하며 충돌은 본체에만 둔다. 지붕과 벽을 합치면 원본과 같아야 한다. `groundImage`는 충돌·가림에서 제외한다.
- 시작 화면과 필드의 **환경 설정 → 그림자 효과**에서 오브젝트 그림자, 캐릭터 발밑 그림자, 접촉 그림자, 주변광 차폐(AO)를 함께 켜거나 끈다. 전투에도 같은 설정을 적용한다.
- `shadowsEnabled`가 없는 이전 설정에서 `castShadows`, `blobShadows`, `contactShadows`, `ambientOcclusion` 중 하나라도 `false`이면 전체를 끈다. 다음에 환경 설정을 저장할 때는 그림자 항목으로 `shadowsEnabled`만 기록한다.
- 야외에서 본체의 `isOcclusion`이 `true`인 나무·건물 등은 `image`의 불투명한 부분을 기준으로 그림자를 드리운다. 분할 건물도 본체 그림자 하나만 그린다. 접촉 그림자와 AO는 `isOcclusion`이 켜져 있거나 충돌 칸이 있는 물체의 하단 불투명 픽셀과 지형 단차를 사용한다. 실내 방 배경은 제외한다. 별도의 그림자 이미지가 필요하지 않다.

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

### 공통 이벤트 연출

게임은 `resources/maps/world/chapterN/story.json`의 사건별 `lines`를 위에서 아래로 재생한다. `text`가 있는 줄은 확인 입력을 기다린다. 같은 배열에 `action`을 넣으면 대화창을 잠시 걷고 자동으로 실행한다. 한 줄에 한 명령만 쓴다. 대사가 없는 사건도 만들 수 있다. 각 줄에 기존 `when`, `unless` 조건을 붙일 수 있다. 선택지는 조건을 통과한 마지막 대사에서 고르고 뒤에 남은 동작까지 끝낸 후 보상을 확정한다.

아래는 나루가 바위 쪽으로 걸어간 뒤 루나를 돌아보는 예다. 좌표는 현재 맵의 타일 기준이다.

```json
[
  {"action": "move", "actor": "follower:00000121", "to": [14, 12], "seconds": 0.32},
  {"action": "face", "actor": "follower:00000121", "target": "player"},
  {"action": "wait", "seconds": 0.42},
  {"speaker": "character.00000121.name", "text": "story.spark.30"},
  {"action": "move", "actor": "follower:00000121", "to": "origin", "seconds": 0.25}
]
```

| 명령 | 설정과 동작 |
|---|---|
| `face` | `actor`가 `direction` 방향을 보거나 `target` 인물을 바라본다. 둘 중 하나만 지정한다. |
| `move` | `actor`가 `direction`으로 한 칸 걷거나 `to: [x, y]`까지 경로를 찾아간다. `seconds`는 한 칸에 걸리는 시간이다. `to: "origin"`은 독립 이동 중인 동료를 출발점으로 돌려보낸다. |
| `pose` | `actor`의 캐릭터 리소스에서 현재 방향의 `state` 애니메이션을 처음부터 `seconds` 동안 재생한 후 대기 자세로 돌아간다. |
| `hop` | `actor`가 `seconds` 동안 제자리에서 뛰어오른다. `height`는 확대 전 픽셀 단위이며 0 초과 256 이하다. |
| `wait` | `seconds` 동안 기다린다. `illustration`에 챕터 기준 상대 경로를 지정하면 그림만 띄운다. |
| `camera` | 필드 카메라의 중심과 배율을 조절하거나 원래 시점으로 돌아간다. [설정 예시](#맵과-이벤트-화면-연출) |
| `screen` | `seconds` 동안 배경 화면에 `color` 색을 입힌다. 암전과 빛 번짐에 쓴다. |
| `sound` | `cue`에 `resources/ui/ui_config.json`의 `audio`에 등록한 음원 키를 쓴다. 바로 다음 줄로 넘어간다. |
| `audio` | `mix`에 [음악과 환경음 설정](#맵과-이벤트-음악)의 `cues` 키를 쓴다. `null`은 현재 대사의 음향 변경을 해제한다. |

- `actor`와 `target`은 `player`(조작 캐릭터), `event`(현재 사건의 배우), 또는 맵에 있는 인스턴스 ID다. 동료는 `follower:인물ID`, 다른 사건 인물은 `story:사건ID`를 쓴다. `direction`은 `up`, `down`, `left`, `right` 중 하나다. `seconds`는 0 초과 60 이하의 초 단위 값이다.
- 이동은 경계와 출입문을 넘지 않는다. 막힌 길, 현장에 없는 인물, 없는 자세는 로그에 기록하고 다음 줄로 넘어간다. 동료가 따로 걸었으면 다른 인물이 이동하기 전이나 사건 종료 직전에 자동 복귀한다. 조작 캐릭터가 걸으면 동료가 뒤따른다.
- 전투의 `opening.cast`와 `opening.afterCast`에서는 `wait`, `sound`, `audio`, `screen`을 쓴다. 전투가 끝난 뒤 필드에서 재생하는 `victory`에는 인물 동작도 넣을 수 있다. 문과 경계 이동은 기존 전환 규칙을 따른다.
- 1장은 [staging.json](../resources/sources/chapter1/staging.json)에 사건 ID별로 명령을 모은다. 각 번역 키 아래 배열은 그 대사 직전에 삽입한다. `$end`는 마지막 대사 뒤를 뜻한다. 원본을 바꾼 뒤 프로젝트 루트에서 `python -B resources/sources/chapter1/install.py --story-only`를 실행하고 게임을 다시 시작한다. 설치된 [story.json](../resources/maps/world/chapter1/story.json)을 직접 편집해 시험할 수도 있다. 이 경우 다음 설치에서 덮어쓰므로 유지할 내용은 제작 원본에도 반영한다.

### 맵과 이벤트 음악

각 장의 `resources/maps/world/chapterN/audio.json`에서 BGM과 환경음을 따로 지정한다. [1장 적용 파일](../resources/maps/world/chapter1/audio.json)을 직접 편집하고 게임을 다시 시작하면 바로 시험할 수 있다. 음향 명령을 쓰지 않는 장은 이 파일을 생략할 수 있다.

아래는 1장 설정의 일부다. 숲에서는 탐험 음악과 새소리가 들린다. 다리 사건이 시작되면 물소리로 바뀌고, 전투 중에는 물소리를 낮추면서 전투곡을 튼다.

```json
{
  "version": 1,
  "tracks": {
    "trail": {"file": "chapter1/trail.wav", "resume": true},
    "birds": {"file": "chapter1/birds.wav"},
    "brook": {"file": "chapter1/brook.wav"},
    "battle": {"file": "chapter1/battle.wav"}
  },
  "defaults": {"bgmVolume": 68, "ambienceVolume": 42, "fade": 1.15},
  "maps": [
    {"map": [3, 1], "bgm": "trail", "bgmVolume": 90, "ambience": "birds", "ambienceVolume": 53}
  ],
  "events": {"creek": {"ambience": "brook", "ambienceVolume": 52}},
  "battleDefaults": {"bgm": "battle", "bgmVolume": 92, "ambienceVolume": 23, "fade": 0.48},
  "battles": {"creek": {"ambience": "brook", "ambienceVolume": 38, "bgmVolume": 88}},
  "cues": {"quiet": {"bgm": null, "ambience": null, "fade": 0.31}}
}
```

- `tracks`의 키는 자유롭게 정한다. `file`은 `resources/audio/` 기준 상대 경로다. `loop`는 기본값이 `true`이고, `false`이면 한 번 재생한다. `resume`의 기본값은 `false`다. `true`로 두면 같은 장에서 다른 음원으로 전환했다가 돌아올 때 이전 재생 위치를 이어 쓴다.
- 아래 순서대로 **지정한 항목만** 바뀐다. `bgm`과 `ambience`에는 음원 키를 쓴다. `null`은 해당 소리를 끄고, 생략하면 앞 단계 값을 유지한다. `bgmVolume`과 `ambienceVolume`은 각각 0~100으로 기본값은 100이다.
- [ui_config.json](../resources/ui/ui_config.json)의 `audio.enabled`는 전체 소리를 켜고 끈다. 음악·효과음·환경음에 공통으로 적용하는 `audio.volume`은 현재 100이다. 이 키를 생략하면 32가 적용된다.
- 같은 파일의 `audio.selfTestVolume`은 `--demo-self-test`에서만 최종 출력에 곱하는 비율이다. 0~100 사이에서 지정하며 기본값은 10이다. 0이면 자동 검사 중 모든 소리가 꺼진다. 일반 플레이와 저장된 환경 설정에는 영향을 주지 않는다.
- 기준 음량에 마스터 볼륨, 항목별 음량, 장면별 음량을 각각 백분율로 곱한다. 예를 들어 기준 음량이 100이고 마스터 볼륨이 50%, 배경음악이 80%이면 숲의 음악(90%)은 원본 신호의 36%로 재생된다. 마스터 설정이 없는 이전 파일은 전체 소리 켬, 마스터 볼륨 100%로 불러온다.
- `fade`는 두 소리의 전환 시간으로 0~30초이며 기본값은 0.75초다. 0이면 즉시 바뀐다. 다음 장면에 들어갈 때는 그 장면의 전환 시간을 쓴다.

| 순서 | 적용 범위 |
|---|---|
| 1. `defaults` | 장 전체에 쓰는 기본값이다. 지정한 곡이 없으면 무음으로 시작한다. |
| 2. `maps` | `map: [x, y]`는 월드 맵 좌표다. `when`은 필요한 진행 플래그, `unless`는 없어야 하는 플래그다. 일치하는 행을 위에서부터 모두 적용한다. |
| 3. `events` | `story.json`의 사건 ID별로 지정한다. 승리 대사를 포함해 사건이 끝날 때까지 유지한다. |
| 4. `battleDefaults` → `battles` | 접촉 전투와 이야기 전투의 공통값을 먼저 적용하고, 이야기 전투는 전투 ID별 설정을 추가한다. |
| 5. `cues` | 대사 사이의 `audio` 명령으로 선택한다. 새 명령은 기존 명령을 대체한다. 대화가 닫히면 자동으로 해제한다. |

예를 들어 아래 명령을 대사 앞에 넣으면 두 소리가 0.31초 동안 잦아든다. 0.8초 뒤 현재 사건의 소리로 돌아간다. `audio`는 즉시 다음 줄로 넘어가므로 명령을 유지하려면 뒤에 대사나 `wait` 등 시간이 걸리는 연출을 둔다.

```json
[
  {"action": "audio", "mix": "quiet"},
  {"action": "wait", "seconds": 0.8},
  {"action": "audio", "mix": null}
]
```

1장 재설치 후에도 유지하려면 [제작용 audio.json](../resources/sources/chapter1/audio.json)과 [대사별 staging.json](../resources/sources/chapter1/staging.json)을 편집한다. 게임용 WAV를 `resources/sources/chapter1/loops/`에 두고 프로젝트 루트에서 `python -B resources/sources/chapter1/install.py --story-only`를 실행한다. 기존 1장 원음에서 음량과 반복 구간을 다시 가공할 때만 NumPy가 설치된 환경에서 [prepare_audio.py](../resources/sources/chapter1/prepare_audio.py)를 먼저 실행한다. 다른 형식의 음원은 `resources/audio/`에 직접 두고 `file` 경로를 지정한다.

### 맵과 이벤트 화면 연출

챕터 폴더의 [visuals.json](../resources/maps/world/chapter1/visuals.json)에 필드의 조명과 입자 효과를 지정한다. 대사에 맞춘 확대·이동·암전은 [story.json](../resources/maps/world/chapter1/story.json)의 연출 명령으로 넣는다. 두 파일을 직접 바꾸고 게임을 다시 시작하면 재빌드 없이 확인할 수 있다.

아래 예시는 하산 후 숲의 저녁빛과 찻잔 장면의 정적을 표현한다. 이 파일을 생략하면 추가 조명과 입자는 꺼지고 기존의 누락 그림 안내가 유지된다.

```json
{
  "version": 1,
  "missingIllustration": "world",
  "presets": {
    "dusk": {
      "top": [255, 130, 61, 72],
      "bottom": [75, 43, 121, 45],
      "particles": {
        "color": [255, 219, 126, 226], "count": 28,
        "velocity": [9, -12], "size": 3, "sway": 18, "glint": true
      }
    },
    "hush": {"top": [45, 68, 134, 34], "bottom": [25, 31, 90, 56]}
  },
  "maps": [{"map": [3, 1], "when": "descent", "preset": "dusk"}],
  "events": {"spark": "hush"}
}
```

- `maps`는 월드 좌표 `map`과 진행 플래그 `when`, `unless`를 검사한다. 여러 행이 일치하면 마지막 행의 `preset`을 쓴다. `events`는 사건 ID별로 대화 연출 동안 적용할 프리셋을 지정한다. 프리셋 전체가 교체되며, `{}`을 등록하면 해당 장면에서 추가 효과를 모두 끌 수 있다. 기존 `scenes.tint`는 그대로 유지한다.
- 색상은 빨강·초록·파랑·불투명도 순으로 각각 0~255의 정수다. `top`과 `bottom`은 화면 위아래의 색으로 생략하면 투명하다. 조명과 입자는 필드와 인물 위에 그리며 삽화, 초상화와 대화창은 가리지 않는다.
- `particles`를 넣을 때는 `color`와 `count`(0~256)를 지정한다. `velocity`는 초당 이동할 화면 픽셀 [가로, 세로]로 오른쪽과 아래가 양수다. 각 축은 −1024~1024이고 기본값은 [0, −8]이다. `size`는 1~16픽셀, `sway`는 좌우 흔들림 0~256픽셀, `glint`는 밝아질 때 작은 십자 빛을 더할지 정한다. 기본값은 각각 2, 0, false다.
- `missingIllustration`의 기본값 `placeholder`는 삽화를 열지 못하면 검은 바탕에 누락 안내를 표시한다. 1장의 `world`는 그동안 필드 또는 전투 화면과 대화 초상화를 보여 준다. 같은 경로에 삽화가 있으면 언제나 그림이 우선이다.

아래 배열은 사건의 배우에게 시선을 옮기고, 금빛이 번졌다 사라진 뒤 플레이어의 카메라로 돌아오는 예시다.

```json
[
  {"action": "camera", "actor": "event", "zoom": 2.15, "offset": [35, 0], "seconds": 0.66},
  {"action": "screen", "color": [255, 220, 117, 174], "seconds": 0.32},
  {"action": "screen", "color": [0, 0, 0, 0], "seconds": 0.42},
  {"action": "camera", "reset": true, "seconds": 0.45}
]
```

- `camera`는 필드에서만 쓴다. `actor` 또는 맵 안의 타일 좌표 `at: [x, y]` 중 하나를 넣는다. 시작 시점의 발 위치나 칸 중심이 기준이다. `offset`은 확대 전 픽셀 단위의 카메라 중심 이동량으로 기본값은 [0, 0]이다. `zoom`은 0.5~3배이며 기본값은 1이다. 실내와 야외에서 1배는 같은 크기다. 방의 크기와 배경의 투명 여백은 배율에 영향을 주지 않는다. `reset: true`로 복귀할 때는 대상·배율·위치를 생략한다.
- `screen`은 `from`에서 `color`까지 바탕 화면을 물들인다. 시작색을 생략하면 현재 색에서 이어진다. 불투명도 255인 검정색으로 암전하고 `wait` 뒤에 불투명도 0으로 되돌릴 수 있다. 삽화를 유지하며 전환하려면 그 명령에도 `illustration`을 넣는다.
- 두 명령은 `seconds` 동안 자동 재생한 뒤 다음 줄로 넘어간다. 결과는 다음 명령이 바꾸거나 대화가 끝날 때까지 유지한다. 연출 종료 뒤 플레이어의 배율 설정과 필드 색상이 복원된다.

특정 대사 대신 장 제목이나 종료 화면을 띄우려면 `visuals.json`의 `cards`에 대사의 번역 키를 등록한다. 예를 들어 `"cards": {"story.road.9": {"heading": "story.opening.chapter", "title": "story.opening.title", "footer": "story.ending.end", "preset": "nightSky", "fade": 0.64}}`는 1장 마지막 줄에 밤하늘과 장 제목을 띄운다. `heading`, `title`, `footer`는 위·가운데·아래의 번역 키다. `title`을 생략하면 해당 대사의 번역을 쓰고, 위와 아래는 생략할 수 있다. `ink`와 `accent`는 제목과 장식의 RGBA 색상이다. `fade`는 등장 시간으로 0~30초, 기본값 0.6초다. 확인 입력으로 다음 줄에 넘어간다.

1장의 영구 변경은 [제작용 visuals.json](../resources/sources/chapter1/visuals.json)과 [대사별 staging.json](../resources/sources/chapter1/staging.json)에 반영하고 프로젝트 루트에서 `python -B resources/sources/chapter1/install.py --story-only`를 실행한다.

### 표정과 대사 연출

각 장의 [dialogue.json](../resources/maps/world/chapter1/dialogue.json)으로 대화 연출을 바꾼다. 실행본은 `resources/maps/world/chapterN/`에서 읽는다. 파일을 직접 수정하고 게임을 다시 시작해 시험할 수 있다. 기존 대화창 크기와 기본 초상화는 UI 설정을 따른다.

다음은 나루가 출발을 재촉하는 한 줄의 예시다. `defaults`에서 시작해 화자별 `style`과 `lines`의 지정 항목을 차례로 덮어쓴다. 문장을 번역하거나 연출 명령의 순서를 바꿔도 같은 번역 키를 쓰면 표정이 유지된다.

```json
{
  "version": 1,
  "defaults": {"speed": 0, "pause": 0.12, "accent": [255, 212, 113]},
  "speakers": {
    "character.00000121.name": {
      "image": "dialogue/naru.png",
      "frames": {
        "calm": [44, 0, 462, 456],
        "happy": [524, 0, 462, 456]
      },
      "style": {
        "expression": "calm", "speed": 43,
        "voice": "dialogue/pluck.wav", "volume": 23, "interval": 0.103
      }
    }
  },
  "bubbles": {
    "glint": {
      "ink": [231, 146, 33],
      "pixels": ["..#..", ".###.", "#####", ".###.", "..#.."]
    }
  },
  "lines": {
    "story.pack.17": {
      "expression": "happy", "bubble": "glint",
      "emphasis": {"ko": ["별 주우러 가자"], "en": ["catch a star"]}
    }
  }
}
```

| 항목 | 설정 방법 |
|---|---|
| `speakers` · `lines` | 각각 이야기의 `speaker`와 `text` 키를 쓴다. 전투의 첫 시전과 승리 대사에도 적용된다. 일반 NPC 대화는 화자별 설정까지 적용된다. |
| `image` · `frames` | 챕터 기준 상대 경로로 시트를 지정한다. 각 표정은 시트의 [왼쪽, 위, 너비, 높이] 픽셀 좌표나 개별 PNG 경로다. 표정 이름은 자유롭게 정한다. |
| `expression` | 화자의 `frames` 키다. `null`이면 UI의 기본 초상화로 돌아간다. |
| `bubble` | `bubbles`의 아이콘 키다. `null`이면 숨긴다. `pixels`는 가로·세로 각각 1~20칸인 직사각형이다. `#`은 `ink` 색, `.`은 빈칸이다. |
| `speed` · `pause` | 초당 0~300글자, 문장부호에서 추가로 쉴 시간 0~2초다. 기본값은 0과 0.12초다. 속도 0은 즉시 전체를 표시한다. |
| `emphasis` · `accent` | 언어 코드별로 강조할 구절을 배열에 넣는다. 번역문에 일치하는 모든 곳에 적용한다. 색상은 빨강·초록·파랑 순으로 각각 0~255다. |
| `voice` · `volume` · `interval` | 챕터 기준 상대 경로의 짧은 말하기 효과음, UI 전체 음량에 대한 비율 0~100, 최소 재생 간격 0.03~2초다. 기본 음량은 30, 간격은 0.105초다. `voice: null`로 해당 줄을 무음 처리한다. |

1장은 [제작용 dialogue.json](../resources/sources/chapter1/dialogue.json)과 [표정·효과음 폴더](../resources/sources/chapter1/dialogue)를 편집한다. 폴더 바로 아래의 PNG, WAV, OGG 파일을 설치한다. 제작 원음은 `raw/`에 보관한다. 기존 효과음을 다시 다듬을 때만 [가공 스크립트](../resources/sources/chapter1/dialogue/prepare.py)를 사용한다. 루나의 [여섯 표정](../resources/sources/chapter1/dialogue/luna.png)은 가로 462px, 세로 456px로 표시한다. 좌상단 x는 41, 521, 1019이고 y는 2와 514다. [표정 시트 제작 기록](luna_hairpins/ribbon_b.imagegen.json) · [필드와 머리 장식을 맞춘 기록](luna_hairpins/field_ribbon.imagegen.json)

루나의 기본 표정은 [B안](../resources/references/luna_hairpins/calm_options.png)이다. 푸른 눈을 자연스럽게 뜨고 상대를 또렷이 바라본다. 눈썹에는 힘을 빼고 입은 짧게 다문다. 일상적인 질문과 농담에는 기본 표정을 유지한다. 기쁠 때는 눈을 감고 가볍게 웃고, 놀랄 때는 눈을 크게 뜨고 입을 살짝 벌린다. 쑥스러우면 옆을 보고 뺨을 옅게 붉힌다. 걱정할 때는 눈꼬리와 입꼬리가 처지고, 결의를 드러낼 때는 눈썹을 모으고 입을 꾹 다문다. 대사별 설정에서 표정을 생략하면 화자의 기본 표정을 쓴다. [게임 속 대화](../resources/references/luna_hairpins/chapter1.html)

프로젝트 루트에서 `python -B resources/sources/chapter1/install.py --story-only`를 실행하면 다음 설치에도 변경이 유지된다. 실행본만 직접 편집했다면 설치 전에 제작용 파일에도 같은 내용을 반영한다.

### 장면 일러스트

장면 전체를 그릴 때는 `story.json`의 각 대사에 `"illustration": "illustrations/01.png"`처럼 해당 챕터 폴더 기준의 상대 경로를 넣는다. 절대 경로와 상위 폴더 참조는 허용하지 않는다. 일반 대사와 전투의 `opening.cast`, `opening.afterCast`, `victory`에서 같은 형식을 쓴다. 같은 그림이 이어지는 대사마다 경로를 넣고, 평소 화면으로 돌아갈 대사부터 생략한다. [표시와 누락 처리](code.md#필드-메뉴와-언어)

1장에서는 [illustrations.json](../resources/sources/chapter1/illustrations.json)에서 그림과 표시 구간을 함께 정한다. [대본의 번호](../story/chapter1_story.md#일러스트-목록)에 맞춰 [원본 폴더](../resources/sources/chapter1/illustrations/)에 한·영 공용 PNG를 넣는다. 그림은 1672×941을 기준으로 하며 중요한 손동작과 소품을 화면 위쪽 3분의 2에 배치했다. [초기 제작 기록](chapter1_illustrations.imagegen.json) · [별핀과 리본 적용 기록](luna_hairpins/field_ribbon.imagegen.json) · [이전 B안 제작 기록](luna_hairpins/ribbon_b.imagegen.json) · [이전 A안과 손끝 연출 제작 기록](luna_hairpins/c_curl.imagegen.json) · [이전 장면 제작 기록](luna_hairpins/chapter1.imagegen.json)

[제1장 원화와 게임 화면](../resources/references/luna_hairpins/chapter1.html)에서 루나의 짧은 은백색 머리와 파란 리본, 금색 네 갈래 별핀, 망토의 하늘색 테두리를 확인한다. 01에서는 검지 끝에 작은 불꽃을 피워 주전자를 데운다. 06에서는 같은 손끝을 찻잔 밑에 대지만 불씨가 생기지 않는다. 07의 두 장은 찻물 안쪽만 다르다. 물결이 잦아들면 찻잔에 루나의 별핀과 나루의 붉은 매듭이 또렷하게 비친다. 루나의 머리가 보이지 않는 00, 04, 05, 09는 기존 그림을 유지한다.

| 항목 | 적용 방법 |
|---|---|
| `file` | 원본 폴더의 PNG 파일명이다. 같은 이름으로 교체하면 구간을 유지한다. |
| `from`, `through` | 시작과 끝 대사 키를 모두 포함한다. 끝을 생략하면 한 줄이다. 장면 안의 `wait`와 `screen`에도 그림이 유지된다. |
| `leadIn`, `hold` | 각각 첫 대사 전과 마지막 대사 후에 대화창을 숨기고 그림만 보여 주는 시간이다. 생략하면 바로 진행한다. 지정할 때는 0초 초과 60초 이하다. |
| `after`와 `hold` | 대사 없이 한 장만 보여 줄 때 쓴다. 지정한 대사를 넘긴 직후 `hold`초 동안 표시한다. |
| `fadeOut` | `true`로 설정하면 구간 직후의 `screen`에도 그림을 유지한다. 색과 전환 시간은 [staging.json](../resources/sources/chapter1/staging.json)에서 정한다. |

```json
[
  {"file": "07_ripple.png", "from": "story.spark.40", "leadIn": 0.75},
  {"file": "07.png", "from": "story.spark.41", "hold": 0.95},
  {"file": "08.png", "after": "story.fall_cast.2", "hold": 1.35}
]
```

07은 물결이 잦아들면서 두 얼굴이 보인다. 08은 첫 시전의 마지막 말과 실제 발사 사이에만 나온다. 09는 공터를 처음 조사할 때 나타난다. 11은 마지막 대사 뒤에도 1초간 찻잔을 보여 주고 그 그림 위에서 어두워진다.

- [스토리만 설치](#1장-제작과-확인)하면 원본 PNG와 구간 설정을 `resources/maps/world/chapter1/illustrations/`와 `story.json`에 반영한다. 실행 파일은 그대로 쓴다. 00과 01 사이의 오프닝 전환은 `opening.json`에서 설정한다.
- 설치 시 파일 누락, 잘못된 대사 키, 서로 겹치거나 다른 사건이나 전투 단계에 걸친 범위를 검사한다. 카메라와 캐릭터 동작은 그림 구간 전후로 옮긴다. 기존 `dialogue.py`의 단일 행 지정 방식인 `|illustration=NN`도 쓸 수 있다. 같은 대사를 두 곳에 설정하면 설치가 중단된다.

## 파티와 전투

- 파티 멤버는 문자열 ID 또는 `id`, `classId`, `stats`, `resources`, `skills`를 가진 객체다. 능력치는 `str/agi/vit/end/int/wil`이다. `resources.hp`와 `resources.mp`에 `current`와 `max`, MP에는 `regenPerTurn`도 지정한다. HP 최대치는 양수, MP 최대치와 회복량은 0 이상이다. 현재치는 0부터 최대치까지다.
- `config/combat.json`은 필수다. `defaults.ally`와 `defaults.enemy` 각각에 `maxHp`, `maxMp`, `attack`, `defense`, `magic`, `resistance`, `agi`, `move`, `basicAttack`을 지정한다. 기본 공격을 포함한 모든 기술을 `skills`에 정의한다. 인물별 기술 목록에서도 중복과 미등록 참조를 거부한다.
- 구형 1장 묶음을 갱신할 때는 생략했던 `agi`에 아군 5, 적군 3을 지정한다. 기본 공격 정의가 이전 실행 파일에만 있었다면 해당 기술의 효과·비용·사거리를 옮긴다. 저장 기록을 이어 쓰려면 기존 게임의 ID를 유지한다. 예전에 설정을 생략해 `saves/1/`에 저장했다면 해당 기록의 게임을 확인하고 그 게임에만 1을 지정한다.
- `combat.json` 버전 1에서 `characters.{id}`가 `defaults.ally/enemy`보다 우선한다. 민첩은 파티의 `stats.agi`를 먼저 쓴다. `basicAttack`에는 `strike` 또는 `spell` 기술 ID를 넣는다. 보유 `skills`는 표시 순서대로 쓰며 빈 목록은 허용하고 중복·미등록 ID는 거부한다.
- `skills.{id}`의 필수값은 공격 방식 `mode`, 판정 `effect`, MP 비용 `cost`(0 이상), 사거리 `range`(1 이상)다. `primary`는 최대 하나로 기본값은 `none`이다. `power`와 `canAttackAfterMove`의 기본값은 각각 0과 `true`다. `usesHeart`가 참인 기술은 피해 계산 시 위력에 시전자의 마음 수치를 더한다.
- `heal`은 최대 HP까지 회복하고 `cover`는 인접 아군을 엄호한다. `empower/expose`는 각각 다음 공격·받는 피해에 위력을 더한다. `haste/slow`는 대상의 행동 종료까지 이동력을 보정한다. 같은 보정은 마지막 값으로 교체한다.
- 고정 전장은 `battles/map_pool.json` 버전 1에 풀과 맵을 등록한다. `battles/maps/{id}/map.json` 버전 2에는 크기, 타일, 차단 칸, 이동 비용, 높이·경사, `playerSpawns/enemySpawns`를 둔다. 시작 칸은 통행 가능한 서로 다른 칸으로 잡고 `requireSpawnConnectivity`에 따라 연결성을 검사한다. [전투 동작](code.md#전투)
- 고정 전장에서는 `map_pool.json`의 `maps.<id>.props` 항목에 `"castShadow": true`를 지정한 소품만 방향성 그림자를 드리운다. 생략하면 꺼진다. 1장 설치 시 필드 원본의 `isOcclusion` 값을 반영한다. 접촉 그림자와 AO는 이 소품들과 이동 불가 칸의 소품에 적용한다. 전투도 필드와 같은 환경 설정을 따른다.

### 공격 방식과 연출

[전투 설정](../resources/config/combat.json)의 `skills`에 원하는 ID로 기술을 추가한다. [한국어](../resources/locales/ko/skills.json)와 [영어](../resources/locales/en/skills.json)의 `skill.{id}.name`과 `skill.{id}.description`을 채우고 `basicAttack` 또는 보유 `skills`에 연결한다. 실행 파일은 그대로 두고 변경한 묶음으로 게임을 다시 시작한다.

| 항목 | 의미 |
|---|---|
| `mode` | `melee`는 근접 동작, `projectile`은 투사체 이동, `instant`는 선택한 대상 위치에 바로 발현한다. 빈칸은 선택할 수 없다. |
| `effect`, `primary`, `power` | 물리 `strike`와 마법 `spell`은 각각 공격력과 마력에 주 능력치와 위력을 더하고 방어력과 저항력을 뺀다. 회복·보조 판정도 같은 방식으로 연출과 따로 지정한다. |
| `range`, `radius` | 사거리는 시전자에서 중심 대상까지의 거리다. 반경은 대상에서 주변까지의 맨해튼 거리다. 생략하거나 0이면 단일 대상, 1이면 중심과 상하좌우다. 시전자를 제외한 대상 진영에만 한 번씩 적용한다. 엄호 기술은 단일 대상만 허용한다. |
| `cast` | 시전 시간(초). 생략하면 근접은 공격 모션의 타격 시점, 다른 두 방식은 0초를 쓴다. |
| `travel`, `arcHeight`, `acceleration` | 투사체만 사용한다. 비행 시간(초)은 양수로 지정한다. 최대 곡사 높이(px)와 가속 정도(0~0.99)는 기본 0으로 직선 등속 이동한다. 명중은 시전과 비행 시간이 지난 시점이다. |
| `visual` | 선택 사항이다. `battles/effects/{visual}/effect.json`을 불러온다. 같은 폴더를 여러 기술이 공유할 수 있다. |

예를 들어 아래 기술은 4칸 안의 적을 골라 주변 1칸까지 공격한다. 직사로 바꾸려면 `arcHeight`를 0으로 놓는다. 위치 발현은 `mode`를 `instant`로 바꾸고 `travel`, `arcHeight`, `acceleration`을 뺀다.

```json
{
  "mode": "projectile",
  "effect": "spell",
  "primary": "intelligence",
  "power": 5,
  "cost": 3,
  "range": 4,
  "radius": 1,
  "cast": 0.14,
  "travel": 0.53,
  "arcHeight": 24,
  "visual": "ember"
}
```

#### 효과 폴더

[불꽃 연출 예시](../resources/battles/effects/ember/effect.json)와 [빛 연출 예시](../resources/battles/effects/starlight/effect.json)를 참고한다. 새 폴더에 `effect.json`과 PNG 시트를 둔다. `layers`의 순서대로 그린다.

- `phase`는 `cast`(시전), `flight`(비행), `impact`(명중 후) 중 하나다. 재생 시간이 없는 단계는 건너뛴다. `duration`은 명중 후 재생 시간으로 기본 0.38초다.
- 각 레이어에 파일명 `image`와 한 프레임 안의 기준점 `anchor: [x, y]`를 지정한다. `frames`는 전체 프레임 수로 기본값은 1이다. `columns`는 한 행에 들어갈 수로 기본값은 전체 프레임 수다. 같은 크기의 프레임을 왼쪽에서 오른쪽으로 채우고 다음 줄로 넘어간다. 마지막 행의 남는 칸도 확보한다.
- `at`은 `source`, `moving`, `target`을 지원한다. 시전·비행·명중 단계의 기본 위치가 각각 이 순서다. `sourceHeight`와 `targetHeight`는 발에서 위로 잰 기준 높이로 기본 44px, 36px이다. 바닥 효과는 `targetHeight`를 0으로 둔다.
- `blend`는 기본 `alpha`, 발광용은 `add`다. 오른쪽을 향한 그림에 `orient: true`를 지정하면 비행 방향에 맞춰 회전한다. `stretch: true`는 오른쪽 끝을 기준점으로 둔 꼬리 그림을 시전자부터 현재 위치까지 늘린다.
- `aboveBars`는 체력바 앞에 그릴지 결정한다. `lean`과 `bounce`는 전용 동작이 없는 시전자와 피격자의 반동 크기를 칸 단위로 정한다. 기본값은 0이다.

이전 묶음의 개별 `projectile` 값은 제거하고 각 기술에 `mode`를 지정한다. 1장 [설치 원본](../resources/sources/chapter1/skills.json)과 [시트 내보내기 도구](../resources/sources/chapter1/BakeEffects.ps1)는 제작용이다. 게임은 배포된 설정과 시트만 읽는다. 다른 게임의 효과를 추가할 때 이 도구를 수정할 필요가 없다.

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
- 대화용 초상화는 중학생 또래의 정면 상반신을 그린다. 귀 끝까지 들어오는 1254×1254 투명 PNG에 눈높이를 맞춘다. 루나의 외형은 [초기 스프라이트](../resources/characters/00000001/previews/luna_128.png)와 [기본 초상화](../resources/sources/chapter1/portraits/luna.png)를 기준으로 한다. 짧은 은백색 머리의 끝이 볼과 목 옆에서 가볍게 뻗친다. 정면에서 보았을 때 화면 오른쪽 귀 아래에 금색 네 갈래 별핀으로 파란 리본을 고정한다. 필드와 마찬가지로 대화, 타이틀, 스토리 일러스트에도 머리띠를 그리지 않는다. 기본 표정은 차분하고 또렷한 B안이다. 나루는 [루나의 대화 초상화](../resources/references/field_ui/dialogue_luna.png)에 도트 크기와 선 굵기, 머리카락의 명암을 맞춘다. 호박색 눈과 바깥으로 뻗는 짧은 머리, 정수리의 둥글게 말린 머리카락과 두 개의 술이 달린 붉은 매듭을 살린다. 나루는 루나보다 조금 더 활짝 웃으며 말한다. 나루의 얼굴에는 주근깨를 넣지 않는다. [루나 대화 화면](../resources/references/field_ui/dialogue_luna.png) · [나루 대화 화면](../resources/references/field_ui/dialogue_naru.png) · [일러스트 생성 프롬프트](dialogue_portraits.imagegen.json)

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
- 1장 타이틀은 [2번 굵은 도트](../resources/references/scene_spark/spark-pixel-2.png) 스타일을 쓴다. [타이틀 원화](../resources/sources/chapter1/title_source.png) 속 루나는 화면 오른쪽에서 검지만 펴고 그 끝에 닿은 별을 바라본다. 머리끝과 리본, 망토가 바람에 흔들린다. 대화 초상화도 [같은 리본과 별핀을 단 모습](../resources/ui/portraits/luna.png)을 쓴다. [얼굴 수정 프롬프트](title_pixel_2/title.imagegen.json) · [게임 화면](../resources/references/title_pixel_2/in-game.png) · [이전 디자인의 8초 영상](../resources/references/title_pixel_2/title-motion.mp4) · [레이어 생성 프롬프트](title_pixel_2/animation.imagegen.json)
- 1장에서는 1672×941 크기의 배경 `title.png`, 투명 인물 `title_actor.png`에 같은 크기의 반쯤 감은 눈 `title_blink_half.png`, 감은 눈 `title_blink_closed.png`를 같은 좌표에 맞춘다. 게임이 별과 반사광을 따로 그린다. 검지 끝에 별 아래쪽이 닿도록 중심을 `[910, 251]`, 반지름을 49, 반사광 위치를 `[911, 280]`으로 정한다. `bob`을 0으로 두어 별은 제자리에서 반짝인다.
- `title_logo_{code}.png`는 투명 PNG다. 한국어는 ‘별의 마녀 / 루나’, 영어는 ‘Luna, / the Star Witch’ 두 줄로 이름을 크게 쓴다. 해당 언어 로고가 없으면 `ui.title.name`을 그린다.
- `title_scene.json` 버전 1의 `periodSeconds`는 양수이며 기본 8초다. 1장은 한 주기에 별과 호흡이 두 번 반복된다. `star.enabled`를 끄거나 `star`를 빼면 별·입자·반사광이 함께 사라진다. 켤 때는 `center/reflection/radius/bob`을 둔다.
- `wind`는 영역·고정점·끝점과 휘어짐을, `breathing`은 양 어깨·반경·상승량을 지정한다. `blink.eyes`에 눈 영역을 맞추고 `phases`(주기 비율)와 `starts`(초) 중 하나로 시점을 정한다. 1장은 20%·78.5% 지점에서 각각 0.19초간 깜빡인다.

## 캐릭터 제작

`sprites/{동작}/front.png`와 `back.png`는 투명 PNG다. 같은 크기의 프레임을 간격 없이 가로로 잇는다. 정지 한 장은 `frames: 1`, `fps: 0`으로 정의할 수 있다. 앞은 화면 왼쪽 아래, 뒤는 왼쪽 위를 향하고 수평 반전으로 네 방향을 맞춘다. 각 방향에 `image/frames/fps/loop`를 두고 `frameAnchors`를 쓰면 프레임 수와 맞춘다.

기준 프레임은 `character_info.json`의 128×128px이다. `cameraZoom`이 1이면 원본 한 프레임을 설계 화면에 1:1로 그린다. 시트 폭을 `frames`로 나눈 한 프레임의 폭과 시트 높이는 기준 크기의 동일한 양의 정수 배여야 한다. 현재 소품을 포함한 캐릭터 정의 22종은 모두 기준 크기를 쓴다. 루나·나루의 한 방향 대기 시트는 14464×128px, 4프레임 시트는 512×128px다. `anchor`, `frameAnchors`, `collisionRadius`, 상태창 크롭은 128×128 기준 픽셀로 적는다.

| 1장 인물 | 외형과 장비 | 시작 능력과 기술 |
|---|---|---|
| 루나 `00000001` | [은백색 단발과 파란 리본, 금색 별핀](../resources/characters/00000001/previews/luna_128.png), 푸른 눈, 푸른 망토, 닫힌 갈색 옆가방 | HP 40, MP 12, 민첩 14. 파이어볼에서 별똥별로 변경 |
| 나루 `00000121` | 바깥으로 뻗친 흰 단발, 호박색 눈, 붉은 리본, 청록 망토, 갈색 백팩 하나 | HP 42, MP 12, 민첩 10. 치유의 손길만 보유 |

루나와 나루는 작은 흰여우 귀와 꼬리 하나가 있다. 필드 대기 키는 두 사람 모두 귀 끝부터 부츠 밑까지 102픽셀이다.

루나는 실내·야외와 전투에서 [초기 스프라이트](../resources/characters/00000001/previews/luna_128.png)를 쓴다. [필드 대기와 걷기](../resources/characters/00000001/previews/luna_idle_walk.gif)는 빈손이다. 전투가 시작되면 [지팡이 소환](../resources/references/luna_128/ribbon_staff.gif)을 한 번 재생한다. 푸른 불빛이 수정 지팡이로 변하고 루나는 지팡이를 두 손으로 잡는다. 전투 대기(`battle_idle`), 이동(`battle_walk`), 피격(`battle_hurt`) 중에도 지팡이를 유지한다. [타이틀과 스토리 일러스트 및 대화 초상화](../resources/references/luna_hairpins/chapter1.html)에도 초기 루나의 짧은 은백색 머리와 파란 리본, 금색 네 갈래 별핀을 적용했다.

[초기 제작 원화](../resources/characters/00000001/sources/)와 [생성 기록](../resources/characters/00000001/sources/luna_128.imagegen.json)을 참고한다. [초기 설치본](../resources/backup/chapter1-20261225-015742/characters/00000001/)에는 `character.json`, 앞뒤 시트 8장, 미리보기 1장이 들어 있다. 루나의 필드와 전투에는 [눈매 비교](../resources/references/luna_128/field_eyes/comparison.png)에서 채택한 [A안](../resources/references/luna_128/field_eyes/A.png)을 쓴다. 필드 정면 대기에서 눈을 뜬 104개 프레임과 걷기 4개 프레임의 눈을 교체했다. 눈을 깜빡이는 9개 프레임과 뒷모습은 그대로 유지한다. [제작 기록](luna_hairpins/field_eyes.imagegen.json)에 걷기 프레임별 위치를 적었다.

[전투 원화](../resources/characters/00000001/sources/ribbon_staff/)와 [제작 기록](luna_hairpins/ribbon_staff.imagegen.json)을 함께 관리한다. [Pack.ps1](../resources/characters/00000001/sources/ribbon_staff/Pack.ps1)의 `-OutputDirectory`에 새 폴더를 지정하면 전투 시트 8장과 미리보기가 만들어진다. 전투 시작 자세와 눈매는 현재 필드 대기 시트에서 가져온다. 소환, 대기, 이동, 피격 중 눈을 뜨는 12개 프레임에는 같은 A안을 쓴다. 소환 중에 눈을 감는 동작과 대기 중 깜빡임, 피격 표정은 유지한다. 전투 이동은 [꼬리 레이어](../resources/characters/00000001/sources/gold_pins/luna_tail_idle_128.png)의 0번과 11번을 번갈아 쓴다. [절반 속도 미리보기](../resources/references/luna_128/ribbon_staff_slow.gif)에서 앞뒤 동작을 확인할 수 있다.

<details>
<summary>이전 A안 스프라이트 제작 자료</summary>

[복원 직전의 A안](../resources/backup/chapter1-20261225-110208/characters/00000001/)에는 교체한 파일 10개가 있다. A안 전용 [소환 시트](../resources/backup/chapter1-20261225-110834/characters/00000001/sprites/battle_enter/)와 [전투 이동 시트](../resources/backup/chapter1-20261225-110834/characters/00000001/sprites/battle_walk/)는 따로 백업했다.

A안 루나의 기본 장비는 [01번 푸른 수정 지팡이](../resources/references/luna_hairpins/01_crystal_staff.png)다. 짙은 남색 자루에 별도 손잡이나 감은 천을 두지 않는다. 작은 하늘색 수정 아래와 자루 맨 아래만 은색으로 마감한다. [필드와 전투 동작](../resources/references/luna_hairpins/field_summon.gif)처럼 실내와 야외에서는 빈손으로 다닌다. 전투가 시작되면 손에 모인 푸른 빛이 지팡이로 변하고, 루나가 두 손으로 비스듬히 겨눈다. 망토의 별무늬와 금색 마름모 장식은 유지한다. 나루는 기본형에서 손을 비운다.

[나루와 루나의 필드 모습](../resources/references/luna_hairpins/field.png)처럼 루나의 귀와 머리 가장자리에는 옅은 연보라색을 쓰고 망토는 차분한 남색으로 그린다. 검은 윤곽선은 생략한다. 머리끝과 흰 꼬리 사이에 남색 망토가 보이도록 한다. 두 사람의 필드 대기 키는 귀 끝부터 부츠 밑까지 각각 102픽셀이다.

루나의 [게임용 원화](../resources/characters/00000001/sources/gold_pins)에서 필드 대기는 [A안](luna_hairpins/untied_hair.imagegen.json)의 첫 열을 옮긴 `luna_idle_bob_128.png`, 걷기는 `luna_field_bob_128.png`를 쓰고, 눈 깜빡임(`luna_blink_soft_128.png`)과 지팡이 도입 전의 꼬리 동작(`luna_tail_idle_128.png`)을 따로 합성한다. 걷는 동안 꼬리는 0번과 11번을 번갈아 쓴다. 전투 소환(`luna_battle_enter_bob_128.png`), 대기·피격(`luna_battle_bob_128.png`), 이동(`luna_battle_walk_bob_128.png`) 원화에는 꼬리가 포함된다. 나루와 다른 캐릭터·오브젝트·지면의 원화 및 생성 설정은 `sampleImages/world2x/`에 둔다. `danbi_*`는 이전 제작 자료다. [A안 동작 시트](../resources/backup/chapter1-20261225-110208/characters/00000001/previews/luna_128.png)에서 여섯 동작의 앞뒤 크기·색·발 위치와 반전 방향을 확인한다.

[루나 생성 기록](luna_hairpins/c_curl.imagegen.json), [걷기 보정 기록](luna_hairpins/walk.imagegen.json), [나루와의 걷기 비교](../resources/references/luna_hairpins/walk_luna_naru.gif), [동작 시트 생성 스크립트](../resources/characters/00000001/sources/gold_pins/Pack.ps1)를 함께 보관한다. Windows용 PowerShell 7.4 이상에서 스크립트의 `-OutputDirectory` 인수로 새 폴더를 지정하면 설치본을 덮어쓰지 않고 12장과 미리보기를 만든다.

</details>

| 동작 | 프레임과 속도 | 발 앵커와 동작 기준 |
|---|---|---|
| 루나 `idle` | 113장, 14.4fps | (70, 124). 3초 대기 후 2회 왕복한다. 한 왕복은 2.5초다. |
| 나루 `idle` | 113장, 35fps | (70, 124). 2초 대기 후 3회 왕복한다. 한 왕복은 약 1.03초다. |
| `walk` | 4장, 8fps 반복 | (64, 120). 양발을 번갈아 내딛고 반대쪽 팔을 내민다. |
| `battle_enter` (선택) | 루나 5장, 6fps 한 번 | (64, 120). 빈손 → 집중 → 불빛 → 지팡이 소환 → 두 손으로 잡기. |
| `battle_walk` (선택) | 4장, 8fps 반복 | (64, 120). 루나는 지팡이를 두 손으로 잡고 걷는다. 전용 동작이 없는 방향에서는 일반 걷기를 쓴다. |
| `battle_idle` | 4장, 4fps 반복 | (64, 120). 발을 고정하고 가볍게 호흡한다. |
| `battle_hurt` | 4장, 10fps 한 번 | (64, 120). 움찔 → 최대 반동 → 중심 회복 → 대기 복귀를 담는다. 수치·효과·쓰러짐은 넣지 않는다. |

**전투 진입** — 캐릭터의 `character.json`에서 `animations.battle_enter`의 `front`와 `back`에 각 방향의 `image`, `frames`, `fps`, `loop: false`를 지정한다. 한 번 재생하는 시간은 기본 속도에서 `frames / fps`초다. 해당 방향의 동작을 생략하면 `battle_idle`로 시작한다. 루나의 소환 동작 첫 장은 필드 대기 자세의 발을 전투 기준점에 맞춘 것이다.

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
- **층 이동** — 루나·지도 할아버지·낚시꾼 집의 위층은 각각 `5_3.map`·`5_2.map`·`5_11.map`이다. 두 층 모두 오른쪽 모서리(`houses.py`의 `stair_origin`)에 계단을 별도 오브젝트로 배치한다. 배경에는 계단 그림이나 충돌을 넣지 않는다. [1층 제작 기록](interior_stairs.a.imagegen.json) · [2층 제작 기록](interior_stairs.imagegen.json) · [세 집의 실제 화면](../resources/references/interior_stairs/applied_a/houses.png) · [계단 이동](../resources/references/interior_stairs/applied_a/luna_stairs.png)
  - **1층** — `00000154`와 `00000158`은 양옆에 벽과 손잡이가 있는 [A안](../resources/references/interior_stairs/studies/A.png)의 계단 그림(194×342px)을 공유한다. 기준점은 `[117, 254]`, 위쪽 디딤판의 발 위치는 `[145, 49]`다. `stairs.base`인 Y2에서 Y1을 거쳐 Y0까지 높이 0→1→2로 걷는다. 클릭은 가리킨 칸까지만 이동하고 꼭대기에 도착하면 층이 바뀐다.
  - **발 위치** — `stairs.baseOffset`은 아래쪽 바닥 칸의 중심에서 첫 단 앞까지의 보정값으로 이 계단은 `[40, -8]`을 쓴다. 생략하면 `[0, 0]`이다. `stairs.topOffset`은 높이를 반영한 꼭대기 칸 중심에서 위쪽 디딤판까지의 보정값으로 `[28, -205]`를 쓴다. 보행과 클릭 모두 두 지점 사이를 같은 비율로 보간한다. 클릭 다각형은 위쪽 디딤판의 발 위치를 기준으로 한다.
  - **지도 할아버지 집** — 계단과 겹치지 않도록 지구본 서랍장을 안쪽 벽으로 옮겼다. 배경 `00000132`를 교체하면 가구의 충돌 칸과 `globe`의 조사 위치·범위·테두리를 함께 확인한다.
  - **2층** — 꼭대기에 도착하면 별도 상호작용 없이 입구 앞 마루(Y1)에서 방 안쪽(`down`)을 바라본다. 짧은 난간과 내려가는 디딤판이 있는 입구(`00000159`, 128×84px, 기준점 `[64, 50]`)는 충돌이 없는 한 칸(Y0)이다. 난간도 클릭할 수 있다. 앞이나 옆에서 입구 칸으로 이동을 마치면 내려간다(`stepOn: true`).
- **제작 원본** — `resources/sources/chapter1/`에서 `dialogue.py`는 한·영 대사와 효과(`stars/blackout/healing/pickup/threads`), `scenario.py`는 사건·전투·검사 경로, `world.py`·`village.py`·`houses.py`는 지형·연결·출입구, `install.py`는 설치·수치·번역을 맡는다. 당근 획득에는 `pickup`, 바위 회상에는 `threads`를 지정한다. 타이틀 변경을 재설치 후에도 유지하려면 `resources/sources/chapter1/` 원본에도 반영한다.

기존 리소스와 루나 팩이 설치된 프로젝트의 루트에서 다음 명령으로 대사와 표정·말하기 효과음, 사건, 장면 일러스트와 화면 연출, BGM과 환경음을 갱신한다. `--story-only`는 맵·건물·전투 수치를 유지한다. 전체 설치 명령인 `python -B resources/sources/chapter1/install.py`를 실행하면 시작 설정·맵·건물·전투·타이틀도 갱신한다. 두 방식 모두 기존 파일의 내용이 바뀔 때만 변경 전 파일을 `resources/backup/chapter1-날짜-시각/` 아래에 원래 폴더 구조대로 보관한다.

```powershell
python -B resources/sources/chapter1/install.py --story-only
```

[자동 검사](code.md#변경-후-검증)에서 열 채의 현관 출입·조사, 세 집의 계단 왕복과 층별 저장·복원, 두 전투의 패배와 재도전, 첫 시전 비용·피해와 치유량을 확인한다. 마지막 기록 복원 후 루나는 별똥별, 나루는 치유의 손길을 보유하고 지도·솔가지·별의 돌·소개장은 하나씩 있어야 한다. 당근을 지나치는 경로와 두 선택 경로를 끝까지 확인하고 공터 재방문, 배분 전후 저장 복원, 별똥별 피해 증가도 검사한다.

### 1장 전투 조정과 진행 검수

다음 세 파일은 `resources/sources/chapter1/`에 있다. 원본을 바꾸고 프로젝트 루트에서 설치하면 같은 실행 파일로 확인할 수 있다.

| 파일 | 조정 항목 | 설치 결과 |
|---|---|---|
| [balance.json](../resources/sources/chapter1/balance.json) | `characters` 아래에 캐릭터 ID와 바꿀 수치만 지정한다. 산늑대의 공격력은 `00000123.attack`이다. | [combat.json](../resources/config/combat.json)의 인물별 설정에 병합한다. |
| [directions.json](../resources/sources/chapter1/directions.json) | `journal`에 위치, 사건 조건, 한·영 문구를 적는다. `waitHere`에는 동행을 멈추고 지정 위치에서 기다리는 인물의 사건 ID를 적는다. | [story.json](../resources/maps/world/chapter1/story.json)의 장면과 사건, 두 언어의 `chapter1.json`에 반영한다. |
| [playtest.json](../resources/sources/chapter1/playtest.json) | `balance`는 전투별 허용 범위, `strategies`는 경로별 우선 기술, `checks`는 사건 직후 검증하는 조건이다. | [story_test.json](../resources/maps/world/chapter1/story_test.json)의 검사 단계에 반영한다. |

전투 수치까지 반영할 때는 다음 명령을 쓴다. `--story-only`만 사용하면 기존 전투 수치를 그대로 둔다. 기술 비용·범위·위력은 [공격 방식과 연출](#공격-방식과-연출)을 따른다.

```powershell
python -B resources/sources/chapter1/install.py --story-only --apply-balance
.\x64\Release\map_tool.exe --demo-self-test
```

**수첩과 동행**

- 예를 들어 `{"id":"hill","map":[4,2],"when":"wish","unless":"pack","ko":"언덕 위 파란 지붕 집에 들러 나루를 찾아보자.","en":"Look for Naru in the blue-roofed house on the hill."}`은 첫 대화 후부터 나루가 합류하기 전까지 별바라기 언덕에서만 적용된다.
- 게임은 `scenes[].journal`에 적힌 번역 키로 수첩의 현재 목표 문구를 표시한다. 현재 목표가 있고 맵과 조건이 맞을 때 적용하며 여러 항목이 겹치면 마지막 항목을 쓴다. 조건을 벗어나면 원래 목표로 돌아간다. 저장 데이터에는 사건의 `objective` 키를 유지한다.
- `events[].waitHere`가 참인 사건이 열려 있으면 해당 동료가 다른 맵에서는 따라오지 않는다. 지정한 맵에서는 사건 인물로만 표시하고, 사건이 끝나면 동행을 재개한다. 파티 정보와 전투 수치는 유지된다.

**검수 기준**

- [검사 경로](../resources/sources/chapter1/scenario.py)는 합류·경계·실내 검사를 따로 두고 본편을 네 가지 방식으로 끝까지 진행한다. `main`은 당근을 지나치고 두 전투에서 패배 후 재시도한다. `eat`과 `keep`은 당근 선택 후 바위를 조사한다. `skip_memory`는 당근을 보관하고 바위를 조사하지 않은 채 하산한 뒤 다시 능선에 오른다.
- 범위는 양 끝을 포함하는 `[최솟값, 최댓값]`이다. `openingTargets`는 첫 기술의 선택 가능 대상 수, `openingDamage`는 대상의 실제 HP 감소량, `openingCost`는 소모 MP, `openingKO`는 대상 처치 여부(0 또는 1)다. `rounds`, `survivors`, `partyHp`는 각각 승리 라운드, 아군 생존 인원, 생존자의 남은 HP 합계다.
- 첫 주문 뒤 `preferSkill`로 지정한 기술이 사용 가능하면 기본 공격보다 먼저 선택한다. `preferredCasts`는 이 기술의 사용 횟수, `heals`는 치유 시전 횟수다. 설치된 파티가 배운 기술로만 검사한다. 의도적 패배는 보고서에 별도로 남기고 승리 범위 검사에서 제외한다.
- `available`과 `unavailable`에는 완료 조건에 따라 열리거나 닫혀야 하는 사건 ID 목록을 넣는다. `journal`은 표시할 번역 키다. `captureJournal`을 함께 지정하면 수첩 화면을 저장한다. [실행 결과 확인](code.md#변경-후-검증)

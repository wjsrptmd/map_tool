# 리소스 규격과 제작 기준

[개발 원칙](principles.md) · [코드 동작과 검증](code.md) · [공통 전투 규칙](battle.md) · [게임별 기술](../resources/battles/skills.md) · [게임별 밸런스](../resources/battles/balance.md)

[이미지 제작](#이미지-제작) · [별빛 도트](#별빛-도트) · [제작 기록](#이미지-제작-기록) · [설정과 저장](#설정과-저장) · [필드](#필드와-오브젝트) · [사건](#챕터-사건) · [연출](#맵과-이벤트-화면-연출) · [대화](#표정과-대사-연출) · [전투](#파티와-전투) · [화면](#언어와-화면) · [캐릭터](#캐릭터-제작) · [1장](#1장-제작과-확인)

게임 데이터 경로는 `resources/` 기준이다. Git은 이 폴더를 기본적으로 제외하며, 전투 설계 문서 `battles/skills.md`와 `battles/balance.md`는 예외로 둔다. [참고 자료](../resources/references/)로 옮긴 제작 기록 JSON은 기존 변경 이력을 유지한다. 배포할 때 게임 데이터·번역·이미지·음원을 실행 파일과 함께 준비하고 개인 저장 기록은 제외한다.

[보관 원칙](principles.md#이미지-보관-대원칙)에 따라 제작 기록과 시안은 `resources/references/` 아래에 주제별로 모은다. 기록 안의 `resources/`로 시작하는 경로는 프로젝트 루트 기준이다. 대본과 제작 기록에서는 `resources/sources/chapter1/`의 1장 제작 원본을 직접 참조한다.

## 이미지 제작

캐릭터, 오브젝트, 타일, UI 등 게임에 필요한 이미지는 **Codex가 내장 이미지 생성 도구(`image_gen`)로 직접 생성하고 수정한다.** 로컬 이미지 생성 서버나 외부 생성 API는 사용하지 않는다.

기존 원화와 게임 화면을 참고해 픽셀 밀도·광원·팔레트를 맞춘다. 교체 전 원본은 `resources/backup/`에 보관하고, 적용할 때는 이미지 크기와 투명 배경, 발 위치와 시트 배열을 확인한다.

### 일러스트 화풍

타이틀과 대화 초상화, 소지품 전신화, 이야기 삽화는 [1번 안](../resources/references/soft_anime_01/style_01.png)을 기준으로 그린다. 가는 윤곽선과 부드러운 파스텔 명암을 쓰고, 빛이 닿는 머리카락과 옷자락에는 따뜻한 색을 남긴다. 필드와 전투의 동작 시트, 지형과 오브젝트에는 아래의 별빛 도트 기준을 쓴다.

### 별빛 도트

**《별의 마녀 루나》의 기본 화풍은 ‘01 별빛 루나 원안’을 따른 별빛 도트(Starlight Pixel Art)다.** 새 챕터에서도 캐릭터·몬스터·오브젝트·타일·실내 배경을 만들거나 고칠 때 이 기준을 적용한다. 포근한 동화풍 색감과 또렷한 사각 픽셀을 함께 유지한다.

**작업 전 참고 자료**

- [01 별빛 루나 원안](../resources/characters/00000001/sources/luna_starlight_01.png)에서 비율·색면·윤곽을, [게임용 동작 시트 미리보기](../resources/characters/00000001/previews/luna_128.png)에서 실제 크기와 앞뒤 모습을 확인한다. 원래 생성 지시는 [루나 제작 기록](../resources/characters/00000001/sources/luna_128.imagegen.json)의 `starlight_01`에 있다.
- 배경은 [루나의 128×128px 프레임](../resources/sampleImages/world2x/starlight-world/tone/luna.png)을 옆에 두고 [환경 팔레트](../resources/sampleImages/world2x/starlight-world/tone/palette.png)와 비교한다. 팔레트는 위부터 목재·길·나뭇잎·풀·물·푸른 지붕·돌·꽃 순이며 오른쪽으로 갈수록 밝다.
- 실내의 선명도는 [루나의 집 1층](../resources/objects/00000133/prop.png)을 기준으로 삼는다. 목재의 경우 팔레트에서 그늘은 `#4A2C41`, 중간색은 `#CA856D`, 빛을 받는 모서리는 `#FDDEBC`를 참고한다.

| 대상 | 그리는 기준 |
|---|---|
| 인물 | 큰 머리와 짧은 몸으로 약 2등신의 비율을 잡는다. 작은 화면에서도 눈과 실루엣이 또렷하게 보이도록 한다. 다른 인물과 몬스터는 고유한 체형·복장·색을 살린다. |
| 빛과 색 | 위에서 받는 따뜻한 크림빛과 연보라·남색 계열의 차가운 그림자를 쓴다. 캐릭터는 소재마다 밝은 면·기본색·그림자의 세 단계를 중심으로 나눈다. 루나의 머리끝에는 옅은 청록 반사광을, 별 장식에는 소량의 금빛을 둔다. 루나와 나루의 꼬리는 따뜻한 흰색과 옅은 회색 그림자를 쓴다. |
| 윤곽과 질감 | 밝은 가장자리는 면의 색으로 마무리하고, 그늘과 겹치는 곳만 해당 소재의 짙은 색으로 구분한다. 검은 테두리, 흐린 경계, 거친 노이즈와 과한 발광을 피한다. 흰색 포커스 테두리는 게임에서 표시하므로 원화에 그리지 않는다. |
| 지형과 건물 | 2:1 아이소메트릭 시점에서 타일 경사와 오브젝트의 바닥선을 맞춘다. 지면은 넓고 차분한 색면으로 묶고, 목재 이음새·돌 모서리·가구 아래의 그림자는 선명하게 남긴다. 배경이 흐려지거나 인물만 유독 진하게 튀지 않도록 한다. |

**이미지 생성용 공통 문구** — 원안과 대상에 가까운 게임 이미지를 함께 참조하고, 아래 문구에 대상의 외형·시점·자세·크기·배경 처리 조건을 덧붙인다.

> 별빛 도트 스타일로 [대상]을 그린다. 루나 원안의 색면 표현과 게임 화면의 픽셀 밀도에 맞추고 [대상]의 고유한 실루엣을 유지한다. 따뜻한 파스텔 빛과 차가운 그림자를 또렷한 사각 픽셀로 나눈다. 그늘과 겹침에만 가는 색 윤곽을 쓰고 밝은 점은 드물게 둔다. 검은 외곽선, 흐림, 디더링, 매끈한 그라데이션과 번지는 광채는 피한다.

**적용 후 확인** — 야외와 실내 모두 `cameraZoom=1`에서 루나와 새 리소스를 한 화면에 놓고 비교한다. 색 대비·픽셀 크기·그림자 방향이 어울리는지, 발과 바닥이 맞닿는지, 포커스가 실제 대상과 일치하는지 확인한다. 프레임과 타일 크기는 [캐릭터 제작](#캐릭터-제작)과 [필드와 오브젝트](#필드와-오브젝트)를 따른다.

## 이미지 제작 기록

그림을 새로 만들 때는 [일러스트 화풍](#일러스트-화풍)과 [별빛 도트](#별빛-도트), [캐릭터 기준](#캐릭터-제작)과 [게임에서 적용하는 색](#그림별-색상-설정)을 먼저 확인한다. 예전 생성 기록에는 이전 머리 모양과 파란 리본이 남아 있다. 현재 루나는 은백색 단발에 금색 네 갈래 별핀과 와인색 리본을 달고 진홍색 망토를 입는다.

| 작업 | 관련 제작 기록 |
|---|---|
| 공용 아이템 상자 | [시안 5종](../resources/references/field/common_chests/comparison.png) · [원본과 생성 기록](../resources/references/field/common_chests/common_chests.imagegen.json) · [방 배경과 포션 아이콘](../resources/references/field/common_chests/white_fox/village_chests.imagegen.json) · [배치와 보상](#아이템-상자) |
| 꿀단지 잡화점과 마을 빵집 | [이전한 상점과 흰여우 주인](../resources/references/soft_anime_01/honey_shop/fox/market.imagegen.json) · [가구와 팻말](../resources/references/soft_anime_01/honey_shop/fixtures/fixtures.imagegen.json) · [꿀 아이콘](../resources/references/soft_anime_01/honey_shop/stock/honey.imagegen.json) · [실내와 팻말](#잡화점) |
| 월드맵 배경 | [생성 기록](../resources/references/field_ui/chapter1_world_map/world_map.imagegen.json) · [흰여우 마을 표시 예시](../resources/references/field_ui/chapter1_world_visits/map_route_4_world.png) |
| 루나의 현재 모습 | [진홍색 적용](../resources/references/luna_crimson/luna_crimson.imagegen.json) · [루나와 나루의 필드 B안](../resources/references/soft_anime_01/field_look_b/installed.imagegen.json) · [전투 눈매 B](../resources/references/soft_anime_01/chapter1/creek_opening.png) · [대화 표정 B](../resources/references/luna_hairpins/ribbon_b.imagegen.json) · [별핀 위치](../resources/references/luna_hairpins/field_ribbon.imagegen.json) · [지팡이 동작](../resources/references/luna_hairpins/ribbon_staff.imagegen.json) |
| 1번 안 일러스트 | [원화 시안](../resources/references/soft_anime_01/preview.imagegen.json) · [타이틀과 대화 표정](../resources/references/soft_anime_01/applied/installed.imagegen.json) · [1장 삽화와 소지품 전신화](../resources/references/soft_anime_01/chapter1/installed.imagegen.json) |
| 이전 타이틀과 대화 | [타이틀 원화](../resources/references/title_pixel_2/title.imagegen.json) · [동작 레이어](../resources/references/title_pixel_2/animation.imagegen.json) · [초상화](../resources/references/portraits/dialogue_portraits.imagegen.json) · [표정 시트](../resources/references/portraits/dialogue_expressions.imagegen.json) |
| 1장 이전 장면 | [전체 삽화](../resources/references/chapter1_illustrations/chapter1_illustrations.imagegen.json) · [지붕 위 나루](../resources/references/scene_rooftop/rooftop.imagegen.json) · [식어 가는 차](../resources/references/scene_wish/wish.imagegen.json) · [찻상](../resources/references/scene_wish/tea-packed.imagegen.json) · [지도와 낚싯줄](../resources/references/scene_pack/pack.imagegen.json) |
| 필드와 실내 | [돌다리](../resources/references/field/creek_bridge.imagegen.json) · [낚시꾼](../resources/references/field/fishing.imagegen.json) · [루나의 집](../resources/references/interior_stairs/interior_stairs.luna_loft.imagegen.json) · [계단참](../resources/references/interior_stairs/interior_stairs.luna_passage.imagegen.json) · [2층 아치](../resources/references/interior_stairs/interior_stairs.luna_arch.imagegen.json) · [마을 두 집](../resources/references/interior_stairs/interior_stairs.village_arch.imagegen.json) |

<details>
<summary>이전 시안과 제작 과정</summary>

| 주제 | 비교용 기록 |
|---|---|
| 화풍 | [루나 도트 견본](../resources/references/luna_pixel_samples/prompts.json) · [불씨 장면](../resources/references/scene_spark/spark.imagegen.json) · [화풍 비교](../resources/references/scene_spark/styles.imagegen.json) · [도트 크기 비교](../resources/references/scene_spark/pixels.imagegen.json) |
| 외형 후보 | [머리 모양](../resources/references/luna_01_hair/prompts.json) · [땋은 머리](../resources/references/luna_side_braid/prompts.json) · [지팡이](../resources/references/luna_staff/prompts.json) · [완드](../resources/references/luna_wands/prompts.json) · [머리핀](../resources/references/luna_hairpins/prompts.json) |
| 루나 세부 변경 | [생머리](../resources/references/luna_hairpins/straight_hair.imagegen.json) · [풀어 내린 머리](../resources/references/luna_hairpins/untied_hair.imagegen.json) · [C컬](../resources/references/luna_hairpins/c_curl.imagegen.json) · [기본 표정 후보](../resources/references/luna_hairpins/calm_options.imagegen.json) · [게임 시트](../resources/references/luna_hairpins/game.imagegen.json) · [걷기](../resources/references/luna_hairpins/walk.imagegen.json) · [이전 삽화](../resources/references/luna_hairpins/chapter1.imagegen.json) |
| 실내 계단 | [초기 배치](../resources/references/interior_stairs/interior_stairs.imagegen.json) · [배치 비교](../resources/references/interior_stairs/interior_stairs.studies.imagegen.json) · [A안](../resources/references/interior_stairs/interior_stairs.a.imagegen.json) · [경사](../resources/references/interior_stairs/interior_stairs.field_slope.imagegen.json) · [개방형](../resources/references/interior_stairs/interior_stairs.open.imagegen.json) · [끝단](../resources/references/interior_stairs/interior_stairs.open_end.imagegen.json) · [개방형 계단참](../resources/references/interior_stairs/interior_stairs.open_landing.imagegen.json) · [왼쪽 벽](../resources/references/interior_stairs/interior_stairs.left_corner.imagegen.json) · [왼쪽 계단참](../resources/references/interior_stairs/interior_stairs.left_landing.imagegen.json) · [뒤쪽 모서리](../resources/references/interior_stairs/interior_stairs.rear_corner.imagegen.json) · [보 제거](../resources/references/interior_stairs/interior_stairs.rear_no_beam.imagegen.json) |

설치 좌표와 클릭 윤곽은 [1장 제작 기준](#1장-제작과-확인)을 따른다.

</details>

## 설정과 저장

| 파일 | 핵심 항목 |
|---|---|
| `config/game_config.json` | `startMap`의 챕터와 월드 좌표, `character.id`와 속도, `cameraZoom`(기본 1, 환경설정과 실내외 휠 조작에서 선택한 `cameraZoomPresets` 값 저장), `occlusion.alpha`·`fadeSpeed`, `battleRadius`, `debugMode` |
| `config/start_member.json` | `members`가 시작 편성과 표시 순서다. 첫 ID는 `character.id`와 같아야 한다. |
| `config/combat.json` | 진영 기본값, 캐릭터별 전투 설정, 기술 정의 |
| `config/save_config.json` | 양의 정수 `gameId`와 `slots`. 저장을 사용하려면 두 값 모두 필요하다. 누락된 설정으로 공용 슬롯을 생성하지 않는다. 게임마다 ID를 구분하고 같은 게임의 업데이트에서는 유지한다. |
| `config/user_settings.json` | 버전 1. 언어 `language`, 배경 밝기 `shade`, 전체화면 여부 `fullscreen`, 필드 동료 표시 `showFollowers`, 그림자 효과 `shadowsEnabled`를 저장한다. 마스터 볼륨은 `masterEnabled`와 `masterVolume`, 배경음악은 `musicEnabled`와 `musicVolume`, 효과음은 `effectsEnabled`와 `effectsVolume`, 환경음은 `ambienceEnabled`와 `ambienceVolume`에 저장한다. 동료 표시와 그림자, 소리는 기본으로 켜져 있고 각 음량은 0~100의 정수로 기본값은 100이다. 환경음 설정이 없는 이전 파일은 효과음의 켬·끔과 음량을 환경음 초깃값으로 사용한다. |

`saves/`는 프로젝트 루트에서 `resources/`와 나란히 둔다. 1장은 `gameId=102`, 슬롯 3개다. 첫 슬롯은 `saves/102/slot-01.json`, 백업은 같은 이름 뒤에 `.bak`을 붙인다. [저장과 복원](code.md#사건과-저장)

### 실행 프로필

실행 파일에 `--profile 이름`을 주면 `config/profiles/이름/`의 `game_config.json`, `start_member.json`, `save_config.json` 세 파일을 함께 사용한다. 프로필 이름은 영문자, 숫자, 밑줄, 붙임표를 허용한다. 시작 위치·파티와 저장 ID는 한 묶음으로 관리한다. 카메라 배율은 프로필의 게임 설정에 기록한다. 언어, 키 설정, 일반 환경설정은 공유한다.

프로필이 별도 `traits.json`을 제공하면 해당 장의 사건 조건으로 특성을 판정한다. `characters/profiles/이름/character_info.json`은 전체 캐릭터 색인이며 정의 경로의 기준은 `characters/`다. 필드 메뉴의 페이지는 `ui/profiles/이름/`에서 같은 상대 경로를 먼저 찾는다. 선택 파일이 없으면 기본 파일을 사용한다. [물안개 나루의 독립 실행 설정](../resources/config/profiles/mist-ferry/)

### 저장 파일 형식

이야기가 있는 게임은 버전 2, 없는 게임은 버전 1을 쓴다. 슬롯의 `gameId`는 현재 게임과 같아야 한다.

| 위치 | 값과 호환 조건 |
|---|---|
| `visitedWorldMaps[]` | 버전 1·2의 선택 항목이다. 시작 위치와 실제 도착한 맵을 `[장 번호, 맵 X, 맵 Y]`로 한 번씩 저장한다. 현재 슬롯의 기록을 불러오고 현재 맵과 `visitedPaths`의 양 끝을 포함한다. 기록이 없는 예전 저장에서도 이 범위만 복원한다. [월드맵](#월드맵) |
| `visitedPaths[]` | 버전 1·2 모두 선택 사항이다. 현재 장에서 실제로 건넌 두 맵을 `[{"x":3,"y":4},{"x":2,"y":1}]`처럼 한 쌍으로 기록한다. 좌표는 `player.worldMap`과 같은 맵 좌표다. 생략한 저장은 현재 위치만 표시한다. 불러올 때는 해당 슬롯의 기록으로 교체한다. |
| `visitedTiles[]` | 발자취를 쓰는 장의 선택 필드. 한 항목은 `[맵 X, 맵 Y, 칸 X, 칸 Y]`이며 같은 칸은 한 번만 저장한다. 기록이 없으면 불러온 위치부터 새로 기록한다. [지역 지도](#물안개-나루-지역-지도) |
| `story.history[]`, `story.objective` | 버전 2에서 사건 `id`와 `option`을 발생 순서대로 기록한다. 일반 사건은 −1, 선택지는 0부터 시작한다. 목표는 번역 키로 저장한다. |
| `story.allocations` | 버전 2의 능력치 배분 기록이다. `[멤버 ID, 능력치 ID]` 쌍의 배열로 쓴다. 버전 1은 최상위 `allocations`를 쓴다. 생략하면 빈 배열이다. |
| `party[]` | 멤버의 `id`, 현재 `hp`와 `mp`를 기록한다. `equippedSkills`는 장착 순서다. 빈 배열은 모두 해제한 상태이고 키가 없으면 복원한 파티의 기본 편성을 유지한다. |
| `party[].traitOrder` | 동료별로 정한 특성 표시 순서를 ID 배열로 저장한다. 키가 없는 이전 기록은 기본 순서를 사용한다. 현재 보이는 보유 특성만 정렬하며 중복 ID와 사라진 특성은 건너뛴다. 목록에 없는 새 특성은 뒤에 붙인다. |
| `party[].growthOrder` | 동료별 성장 탭의 표시 순서를 `skill:<ID>`와 `trait:<ID>`가 섞인 문자열 배열로 저장한다. `traitOrder`와 별도로 관리한다. 이전 기록은 기본 순서를 사용한다. 중복되거나 사라진 항목은 건너뛰고 새 항목은 뒤에 붙인다. |
| `party[].skillOrder` | 기술 탭에서 동료별로 정한 순서대로 미장착 기술을 포함한 기술 ID를 저장한다. 이전 기록은 장착 기술을 슬롯 순서로 먼저 표시한다. 목록에 없는 새 기술은 뒤에 붙이고 중복되거나 사라진 항목은 건너뛴다. 전투 편성은 `equippedSkills`에서 별도로 읽는다. |
| `inventory.counts` | 장착분을 포함한 공용 보유 수량이다. 0개인 항목은 생략한다. `inventory`가 없는 구버전 저장에서는 복원된 파티에 [시작 물품](#소지품과-장비)을 지급한다. |
| `inventory.loadouts` | 캐릭터 ID별로 부위와 장비 ID를 연결한다. 빈 객체도 시작 물품을 받은 기록이다. 물품에 `previousSlot`이 있으면 해당 이전 부위에 저장한 장비를 현재 `slot`으로 옮긴다. 다른 부위의 불일치와 한 부위에 둘 이상 장착되는 기록은 거부한다. 장비로 오른 능력치는 별도 저장하지 않는다. |
| `inventory.gold` | 공용 골드 잔액이다. 0~2,147,483,647 범위의 정수만 허용한다. 저장본에 이 항목이 없으면 0으로 복원한다. |
| `party[].growth` | `level`은 레벨, `exp`는 현재 레벨에서 쌓은 경험치, `sp`는 잔액, `earnedStatPoints`는 레벨업으로 지급한 누적 능력치 점수다. |
| `growth.skills`, `growth.traits` | 기술·특성 ID별로 투자한 단계 수를 기록한다. 각 값은 1~4이며 투자하지 않은 항목은 생략한다. |
| `growth.skillCosts` | 투자한 기술 ID마다 실제로 지불한 SP를 단계 순으로 담는다. 배열 길이는 해당 기술의 투자 단계 수와 같다. |

기존 저장에 없는 필드의 처리와 복원 순서는 [성장 기록 복원](code.md#성장-기록-복원)을 따른다. [편성 한도](#전투-기술-편성)나 [강화 상한](#성장-포인트와-강화-효과)을 보유 내역보다 낮추거나 강화한 항목을 삭제하면 불러오기에 실패할 수 있다. 변경 전에는 시험용 슬롯으로 호환성을 확인한다.

## 필드와 오브젝트

맵 설정은 `maps/map_info.json`의 `globalConfig`에서 읽는다. 챕터 파일은 `maps/world/chapter{n}/`에 둔다. **맵 파일명은 `y_x`, 사건 좌표는 `[x, y]` 순서**이며 좌표는 0부터 센다.

- `y_x.map`은 `kind-world`, `name`, `width`, `height` 헤더와 단독 `-` 줄 다음에 타일 ID를 하이픈으로 구분해 쓴다. `elevation/y_x.elevation`은 `kind-elevation` 헤더를 쓰고 원본 맵과 같은 크기로 0~255 정수를 채운다. 없으면 높이는 0이다.
- `elevation/y_x.slope`는 높이 파일과 같은 크기의 선택 레이어다. 헤더는 `kind-slope`로 쓴다. 0은 기존 단차, 1은 남북 경사, 2는 동서 경사를 뜻한다. 같은 축을 표시한 두 칸이 그 방향으로 이웃하고 높이가 한 단 차이 날 때만 경사로 잇는다. 일반 마름모 타일을 사용하고, 길 양쪽의 풀밭은 0으로 두면 단차가 남는다. [첫 오르막 예시](../resources/maps/world/chapter1/elevation/2_6.slope)
- `tiles/{id}/info.json`에는 `id`, `name`, 상대 경로 `image`, `canEnter`를 둔다. ID는 앞의 0까지 폴더명과 일치시킨다. 진입 가능 타일의 `movementEdges`는 `north/east/south/west` 중 중복 없이 지정하고 생략하면 모두 열린다. 진입 불가 타일에는 넣지 않는다. 경사면의 맞닿은 변은 양쪽을 연다.
- `tileSize`는 타일의 기준 폭인 128px이다. 일반 타일은 128×64px, 높은 경사 타일은 128×118px다. 창과 대화창의 크기를 계산할 때는 타일 높이인 64px를 한 단위로 쓴다. 절벽 띠는 정사각형 패널 8개를 가로로 붙인 768×96px다.
- `objects/{id}/info.json`에 `id`, `name`, `image`, `size`, 기준 픽셀 `anchor`, 칸 기준 `sortAnchor`, `collision`, `isOcclusion`을 둔다. 충돌은 폭만큼의 문자열을 높이만큼 쌓고 `0`은 통과, `1`은 차단으로 쓴다. `object_placements.json`에서 맵별 `instanceId`, `objectId`, 점유 영역 좌상단 `position`을 정한다.
- 오브젝트 본체·마당·분할 이미지와 전투 소품은 필드 타일과 같은 배율로 제작한다. 현재 배율은 1이며 `anchor`는 원본 이미지의 픽셀 좌표다.
- `renderParts`의 각 파트는 고유 `name`, `image`, 공통 `anchor`, 점유 범위 안의 `sortAnchor`와 `isOcclusion`을 갖는다. 원본 캔버스와 배치 발을 공유하며 충돌은 본체에만 둔다. 지붕과 벽을 합치면 원본과 같아야 한다. `groundImage`는 충돌·가림에서 제외한다.
- [고목](../resources/objects/00000006/info.json)은 원본 이미지 한 장을 `trunk` 파트로 사용한다. 본체 `sortAnchor`는 그림을 놓는 위치이고 파트 `sortAnchor`는 앞뒤를 가르는 줄기 위치다. 뿌리 끝에 가까운 옆길의 인물이 가려지지 않게 파트 기준을 `[1.75, 4.25]`로 둔다.
- 다리 상판처럼 발밑에 놓이는 그림은 `ground: true`로 설정한다. 필드와 필드 접촉전에서 이동 중인 인물과 칸 표시보다 먼저 그린다. 기본값은 `false`이며 각 `renderParts` 파트에서 본체의 값을 덮어쓸 수 있다. 다리에 난간이 있으면 상판만 바닥으로 지정한다. 통행과 충돌 설정은 그대로 유지된다.
- 시작 화면과 필드의 **환경 설정 → 그림자 효과**에서 오브젝트 그림자, 캐릭터 발밑 그림자, 접촉 그림자, 주변광 차폐(AO)를 함께 켜거나 끈다. 전투에도 같은 설정을 적용한다.
- `shadowsEnabled`가 없는 이전 설정에서 `castShadows`, `blobShadows`, `contactShadows`, `ambientOcclusion` 중 하나라도 `false`이면 전체를 끈다. 다음에 환경 설정을 저장할 때는 그림자 항목으로 `shadowsEnabled`만 기록한다.
- 야외에서 본체의 `isOcclusion`이 `true`인 나무·건물 등은 `image`의 불투명한 부분을 기준으로 그림자를 드리운다. 분할 건물도 본체 그림자 하나만 그린다. 접촉 그림자와 AO는 `isOcclusion`이 켜져 있거나 충돌 칸이 있는 물체의 하단 불투명 픽셀과 지형 단차를 사용한다. 실내 방 배경은 제외한다. 별도의 그림자 이미지가 필요하지 않다.

## 인물과 대화

- `characters/character_info.json`은 전역 프레임 설정과 `id/name/definition` 색인이다. 각 `character.json`에 기본 상태·방향, `anchor`, `collisionRadius`, 상태·방향별 `animations`를 둔다. 색인과 정의는 같은 이름 키를 쓴다.
- 챕터의 `character_placements.json`에 `playerStart`의 착지 칸·방향과 맵별 `actors`를 둔다. NPC는 `instanceId`, `characterId`, `position`, 방향, 상태, 충돌·활성 여부, 상호작용과 대화 세트를 지정한다.
- `move`는 양수 `speed`와 `route` 또는 `radius` 중 하나를 쓴다. 경로는 최초 위치 기준 (0, 0)에서 시작해 한 칸씩 잇고 반복 시 끝과 처음도 인접시킨다. 배회할 때는 각 인스턴스의 시작 칸에서 맨해튼 거리 `move.radius` 이내의 통행 가능한 칸만 고른다. 반경이 0이면 배회하지 않는다. 이동할 때는 `animations.walk`가 필요하다.
- `move`와 `aggro`는 캐릭터 정의에 둔다. `aggro.radius`는 현재 칸에서 플레이어까지 가로·세로 차이를 더한 값으로, 해당 거리까지 모든 방향에서 발견한다. 정면 시야를 쓰는 `aggro.sight`와 동시에 지정할 수 없다. 발견 후 `aggro.wait`초 동안 느낌표를 표시하고 `aggro.speed`로 추적한다. 추적 중에는 배회 반경을 벗어날 수 있다.
- 사건에 배치한 주민은 `character.json`의 `defaultDirection`으로 시작한다. `dialogueFacing`을 생략하거나 `player`로 두면 플레이어를 향한다. `fixed`는 자세와 방향을 유지하고, `temporary`는 대화 중에만 플레이어를 향한 뒤 기본 방향으로 돌아간다.
- 우물가 아이는 우물 앞에서 `up`과 `temporary`를, 강가 낚시꾼은 `right`와 `fixed`를 쓴다. 둘 다 `move`를 생략한다. 낚시꾼은 [낚시 대기 시트](../resources/sources/chapter1/characters/00000128/sprites/idle/fishing_motion.png)를 좌우 반전해 강 쪽을 본다.
- 낚시 동작은 24fps로 48프레임을 2초마다 반복한다. 찌가 위아래로 약 3px 움직이고 낚싯줄 끝이 따라간다. 찌가 잠기는 지점에서 두 겹의 잔물결이 퍼진다. 대화 중에도 낚시꾼과 낚싯대는 그대로 두고 동작을 이어 간다. [제작 코드](../resources/sources/chapter1/characters/00000128/sources/FishingMotion.cpp)는 [기본 자세](../resources/sources/chapter1/characters/00000128/sprites/idle/fishing.png)를 시트 안에서 오른쪽으로 6px, 위로 3px 옮겨 잔물결을 그릴 공간을 확보한다. 모든 프레임의 발 앵커는 `[97, 95]`다. [원화 제작 기록](../resources/references/field/fishing.imagegen.json)에 참조 이미지와 생성 지시가 있다.
- 일반 대화는 `dialogues/{dialogueFolder}/{dialogueSetId}/` 아래 `flow.json`과 다섯 자리 숫자 이름의 UTF-8 대사 파일을 쓴다. `start`와 `next`는 실제 노드를 가리켜야 한다. 각 대화는 `end`에 도달하고 다음 대화는 해당 노드의 `next` 또는 시작점에서 재개한다.

## 챕터 사건

챕터의 선택 파일 `story.json`은 버전 1이다. `events`를 실행 우선순위대로 둔다. 각 사건에 고유 `id`와 `map`을 넣고 `after`가 모두 충족되고 `until`이 하나도 충족되지 않으면 연다. 완료한 사건 ID가 플래그가 된다.

| `trigger` | 필요한 정보와 제약 |
|---|---|
| `interact` | 기본값. `at`과 `label`을 지정한다. `actor`는 인물 ID, `hit`은 투영점 기준 확대 전 픽셀 `[왼쪽, 위, 너비, 높이]`다. |
| `area` | `at`과 `label`을 지정한다. 기본적으로 한 칸 이내로 접근하면 시작한다. 인물이 없는 사건에 `enterArea: [[x1, y1], [x2, y2]]`를 지정하면 두 모서리와 `at`을 포함하는 맵 안의 직사각형에 들어설 때 시작한다. 이 경우 별표나 클릭 대상은 없다. 반복할 수 없다. |
| `auto` | 맵과 진행 조건을 충족하면 시작한다. 반복할 수 없다. |
| `boundary` | `explicitExits: true`에서 `repeat: true`, 가장자리 `at`, 맞은편 같은 행·열의 `to.map`과 `to.at`을 지정한다. `wholeEdge: true`는 두 기준점이 정한 변의 통행 가능한 모든 쌍을 연다. 인물·클릭 영역·전투·효과음은 제외한다. `lines`는 아래 `requiresFollower` 조건이 있을 때만 허용한다. |
| `door` | `repeat: true`, `at`, `label`, `hit`, `to`, `facing`이 필요하다. `facing`은 통과·도착 방향이다. `sound`는 선택 사항이며 인물·대사·전투는 제외한다. |

- 마을 집 10채의 현관에는 [04 나뭇잎 사이로](../resources/references/house_sounds/index.html)를 쓴다. 입장 시 `doorOpen`(`door_open.wav`)으로 잎새 소리가 잦아들고, 퇴장 시 `doorClose`(`door_close.wav`)로 바람 소리가 선명해진다. 두 음원은 각각 0.55초다. [효과음 모음](../resources/references/house_sounds/all_10.wav)에서 후보 10개의 입장음과 퇴장음을 차례로 들을 수 있다. 계단 이동과 층 전환은 무음이다. 계단 이벤트에는 `stairs.stepSound`와 `sound`를 지정하지 않는다. WAV 원본은 `resources/sources/chapter1/interiors/`, 게임에서 읽는 경로는 `resources/ui/sounds/`이다.
- `focus.object`에 해당 맵의 오브젝트 ID를 지정하면 마우스를 올렸을 때 불투명한 부분의 바깥에 흰색 테두리가 생긴다. 분할 건물은 `focus.part`로 대상 파트를 지정한다. 문이나 벽 장식처럼 그림에 포함된 부분은 `focus.path`에 원본 이미지 왼쪽 위 기준의 확대 전 좌표 `[x, y]`를 3개 이상 순서대로 넣는다. 이 윤곽은 클릭과 이동 판정에 영향을 주지 않는다.
- `door` 또는 [상점 사건](#잡화점)에서 `hitPolygon`을 쓰면 클릭 영역을 `hit` 사각형 안의 볼록다각형으로 좁힐 수 있다. 문턱이나 주인의 발 위치를 기준으로 확대 전 픽셀 `[x, y]`를 화면상 시계 방향으로 3개 이상 나열한다. 마지막에 시작점을 반복하지 않는다.
- `thresholdOffset`은 실내 현관 타일의 투영 중심에서 실제 표시 중심까지의 확대 전 픽셀 차이 `[x, y]`다. `resources/sources/chapter1/houses.py`의 `FRONT_STEPS`에 집별로 마지막 줄의 열, 바닥과 윗계단이 만나는 선의 중점, 클릭 윤곽을 둔다. 128×64 타일의 왼쪽 아래 변 중점 `[-32, 16]`을 문턱에 맞춘다. `hit`과 `hitPolygon`은 보정된 중심 기준으로 바닥 밖의 나무 계단만 감싼다.
- 왕복 이동은 양방향을 등록한다. `repeat`는 이동·재대화·전투 회상에 쓰며 이력, 보상, 합류, 목표 변경을 남기지 않는다.
- `trigger`가 `auto`인 사건에 `immediate`를 `true`로 지정하면, `after`에 지정한 선행 사건을 마치고 조건이 충족된 프레임에 바로 시작한다. `after`와 `lines`에 각각 한 항목 이상이 필요하다.
- `lines`는 `text`와 선택 `speaker` 번역 키, `when/unless` 조건, `effect`를 담는다. 조건은 사건 ID 또는 선택 플래그를 가리킨다. 효과는 생략하거나 `stars`, `healing`, `pickup`, `blackout`, `threads` 중 하나를 쓴다. `objective`는 목표 키, `item`은 단서 ID다. `disguise`는 해당 인물의 첫 대사 전까지 표시할 `maps/interiors/` 기준 시트와 `frames/fps`를 받는다.
- `scenes`는 `map`과 `when/unless` 조건에 따라 RGBA `tint`, 통행을 막지 않는 `actors`, 배치된 실내 배경 `backdrop`을 지정한다. 실내에서도 맵과 오브젝트 충돌은 유지한다.
- `itemOption`은 `options` 두 개 중 `item`을 받을 선택의 번호(0 또는 1)다. 다른 쪽은 소지품에 추가하지 않는다. 두 선택 모두 사건 완료와 선택 플래그가 저장된다.
- `growth.member`는 보상을 받을 파티원 ID다. `growth.skill`은 [전투 설정](../resources/config/combat.json)에 등록한 기술 ID다. 습득한 순서대로 한 번만 추가하고 장착 칸이 남으면 바로 장착한다. `growth.unless`에 지정한 사건을 이미 마쳤으면 해당 성장 보상을 건너뛴다. `growth.points`는 추가 능력치 포인트이며 `growth.unlockHeart`는 수치와 설명을 감춘 일곱 번째 능력치 배분을 연다. 반복 사건에는 지정할 수 없다.
- `trigger`가 `history`인 사건은 이전 저장 이력을 복원할 때만 처리한다. 과거에 지급한 기술과 능력치가 있다면 그때의 `growth` 조건을 유지한다.
- `story.json`의 `partyFollows`는 기본값이 `false`다. `true`이면 현재 파티에서 플레이어를 제외한 동료를 편성 순으로 필드에 표시한다. 각 동료에 네 방향의 `idle`과 `walk`가 필요하다. 해당 맵에서 같은 인물이 사건이나 장면에 별도로 등장할 때는 그 배치를 우선한다. 1장의 나루는 지도 할아버지 집에서 합류한 뒤 루나를 따라간다. 다음 날 집 앞에서는 대화를 기다리고 대화가 끝나면 다시 동행한다.
- `partyFollows`가 켜진 장의 `boundary` 사건에 `requiresFollower`로 동료 ID를 지정할 수 있다. 동료가 합류하기 전이나 `waitHere`로 다른 곳에 있을 때 출구로 이동하면 현재 맵에 머물며 해당 사건의 `lines`를 보여 준다. 대사만 표시하므로 목표와 진행 기록은 바뀌지 않는다. 동행 중에는 동료 표시 옵션과 관계없이 원래의 이동 조건을 따른다.
- `companions.members`는 시작 파티와 같은 형식이다. `join`으로 임시 합류하고 `invite`와 두 `options`로 동행을 묻는다. 선택은 `{id}.yes` 또는 `{id}.no`로 남긴다. `depart`는 약속한 임시 동료만 남기고 `rest`는 파티의 HP·MP를 채운다.
- `events[].battle`은 `battles`의 키다. 회상 여부는 사건의 `events[].replay`에 지정한다. `battles.<키>`에는 `arena`와 참가 순서에 맞춘 `allies`, `enemies`를 넣는다. `zoom`은 필드 배율에 곱하는 선택값이다. 범위는 0.5~3이며 기본값은 1이다. 1장의 물슬라임전과 산늑대전에서는 `zoom`을 생략해 필드 배율을 그대로 유지한다. 전투의 `victory`는 승리 대사, `retry`는 패배 후 안내다. `retry`를 생략하면 `story.retry`를 보여 준다. `victory`와 `retry`에 빈 배열을 지정하면 결과 확인 후 대화창 없이 필드로 돌아간다. 양 진영 인원은 각 시작 칸 수 이하여야 한다.
- `battles.<키>.fieldRadius`를 지정하면 마지막 `approach` 동작이 끝난 시점의 필드에서 전장을 만든다. 1 이상의 정수로 플레이어를 중심으로 한 반경을 지정한다. 플레이어와 동료, 적은 필드에서 실제로 멈춘 칸에서 전투를 시작한다. 참가자가 반경을 벗어나면 포함될 때까지 늘리고 맵 가장자리에서는 잘라 낸다. 전투 ID와 난수는 기존 `arena`를 기준으로 유지한다.
- `battles.<키>.enemyCombat`에는 해당 전투에서만 바꿀 적 능력치를 인물 ID별로 지정한다. `enemies`에 없는 ID는 허용하지 않는다. 같은 ID인 적은 모두 같은 설정을 적용한다. 수치 형식은 훈련장의 `combat`과 같다.
- 첫 행동을 자유롭게 두려면 `opening`을 생략한다. 첫 행동을 지정하는 `opening`에는 `actor`, `skill`, `hint`와 선택 대사 `cast/afterCast`를 둔다. 첫 행동자가 처음부터 쓸 수 있는 기술이어야 한다. `replacement`는 원래 기술과 대상 진영이 같고, 원래 기술의 최소 거리부터 최대 거리까지 모두 포함하며 비용이 늘지 않는 다른 기술이어야 한다. [편성 처리 순서](code.md#기술-편성) · [1장 첫 주문](../resources/sources/chapter1/scenario.py)

### 공통 이벤트 연출

게임은 `resources/maps/world/chapterN/story.json`의 사건별 `lines`를 위에서 아래로 재생한다. `text`가 있는 줄은 확인 입력을 기다린다. 같은 배열에 `action`을 넣으면 대화창을 잠시 걷고 자동으로 실행한다. 한 줄에 한 명령만 쓴다. 대사가 없는 사건도 만들 수 있다. 각 줄에 기존 `when`, `unless` 조건을 붙일 수 있다. 선택지는 조건을 통과한 마지막 대사에서 고르고 뒤에 남은 동작까지 끝낸 후 보상을 확정한다.

나루가 먼저 기척을 듣고 고개를 돌리는 장면의 예다.

```json
[
  {"action": "audio", "mix": "windOnly"},
  {"action": "face", "actor": "follower:00000121", "direction": "left"},
  {"action": "wait", "seconds": 0.64},
  {"speaker": "character.00000121.name", "text": "story.spark.20"}
]
```

| 명령 | 설정과 동작 |
|---|---|
| `face` | `actor`가 `direction` 방향을 보거나 `target` 인물을 바라본다. 둘 중 하나만 지정한다. |
| `move` | `actor`가 `direction`으로 한 칸 걷거나 `to: [x, y]`까지 경로를 찾아간다. `seconds`는 한 칸에 걸리는 시간이다. `to: "origin"`은 독립 이동 중인 동료를 출발점으로 돌려보낸다. |
| `pose` | `actor`의 캐릭터 리소스에서 현재 방향의 `state` 애니메이션을 처음부터 `seconds` 동안 재생한 후 대기 자세로 돌아간다. `helper`에 인접한 인물의 인스턴스 ID를 지정하면 주인공의 일회성 동작을 끝까지 재생한 뒤 남은 시간 동안 그 인물이 놀라며 다가온다. 두 동작을 합친 길이를 `seconds`로 지정한다. 실제 칸은 유지하며 동작이 끝나면 표시 위치도 돌아온다. |
| `hop` | `actor`가 `seconds` 동안 제자리에서 뛰어오른다. `height`는 확대 전 픽셀 단위이며 0 초과 256 이하다. |
| `approach` | 전투 사건의 마지막 명령으로 쓴다. `routes`는 `enemies`와 순서와 수가 같다. 각 경로의 `from`과 `to`는 플레이어 기준 상대 타일이다. 각자 `delay`초 후 출발해 `travel`초 동안 다가오며, 마지막 도착까지 포함한 전체 시간은 `seconds`다. `height`는 한 걸음에 뛰어오르는 높이(픽셀)다. |
| `wait` | `seconds` 동안 기다린다. `illustration`에 챕터 기준 상대 경로를 지정하면 그림만 띄운다. |
| `camera` | 필드 카메라의 중심과 배율을 조절하거나 원래 시점으로 돌아간다. [설정 예시](#맵과-이벤트-화면-연출) |
| `screen` | `seconds` 동안 배경 화면에 `color` 색을 입힌다. 암전과 빛 번짐에 쓴다. |
| `light` | `actor`의 발 위치에서 `offset`만큼 떨어진 곳에 `color` 색의 빛이 생긴다. `target`과 `targetOffset`을 함께 지정하면 빛이 대상까지 이동한다. 도착점의 가로 보정은 정면 기준이며 뒤돌거나 좌우 반전할 때 부호가 바뀐다. `target`을 지정하고 `absorb`를 `true`로 설정하면 빛이 도착점으로 스며들며 사라진다. 기본값은 `false`로 도착점에서 빛이 퍼진다. 대상을 생략하면 빛이 한 곳을 감싸다 흩어진다. `height`는 확대 전 픽셀로 지정하는 곡선 또는 빛의 크기이며 범위는 0 초과 256 이하다. |
| `fracture` | `illustration` 원본의 픽셀 좌표로 충돌점 `at`과 `strokes`를 지정한다. 각 선의 `path`에는 두 점 이상을 넣고 `color`로 색을 정한다. `incoming`이 참인 선은 충돌을 향해 움직이는 빛이고 나머지는 퍼지는 균열이다. 끝나면 화면이 명령의 `color`로 덮인다. 뒤따르는 `screen`의 `from`에 같은 색을 지정하면 필드로 이어진다. |
| `sound` | `cue`에 `resources/ui/ui_config.json`의 `audio`에 등록한 음원 키를 쓴다. 바로 다음 줄로 넘어간다. |
| `audio` | `mix`에 [음악과 환경음 설정](#맵과-이벤트-음악)의 `cues` 키를 쓴다. `null`은 현재 대사의 음향 변경을 해제한다. |

- `actor`와 `target`은 `player`(조작 캐릭터), `event`(현재 사건의 배우), 또는 맵에 있는 인스턴스 ID다. 동료는 `follower:인물ID`, 다른 사건 인물은 `story:사건ID`를 쓴다. `direction`은 `up`, `down`, `left`, `right` 중 하나다. `seconds`는 0 초과 60 이하의 초 단위 값이다. `camera`는 0도 허용한다. 이때 시점을 즉시 바꾸고 같은 프레임에서 다음 명령을 실행한다.
- 이동은 경계와 출입문을 넘지 않는다. 막힌 길, 현장에 없는 인물, 없는 자세는 로그에 기록하고 다음 줄로 넘어간다. 동료가 따로 걸었으면 다른 인물이 이동하기 전이나 사건 종료 직전에 자동 복귀한다. 조작 캐릭터가 걸으면 동료가 뒤따른다.
- 전투의 `opening.cast`와 `opening.afterCast`에서는 `wait`, `sound`, `audio`, `screen`을 쓴다. 전투가 끝난 뒤 필드에서 재생하는 `victory`와 `retry`에는 인물 동작도 넣을 수 있다. 문과 경계 이동은 기존 전환 규칙을 따른다.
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
- `audio.selfTestVolume`은 `--demo-self-test`, `--battle-test`, `--battle-test-check`의 최종 출력 음량 비율이다. 범위는 0~100%이고 기본값과 현재 설정은 10%다. 0이면 해당 모드에서 모든 소리가 꺼진다. 일반 플레이와 저장된 환경 설정에는 영향을 주지 않는다.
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

특정 대사 대신 장 제목이나 종료 화면을 띄우려면 `visuals.json`의 `cards`에 대사의 번역 키를 등록한다. 예를 들어 `"cards": {"story.road.7": {"heading": "story.opening.chapter", "title": "story.opening.title", "footer": "story.ending.end", "preset": "nightSky", "fade": 0.64}}`는 1장 마지막 줄에 밤하늘과 장 제목을 띄운다. `heading`, `title`, `footer`는 위·가운데·아래의 번역 키다. `title`을 생략하면 해당 대사의 번역을 쓰고, 위와 아래는 생략할 수 있다. `ink`와 `accent`는 제목과 장식의 RGBA 색상이다. `fade`는 등장 시간으로 0~30초, 기본값 0.6초다. 확인 입력으로 다음 줄에 넘어간다.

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
        "calm": [42, 0, 480, 480],
        "happy": [522, 0, 480, 480]
      },
      "style": {
        "speed": 43,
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
| `speakers` · `lines` | 각각 이야기의 `speaker`와 `text` 키를 쓴다. 전투의 첫 시전과 승리·패배 대사에도 적용된다. 일반 NPC 대화는 화자별 설정까지 적용된다. |
| `image` · `frames` | 챕터 기준 상대 경로로 시트를 지정한다. 각 표정은 시트의 [왼쪽, 위, 너비, 높이] 픽셀 좌표나 개별 PNG 경로다. 표정 이름은 자유롭게 정한다. |
| `expression` | 화자의 `frames` 키다. `null`이면 UI의 기본 초상화로 돌아간다. |
| `bubble` | `bubbles`의 아이콘 키다. `null`이면 숨긴다. `pixels`는 가로·세로 각각 1~20칸인 직사각형이다. `#`은 `ink` 색, `.`은 빈칸이다. |
| `speed` · `pause` | 초당 0~300글자, 문장부호에서 추가로 쉴 시간 0~2초다. 기본값은 0과 0.12초다. 속도 0은 즉시 전체를 표시한다. |
| `emphasis` · `accent` | 언어 코드별로 강조할 구절을 배열에 넣는다. 번역문에 일치하는 모든 곳에 적용한다. 색상은 빨강·초록·파랑 순으로 각각 0~255다. |
| `voice` · `volume` · `interval` | 챕터 기준 상대 경로의 짧은 말하기 효과음, UI 전체 음량에 대한 비율 0~100, 최소 재생 간격 0.03~2초다. 기본 음량은 30, 간격은 0.105초다. `voice: null`로 해당 줄을 무음 처리한다. |

1장에서는 표정이나 동작, 삽화만으로 알 수 있는 정보는 해설로 반복하지 않는다. 화면에 보이지 않는 사건이나 시간의 흐름은 한두 문장으로 짧게 전한다. 사물 조사는 한 번에 읽히는 짧은 반응이나 글귀로 남긴다. 선택지, 획득 알림, 장 종료 화면은 그대로 유지한다.

대화창을 줄일 때는 [대본](../resources/sources/chapter1/dialogue.py)의 한국어와 영어를 함께 고친다. 삭제한 줄에 걸린 동작은 [연출](../resources/sources/chapter1/staging.json)의 다음 대사나 `$end`에 연결한다. 표정과 강조, 삽화 범위, 장 종료 카드, 전투 시전 전후 구분, 테스트 캡처 번호도 함께 확인한다.

1장은 [제작용 dialogue.json](../resources/sources/chapter1/dialogue.json)과 [표정·효과음 폴더](../resources/sources/chapter1/dialogue)를 편집한다. 폴더 바로 아래의 PNG, WAV, OGG 파일을 설치한다. 제작 원음은 `raw/`에 보관한다. 기존 효과음을 다시 다듬을 때만 [가공 스크립트](../resources/sources/chapter1/dialogue/prepare.py)를 사용한다. [루나](../resources/sources/chapter1/dialogue/luna.png)와 [나루](../resources/sources/chapter1/dialogue/naru.png)의 투명 시트는 각각 1536×1024px이다. 윗줄은 기본·기쁨·놀람, 아랫줄은 쑥스러움·슬픔·화남 순서다. 윗줄과 아랫줄의 시작 y는 0과 512다. 루나는 x가 27, 525, 1020이고 한 표정이 477×477px이다. 나루는 x가 42, 522, 1002이고 한 표정이 480×480px이다. 표정을 생략한 대사에는 UI에 등록한 기본 원화를 표시한다.

나루가 루나의 상태를 걱정하는 대사에는 `worried`를 명시한다. [걱정하는 나루](../resources/sources/chapter1/dialogue/naru_worried.png)는 [기본 초상화](../resources/sources/chapter1/portraits/naru.png)의 눈썹과 눈매, 입 모양을 바꾼 [원화](../resources/sources/chapter1/dialogue/raw/naru_worried.png)를 480×480px로 줄인 개별 프레임이다. 치유 삽화가 끝나면 눈물이 맺힌 `sad`를 쓰고, 금빛 실이 모두 사라진 것을 확인할 때는 `surprise`, 스승에게 돌을 보여 주자고 제안하고 루나에게 휴식을 권할 때는 `worried`를 쓴다. [게임 화면 비교](../resources/references/soft_anime_01/wake/naru_wake.png) · [대사별 표정](../resources/references/soft_anime_01/wake/expressions.png)

[루나](../resources/references/soft_anime_01/applied/dialogue_luna.png)는 루비색 눈을 자연스럽게 뜨고 상대를 또렷이 바라본다. 눈썹에는 힘을 빼고 입은 짧게 다문다. 일상적인 질문과 농담에는 기본 표정을 유지한다. 기쁠 때는 눈을 감고 가볍게 웃고, 놀랄 때는 눈을 크게 뜨고 입을 살짝 벌린다. 쑥스러우면 옆을 보고 뺨을 옅게 붉힌다. 걱정할 때는 눈꼬리와 입꼬리가 처지고, 결의를 드러낼 때는 눈썹을 모으고 입을 꾹 다문다. [나루의 쑥스러운 표정](../resources/references/soft_anime_01/applied/emotion_shy.png) · [나루의 화난 표정](../resources/references/soft_anime_01/applied/emotion_anger.png)

프로젝트 루트에서 `python -B resources/sources/chapter1/install.py --story-only`를 실행하면 다음 설치에도 변경이 유지된다. 실행본만 직접 편집했다면 설치 전에 제작용 파일에도 같은 내용을 반영한다.

### 장면 일러스트

장면 전체를 그릴 때는 `story.json`의 각 대사에 `"illustration": "illustrations/01.png"`처럼 해당 챕터 폴더 기준의 상대 경로를 넣는다. 절대 경로와 상위 폴더 참조는 허용하지 않는다. 일반 대사와 전투의 `opening.cast`, `opening.afterCast`, `victory`, `retry`에서 같은 형식을 쓴다. 같은 그림이 이어지는 대사마다 경로를 넣고, 평소 화면으로 돌아갈 대사부터 생략한다. [표시와 누락 처리](code.md#필드-메뉴와-언어)

1장에서는 [illustrations.json](../resources/sources/chapter1/illustrations.json)에서 그림과 표시 구간을 함께 정한다. [대본의 번호](../story/chapter1_story.md#일러스트-목록)에 맞춰 [원본 폴더](../resources/sources/chapter1/illustrations/)에 한·영 공용 PNG를 넣는다. 그림은 1672×941을 기준으로 하며 중요한 손동작과 소품을 화면 위쪽 3분의 2에 배치했다. [초기 제작 기록](../resources/references/chapter1_illustrations/chapter1_illustrations.imagegen.json) · [별핀과 리본 적용 기록](../resources/references/luna_hairpins/field_ribbon.imagegen.json) · [이전 B안 제작 기록](../resources/references/luna_hairpins/ribbon_b.imagegen.json) · [이전 A안과 손끝 연출 제작 기록](../resources/references/luna_hairpins/c_curl.imagegen.json) · [이전 장면 제작 기록](../resources/references/luna_hairpins/chapter1.imagegen.json)

[1장 연출 화면](../resources/references/soft_anime_01/chapter1/illustration_01.png)에서 루나의 짧은 은백색 머리와 와인색 리본, 금색 네 갈래 별핀, 진홍색 망토의 크림색 테두리를 확인한다. 01에서는 검지 끝에 작은 불꽃을 피워 주전자를 데운다. 06에서는 같은 손끝을 찻잔 밑에 대지만 불씨가 생기지 않는다. 두 번째 불꽃 주문인 `story.spark.7`부터 `story.spark.11`까지 06을 띄운다. 나루가 멋쩍게 웃는 `story.spark.12`는 필드에서 보여 준다.

[04 별의 돌](../resources/sources/chapter1/illustrations/04.png)에서 루나와 나루는 나란히 쪼그려 앉아 각자 무릎에 두 손을 얹는다. 두 사람의 시선은 발끝보다 앞쪽, [대화창 바로 위에 놓인 돌](../resources/references/soft_anime_01/stone_pickup/stone_watch.png)에 모인다. 둘 다 손을 뻗지 않는다. [돌에서 풀린 금빛 실](../resources/sources/chapter1/illustrations/04_thread.png) 한 가닥이 스스로 뻗어 [루나의 왼손 끝](../resources/sources/chapter1/illustrations/04_touch.png)에 닿는다. 이때 04와 같은 구도로 돌아온다. [실이 닿는 손](../resources/references/soft_anime_01/stone_left_hand/visual_light.png)은 화면에서 두 손 중 오른쪽, 돌과 더 가까운 쪽이다. “저거…… 움직이지 않아?” 다음에는 해설 없이 “앗!”으로 이어진다. 나루와 쉴 때와 스승에게 당시 상황을 설명할 때도 이 순서를 따른다. [그림 제작 설정](../resources/references/soft_anime_01/stone_thread/installed.imagegen.json) · [구도 수정 기록](../resources/references/soft_anime_01/stone_pickup/installed.imagegen.json) · [왼손 접촉 장면 제작 기록](../resources/references/soft_anime_01/stone_left_hand/installed.imagegen.json)

`04_touch`의 “앗!”을 닫는 순간 `wake`가 시작된다. `immediate`와 0초 카메라 전환을 사용해 첫 필드 프레임부터 루나가 1.5배 시점에서 무릎을 꿇고 옆으로 쓰러진다. 루나가 바닥에 완전히 쓰러진 다음 `helper`로 지정한 나루가 살짝 뛰어오르며 머리 위에 느낌표가 뜬다. 나루는 루나 쪽으로 반걸음 다가가서 암전까지 그 자리에 머문다. [앞모습](../resources/characters/00000001/sprites/collapse/front.png)과 [뒷모습](../resources/characters/00000001/sprites/collapse/back.png)은 각각 8프레임이다. 루나의 `collapse`를 초당 10프레임으로 한 번 재생한다. 루나가 쓰러지는 0.8초와 나루가 놀라 다가오는 0.85초를 합쳐 총 1.65초다. 화면을 완전히 검게 2초간 유지한 뒤 치유 일러스트를 0.28초에 걸쳐 밝힌다. 그림만 0.9초 더 보여 준 다음 루나의 “……나루야?”로 대화를 재개한다. [제작 설정](../resources/references/soft_anime_01/stone_collapse/installed.imagegen.json)과 [시트 제작 스크립트](../resources/characters/00000001/sources/collapse/Pack.ps1)를 함께 보관한다.

[05 치유의 손길](../resources/sources/chapter1/illustrations/05.png)은 [1번 안](../resources/references/soft_anime_01/style_01.png)을 쓴다. 루나는 풀밭에 누워 양팔을 편안하게 굽히고 배 위에 두 손을 포갠다. 왼쪽에 무릎을 꿇은 나루는 상체를 세우고 팔꿈치를 몸 가까이 굽힌다. 두 손과 손가락을 가볍게 모아 루나의 상체 위에 띄운다. 두 손에서 흘러나온 초록빛이 루나의 상체를 감싼다. 두 사람의 손은 모두 대화창 위에 보인다. 원화에 진홍색 망토가 그려져 있으므로 추가로 색을 바꾸지 않는다. [게임 화면](../resources/references/chapter1_illustrations/healing/05_game.png)과 [생성 설정](../resources/references/chapter1_illustrations/healing/healing.imagegen.json)은 참고 자료로 보관한다. [00 지붕 위의 나루](../resources/references/soft_anime_01/chapter1/opening_peak.png)와 [09 낯선 손](../resources/sources/chapter1/illustrations/09.png)에도 같은 화풍을 쓴다. 03 소나무 숲과 09 낯선 손은 원화를 보관하고 현재 장면에는 연결하지 않는다.

| 항목 | 적용 방법 |
|---|---|
| `file` | 원본 폴더의 PNG 파일명이다. 같은 이름으로 교체하면 구간을 유지한다. |
| `from`, `through` | 시작과 끝 대사 키를 모두 포함한다. 끝을 생략하면 한 줄이다. 장면 안의 `wait`와 `screen`에도 그림이 유지된다. |
| `leadIn`, `hold` | 각각 첫 대사 전과 마지막 대사 후에 대화창을 숨기고 그림만 보여 주는 시간이다. 생략하면 바로 진행한다. 지정할 때는 0초 초과 60초 이하다. |
| `after`와 `hold` | 대사 없이 한 장만 보여 줄 때 쓴다. 지정한 대사를 넘긴 직후 `hold`초 동안 표시한다. |
| `fadeOut` | `true`로 설정하면 구간 직후의 `screen`에도 그림을 유지한다. 색과 전환 시간은 [staging.json](../resources/sources/chapter1/staging.json)에서 정한다. |

```json
[
  {"file": "06.png", "from": "story.spark.7", "through": "story.spark.11", "leadIn": 0.5},
  {"file": "10.png", "from": "story.letter.10", "through": "story.letter.15", "leadIn": 0.55}
]
```

11은 마지막 대사 뒤에도 1초간 찻잔을 보여 주고 그 그림 위에서 어두워진다.

- [스토리만 설치](#1장-제작과-확인)하면 원본 PNG와 구간 설정을 `resources/maps/world/chapter1/illustrations/`와 `story.json`에 반영한다. 실행 파일은 그대로 쓴다. 00과 01 사이의 오프닝 전환은 `opening.json`에서 설정한다.
- 설치 시 파일 누락, 잘못된 대사 키, 서로 겹치거나 다른 사건이나 전투 단계에 걸친 범위를 검사한다. 카메라와 캐릭터 동작은 그림 구간 전후로 옮긴다. 기존 `dialogue.py`의 단일 행 지정 방식인 `|illustration=NN`도 쓸 수 있다. 같은 대사를 두 곳에 설정하면 설치가 중단된다.

## 파티와 전투

[기술 문서](../resources/battles/skills.md)에는 본편에서 배우는 기술의 효과·사거리·소모 MP와 레벨별 성장안을, [밸런스 문서](../resources/battles/balance.md)에는 인물·장비·경험치·상성표와 전투별 검사 기준을 기록한다. 아래는 실행용 데이터의 형식과 연결 방법이다.

[공통 전투 규칙](battle.md) · [소지품과 장비](#소지품과-장비) · [기술 편성](#전투-기술-편성) · [성장](#성장-포인트와-강화-효과) · [훈련장](#전투-훈련장) · [확률](#능력치와-확률-설정) · [속성](#속성과-상성-설정) · [상태](#상태-이상과-저항) · [특성](#전투-특성-설정) · [기술 대상과 범위](#기술-대상과-범위) · [공격 연출](#공격-방식과-연출) · [효과음](#전투-효과음) · [턴과 위치](#전투-순서와-위치-보정)

- 파티 멤버는 문자열 ID 또는 `id`, `classId`, `stats`, `resources`, `learnedSkills`를 가진 객체다. 능력치 `str/agi/vit/end/int/ward/wil`은 힘·민첩·체력·강인·지력·항마·기력 순이다. 이전 이름의 키를 유지하며 `ward`를 생략하면 0이다. `heart`는 이야기 진행에 맞춰 공개한다. `resources.hp`와 `resources.mp`에 `current`와 `max`, MP에는 구형 규칙용 `regenPerTurn`도 지정한다. HP 최대치는 양수, MP 최대치와 회복량은 0 이상이다. 현재치는 0부터 최대치까지다.
- `config/combat.json`은 필수다. `defaults.ally`와 `defaults.enemy` 각각에 `maxHp`, `maxMp`, `attack`, `defense`, `magic`, `resistance`, `agi`, `move`, `basicAttack`을 지정한다. 기본 공격을 포함한 모든 기술을 `skills`에 정의한다. 인물별 기술 목록에서도 중복과 미등록 참조를 거부한다.
- 구형 1장 묶음을 갱신할 때는 생략했던 `agi`에 아군 5, 적군 3을 지정한다. 기본 공격 정의가 이전 실행 파일에만 있었다면 해당 기술의 효과·비용·사거리를 옮긴다. 저장 기록을 이어 쓰려면 기존 게임의 ID를 유지한다. 예전에 설정을 생략해 `saves/1/`에 저장했다면 해당 기록의 게임을 확인하고 그 게임에만 1을 지정한다.
- `combat.json` 버전 1에서 `characters.{id}`가 `defaults.ally/enemy`보다 우선한다. 민첩은 파티의 `stats.agi`를 먼저 쓴다. `basicAttack`에는 `strike` 또는 `spell` 기술 ID를 넣는다. [전투 기술 편성](#전투-기술-편성)은 캐릭터마다 독립이다.
- `skills.<ID>`에는 [공격 방식과 연출](#공격-방식과-연출)의 `mode`, `effect`, `cost`, `range`가 필요하다. `canAttackAfterMove`의 기본값은 `true`다. 이동한 턴에 제한할 기술만 `false`로 지정한다. `usesHeart`와 `scaling.heartPerPoint`의 관계는 [능력치와 확률 설정](#능력치와-확률-설정)을 따른다.
- `heal`은 최대 HP까지 회복하고 `cover`는 인접 아군을 엄호한다. `empower/expose`는 각각 다음 공격·받는 피해에 위력을 더한다. `haste/slow`는 대상의 행동 종료까지 이동력을 보정한다. 같은 보정은 마지막 값으로 교체한다.
- 고정 전장은 `battles/map_pool.json` 버전 1에 풀과 맵을 등록한다. `battles/maps/{id}/map.json` 버전 2에는 크기, 타일, 차단 칸, 이동 비용, 높이·경사, `playerSpawns/enemySpawns`를 둔다. 시작 칸은 통행 가능한 서로 다른 칸으로 잡고 `requireSpawnConnectivity`에 따라 연결성을 검사한다. [전투 동작](code.md#전투)
- 고정 전장에서는 `map_pool.json`의 `maps.<id>.props` 항목에 `"castShadow": true`를 지정한 소품만 방향성 그림자를 드리운다. 생략하면 꺼진다. 1장 설치 시 필드 원본의 `isOcclusion` 값을 반영한다. 접촉 그림자와 AO는 이 소품들과 이동 불가 칸의 소품에 적용한다. 전투도 필드와 같은 환경 설정을 따른다.

### 소지품과 장비

[config/inventory.json](../resources/config/inventory.json)의 `version`은 1이다. `items` 배열 순서가 공용 소지품 목록의 기준이다. `id`는 중복 없이 지정하며 이름과 설명은 [한국어](../resources/locales/ko/items.json)와 [영어](../resources/locales/en/items.json)의 `item.{id}.name`, `item.{id}.description`에 둔다.

| 항목 | 설정 |
|---|---|
| 소모품 | `slot`을 생략하고 `stat`에 `hp` 또는 `mp`를 지정한다. `amount`는 필드와 [전투](battle.md#전투-소모품)에서 공통으로 쓰는 회복량이다. |
| 전투 범위 | 최상위 `battleRange`가 모든 회복품의 가로·세로 최대 거리를 정한다. 기본값은 3이며 0이면 자기 자신에게만 쓸 수 있다. |
| 승리 보상 | 선택 항목 `victoryDrops`에 몬스터 ID별로 한 마리당 `gold`와 `items`를 지정한다. `gold`는 0~2,147,483,647 사이 정수이며 생략하면 0이다. `items`를 생략하면 골드만 준다. |
| 드롭 설정 | `victoryDrops.{몬스터 ID}.items.{아이템 ID}`에 `count`와 `chancePercent`를 함께 적는다. `count`는 1~9,999 사이 정수이며 `chancePercent`는 0~100 사이 숫자다. `37.5`는 37.5%다. 아이템 ID는 최상위 `items`에 등록해야 한다. 이전 형식인 `"00000124": { "water": 1 }`은 확률 100%, 골드 0으로 읽는다. 사건 중요품은 사건의 `item`으로만 지정한다. |
| 장비 | `slot`은 착용 부위다. 1장은 `weapon`, `armor`, `accessory`, `shoes`를 쓴다. `owner`를 지정하면 해당 캐릭터만 착용할 수 있다. `stat`은 `attack`, `defense`, `magic`, `resistance`, `move`, `evasion`, `critical`, `statusResistance` 중 하나이며 `amount`만큼 더한다. 마지막 세 값의 단위는 %p다. |
| 시작 골드 | 새 게임에서 주인공의 `starting.{캐릭터 ID}.gold`를 파티 공용 잔액으로 설정한다. 0~2,147,483,647 사이 정수이며 생략하면 0이다. 동료 합류와 저장 복원 시에는 지급하지 않는다. |
| 지급 | `starting.{캐릭터 ID}.equip`에는 부위별 장비 ID를 하나씩 넣고 `bag`에는 추가 물품별 수량을 적는다. 장착분은 보유 수량에 자동으로 포함된다. 지급할 물품이 없는 동료는 `equip`에 빈 배열, `bag`에 빈 객체를 둔다. 수량과 `amount`의 범위는 1~9999다. |
| 아이콘 | `icon`은 [필드 공용 시트](../resources/ui/ui_config.json) 또는 [소지품 시트](../resources/ui/inventory.json)의 영역 이름이다. 중요품은 사건의 `item` ID와 같은 영역을 사용한다. [원본](../resources/sources/chapter1/inventory_icons.json)의 각 그림을 24×24 칸 가운데 놓고 상하좌우에 외곽선을 한 픽셀 둘러 [시트](../resources/ui/icons/gear.png)에 순서대로 배치한다. |

시작 장비와 전투 수치는 [1장 장비 효과](../resources/battles/balance.md#시작-장비-효과), 저장 호환성은 [저장 파일 형식](#저장-파일-형식)을 따른다.

### 스승의 마법책

[집별 배치](../resources/sources/chapter1/houses.py)의 `STUDY_TABLE`에 [펼친 마법책과 빈 마력 측정기](../resources/objects/00000145/prop.png)를 함께 놓는다. [탁자 원화](../resources/sources/chapter1/study_table.png)에서 책에는 글줄만, 측정기에는 눈금만 보인다. `master_book`은 [마법책의 클릭 영역과 윤곽](../resources/sources/chapter1/scenario.py)만 강조한다. 책을 다시 읽어도 진행 상태와 소지품은 바뀌지 않는다. 측정기 안의 별은 [루나의 마력을 재는 장면](../resources/sources/chapter1/illustrations/10.png)에서 나타난다. [책 내용과 스승의 메모](../resources/sources/chapter1/dialogue.py)

반복 조사 사건의 `displacedTiles`에는 새 가구로 막힌 예전 바닥 좌표를 넣는다. 이 위치에서 저장한 기록은 `interactFrom`으로 옮기고, 별도 지정이 없으면 사건의 `at`로 복원한다.

### 아이템 상자

[houses.py](../resources/sources/chapter1/houses.py)의 `CHESTS`에서 방과 칸, 보상을 지정한다. [world.py](../resources/sources/chapter1/world.py)는 상자를 배치하고 [scenario.py](../resources/sources/chapter1/scenario.py)는 상자별 사건을 만든다. [개봉 전후](../resources/references/field/common_chests/opening/comparison.png), [네 집의 획득 알림](../resources/references/field/common_chests/pickup/notices.png), [효과음 교체 전 개봉 영상](../resources/references/field/common_chests/opening/white_fox.mp4)에서 확인한다.

| 장소 | 칸 | 사건 ID | 보상 |
|---|---|---|---|
| 루나의 집 2층 | `[1, 5]` | `chest_luna` | 50G |
| 마을 빵집 | `[1, 5]` | `chest_bakery` | 빵 `bread` 1개 |
| 나루의 집 | `[4, 3]` | `chest_naru` | 회복초 `herb` 1개 |
| 스승의 집 | `[1, 5]` | `chest_master` | 마력포션 `mana_potion` 2개 |

- [참나무 상자](../resources/sources/chapter1/objects/00000169/info.json)는 통행을 막는 한 칸짜리 오브젝트다. `image`와 `openImage`의 크기와 기준점은 같다. [1번 원안](../resources/references/field/common_chests/01_oak_128.png)을 기준으로 [상자 제작 스크립트](../resources/sources/chapter1/interiors/oak_chest.cjs)에서 방과 같은 2대 1 투영으로 몸통을 고정하고 뒤쪽 경첩을 중심으로 뚜껑을 회전한다. Node.js와 `@napi-rs/canvas`로 실행하면 160×160px 두 장과 [개봉 시트](../resources/sources/chapter1/objects/00000169/opening.png)를 만든다. 기준점은 `[92, 121]`이다.
- `opening`을 쓰면 `sheet`에 행 우선 순서로 배치한 시트를, `fps`에 초당 프레임 수를 1~120 사이 정수로 지정한다. 칸 크기는 `image`와 같고 빈칸 없이 두 장 이상 넣는다. 현재 6열 3행과 25fps로 0.72초 동안 재생한다. 생략하면 즉시 `openImage`로 바뀐다. [개봉 모션 비교](../resources/references/field/common_chests/opening/lid.gif)
- `story.json`의 `sound`가 가리키는 `audio.chestOpen`은 [ui_config.json](../resources/ui/ui_config.json)에 등록한다. 네 집 모두 [1번 참나무 경첩](../resources/references/field/common_chests/pickup/sounds/01_oak.wav)을 사용한다. [가공 스크립트](../resources/sources/chapter1/interiors/prepare_chest.py)가 만든 `interiors/chest_open.wav`를 1장 설치 시 [게임용 효과음](../resources/ui/sounds/chest_open.wav)으로 복사한다.
- [field_ui.json](../resources/ui/field_ui.json)의 `hud.pickupCenterY`는 상자 알림 중심의 세로 위치다. 위쪽이 0, 아래쪽이 1이고 기본값은 0.26이다. 가로 중앙에 맞추고 HUD 여백을 벗어나지 않게 한다. 불러오기 완료 알림은 화면 아래에 유지한다. [표시 위치 비교](../resources/references/field/common_chests/opening/hud.gif)
- `hud.pickupIconSize`는 아이콘 한 변의 크기다. 기본 48px이고 알림 높이까지만 그린다. 골드는 지갑의 `coins`, 아이템은 [소지품 정의](../resources/config/inventory.json)의 `icon`을 쓴다. [아이콘 추가 전후](../resources/references/field/common_chests/pickup/compare.gif)
- [개봉 효과음 시안 5종](../resources/references/field/common_chests/pickup/audition.mp4)은 비교용이다. [음원과 제작 기록](../resources/references/field/common_chests/pickup/pickup.json)과 [WAV·MP3 묶음](../resources/references/field/common_chests/pickup/chest_sounds_5.zip)을 함께 보관한다.
- `story.json`의 `chest.instance`는 해당 맵의 `object_placements.json`에 있는 배치 ID를 가리킨다. 상자마다 배치 ID와 사건 ID를 고유하게 정한다. 위치와 그림을 바꿀 때도 기존 저장을 위해 사건 ID는 유지한다. `at`과 `focus`는 배치에서 정한다.
- `chest`에는 `instance`와 함께 `gold` 또는 `item`과 `count`를 넣는다. 골드는 1~2,147,483,647, 아이템 수량은 1~9,999 사이 정수다. 아이템은 `config/inventory.json`에 등록한다. [마력포션](../resources/sources/chapter1/mana_potion.json)은 한 병에 MP를 10 회복한다.
- 상자는 `interact` 사건으로 등록하고 `label`과 `hit`을 지정한다. 문과 동시에 닿는 상자는 확인 키로 먼저 열 수 있도록 문보다 앞에 둔다. 일반 장식에는 조사 사건을 연결하지 않는다. [개봉 처리와 저장 검사](code.md#변경-후-검증)를 참고한다.

### 잡화점

[1장 원본](../resources/sources/chapter1/scenario.py)의 `honey_shop`은 빵집 광장 북서쪽의 [꿀단지 잡화점](../resources/references/soft_anime_01/honey_shop/fox/house_honey.png)이다. [마을 빵집](../resources/references/soft_anime_01/honey_shop/fox/house_bakery.png)은 남동쪽에 있다. [집별 자료](../resources/sources/chapter1/houses.py)의 이름을 팻말·문·지도·거래창에서 함께 사용한다. [두 건물의 외관](../resources/references/soft_anime_01/honey_shop/fox/market.png) · [챕터 지도](../resources/references/soft_anime_01/honey_shop/fox/map_route_1.png)

- 잡화점은 건물 165(4×3칸)와 실내 167(9×9칸), 빵집은 건물 166(2×2칸)과 실내 168(7×7칸)을 쓴다. 큰 집의 맵은 `[5, 4]`, 작은 집은 `[10, 4]`로 유지한다. `FRONT_STEPS`의 문턱은 각 계단의 위치와 크기를 따른다. 출입과 상점 사건 ID는 가게를 따른다.
- [흰여우 수인 주인](../resources/characters/00000139/character.json)은 기존 인물 ID를 유지한다. [원화](../resources/sources/chapter1/characters/00000139/idle.png)를 앞뒤 대기 그림으로 나누고 [주민 윤곽선 설정](../resources/sources/chapter1/actor_ink.json)을 적용한다. 필드와 거래창은 같은 인물 자료를 읽는다. [이전 모습과 비교](../resources/references/soft_anime_01/honey_shop/fox/keeper.png) · [건물과 주인 제작 기록](../resources/references/soft_anime_01/honey_shop/fox/market.imagegen.json)

- [챕터 사건](#챕터-사건)의 반복 상호작용에 `shop`을 지정한다. 가게 이름과 첫 인사는 `shop.title`과 `shop.greeting`에 적은 번역 키를 쓴다. 이동·전투·선택지는 함께 지정할 수 없다. 인물과 직접 거래하는 기존 팩은 `actor`를 사용한다.
- [꿀단지 잡화점](../resources/sources/chapter1/scenario.py)의 `honey_shop`은 계산대의 `hit`, `hitPolygon`, `focus`로 거래를 연다. `shop.merchant`가 거래창의 점주 초상화와 이름을 정한다. `honey_chat`은 `actor`를 눌러 말을 거는 별도 사건이다. 점주 머리 위의 이름표는 사용하지 않는다.
- `shop.stock`은 한 개 이상의 상품을 진열 순서대로 담는다. 각 행의 `item`은 [소지품](#소지품과-장비)에 등록한 고유 ID다. 같은 가게에서 ID를 중복할 수 없다. 플레이어 기준으로 `buy`는 한 개를 살 때 내는 골드, `sell`은 한 개를 팔 때 받는 골드다. 유료 상품의 두 가격은 1~2,147,483,647 사이의 정수이며 판매가는 구매가 이하다. 무료 상품은 두 값을 모두 0으로 지정한다. 소지금이 없어도 보유 한도까지 받을 수 있고 다시 팔 수 없다. 재입고를 기다릴 필요는 없다.
- 꿀(`honey`)은 [회복량과 아이콘](../resources/config/inventory.json)을 지정한 소모품이다. HP를 30 회복하며 이 가게에서는 15골드에 사고 7골드에 판다. [그림 원본](../resources/sources/chapter1/shop_fixtures/honey.png) · [아이콘 제작 기록](../resources/references/soft_anime_01/honey_shop/stock/honey.imagegen.json) · [판매 목록 처리](code.md#필드-메뉴와-언어)
- [집별 설정](../resources/sources/chapter1/houses.py)의 `SHOP_SIGNS`는 잡화점과 빵집의 그림 팻말을 각 문 사건의 `signHit`에 연결한다. `[왼쪽, 위, 너비, 높이]`는 문 앞 타일을 기준으로 한 월드 픽셀이다. 건물의 `renderParts`에 별도 `sign.png`를 겹쳐 그린다. 별도의 칸을 막지 않는다. `signHit`가 있으면 [팻말 위에 마우스를 올렸을 때](../resources/references/soft_anime_01/honey_shop/fox/hover.png)만 해당 사건의 `label`을 보여준다. `signHit`가 없을 때는 `signOffset`으로 항상 보이는 이름표의 중심까지 월드 픽셀 거리 `[x, y]`를 지정할 수 있다.
- `shop.customerAt`은 계산대 앞에서 거래할 손님 타일이다. 생략하면 주인 옆으로 다가간다. 계산대 너머의 점주와 대화할 때는 대화 사건의 `interactFrom`에 같은 손님 자리를 지정한다. `shop.displacedTiles`에는 배치 변경으로 막혔거나 출구에 닿지 못하는 과거 저장 칸만 기록한다. 해당 칸에서 불러올 때만 손님 자리로 옮긴다.
- [실내 배치](../resources/sources/chapter1/world.py)는 `HONEY_FIXTURES`의 계산대(162), 상품 진열대(163), 작은 빵 매대(164)를 충돌이 있는 오브젝트로 설치한다. [이미지 원본](../resources/sources/chapter1/shop_fixtures/)에서 다시 내보낼 때는 Node.js와 sharp로 [bake.cjs](../resources/sources/chapter1/shop_fixtures/bake.cjs)를 실행하고 [1장 설치](#1장-제작과-확인)를 따른다.
- [바닥과 계산대 제작 기록](../resources/references/soft_anime_01/honey_shop/refit/refit.imagegen.json) · 잡화점 실내(167)는 장식 매트를 걷어낸 나무 바닥을 쓴다. 계산대는 앞면과 옆면을 타일의 두 축에 맞춘다. 254×218 픽셀에 기준점은 `[127, 156]`이며 사건의 클릭 영역은 [현재 계산대](../resources/references/soft_anime_01/honey_shop/fox/focus_honey_shop.png)의 윤곽을 따른다.
- [입구 왼쪽 1번 시안](../resources/references/soft_anime_01/honey_shop/refit/posts_entrance.png)의 원목 팻말을 [잡화점과 빵집](../resources/references/soft_anime_01/honey_shop/fox/market.png)에 세웠다. 두 팻말은 51×65 픽셀이며 각각 꿀단지와 빵 그림을 쓴다. 판과 기둥을 누르면 같은 건물의 문으로 이동한다. [그림 원본과 제작 기록](../resources/references/soft_anime_01/honey_shop/stakes/posts.imagegen.json)
- 게임 화면 비교 · [바닥과 계산대](../resources/references/soft_anime_01/honey_shop/refit/interior.png) · [처음 가구를 놓았을 때](../resources/references/soft_anime_01/honey_shop/fixtures/interior.png) · [꿀단지 팻말](../resources/references/soft_anime_01/honey_shop/fox/sign_honey_in.png) · [빵집 팻말](../resources/references/soft_anime_01/honey_shop/fox/sign_bakery_in.png)
- [가방 설정](../resources/ui/inventory.json)의 `shop.window`는 창 크기, `shop.listWidth`는 왼쪽 열 너비, `shop.rows`는 페이지당 상품 수(1~8)다. 창은 캔버스 안에 들어오고 행 간격과 오른쪽 가격 영역을 확보해야 한다. [한국어](../resources/locales/ko/ui.json)와 [영어](../resources/locales/en/ui.json)의 `ui.shop.*`에 조작 안내와 거래 결과가 있다. [입력과 거래 처리](code.md#필드-메뉴와-언어)

[잔액 0G에서 루나 장비 구매](../resources/references/soft_anime_01/honey_shop/stock/shop_free.png) · [구매](../resources/references/soft_anime_01/honey_shop/fox/shop_buy.png) · [구매 확인](../resources/references/soft_anime_01/honey_shop/fox/shop_confirm.png) · [구매 결과](../resources/references/soft_anime_01/honey_shop/fox/shop_bought.png) · [판매](../resources/references/soft_anime_01/honey_shop/fox/shop_sell.png) · [판매 확인](../resources/references/soft_anime_01/honey_shop/fox/shop_sell_confirm.png) · [판매할 물건이 없을 때](../resources/references/soft_anime_01/honey_shop/fox/shop_sell_empty.png) · [골드 부족](../resources/references/soft_anime_01/honey_shop/fox/shop_empty_purse.png). 거래 예시에는 검사용 잔액을 사용했다. 루나로 새 게임을 시작하면 [시작 소지품 설정](../resources/config/inventory.json)에 따라 10골드를 가진다.

### 전투 기술 편성

[전투 설정](../resources/config/combat.json)의 최상위 `maxEquippedSkills`는 1~5 사이의 정수이며 기본값은 5다. 이 수치는 기술 레벨 상한과 별개다. [초기 파티](../resources/config/start_member.json)의 `members[]`, [동료](../resources/maps/world/chapter1/story.json)의 `companions.members[]`, 적의 `combat.json → characters.<ID>`, [훈련장](../resources/battles/tests/training.json)의 유닛에 같은 두 배열을 쓴다.

```json
{
  "learnedSkills": ["fireball", "lightning", "touch", "cover", "power_strike", "mist_dream"],
  "equippedSkills": ["lightning", "fireball", "cover", "touch", "power_strike"]
}
```

이 예시에서는 여섯 기술을 배웠고 전투에서는 번개가 첫 칸, 파이어볼이 둘째 칸이다. 여섯 번째 기술은 상태창에서 기존 기술과 교체할 수 있다. 이 예시는 편성 관련 필드만 보여 준다.

- `learnedSkills`에는 습득 순서대로 등록된 기술 ID를 쓴다. 기존 `skills`도 같은 의미로 읽는다. 두 키를 함께 쓰거나 같은 ID를 두 번 넣지 않는다.
- `equippedSkills`에는 배운 기술 중 전투에서 쓸 ID를 표시 순서대로 넣는다. 빈 배열은 모두 해제한 상태다. 생략하면 보유 목록의 앞에서부터 한도까지 장착한다. 기본 공격은 `basicAttack`으로 별도 지정한다.
- 훈련장 배치에서 보유 목록을 덮어쓰면 이전 장착 목록도 초기화한다. 장착 목록만 바꾸면 기존 보유 목록에서 고른다.
- 명시한 장착 목록이 한도를 넘으면 거부한다. 공통 한도를 줄이기 전에 파티·적·훈련장과 [저장 파일](#저장-파일-형식)을 확인한다. [필드 조작과 필수 기술 처리](code.md#기술-편성) · [훈련장 설정 갱신](code.md#전투-훈련장)
- `combat.json`의 `characters.<ID>.retiredSkills`에 이전에 부여했던 기술 ID를 배열로 지정한다. 불러올 때 해당 인물이 더 이상 배우지 않은 기술만 편성에서 제외한다. 루나의 이전 편성에서는 `lightning`을 제외한다. 다른 인물과 나머지 기술의 순서는 유지하며 다시 배운 경우에는 제외하지 않는다.

표시 문구는 [한국어](../resources/locales/ko/skill_loadout.json)와 [영어](../resources/locales/en/skill_loadout.json)에서 바꾼다. [상태창](../resources/ui/status.json)의 `skillsPerPage`는 한 화면에 보일 행 수만 정한다.

### 기술 레벨

[combat.json](../resources/config/combat.json)의 `skillLevels`에서 `initial`은 공통 시작 레벨, `max`는 상한이다. 기본값은 각각 1과 5다. `max`는 1~5의 정수이며 `initial`은 1 이상으로 상한을 넘지 않아야 한다.

`characters.<인물 ID>.skillLevels`에 기술 ID와 시작 레벨을 지정하면 해당 인물의 그 기술에만 적용된다. 예를 들어 루나의 기존 설정에 `"skillLevels": { "fireball": 3 }`을 추가하면 파이어볼은 `Lv.3/5`로 표시된다. [교체 시 강화 계승](battle.md#경험치와-강화-비용)은 투자한 단계를 기준으로 한다. 기술 ID는 `skills`에 정의되어 있어야 한다. 레벨만 지정해도 기술이 자동으로 지급되지는 않는다.

상태창과 전투 기술 목록은 같은 값을 읽는다. [상태창](../resources/ui/status.json)의 `tabs`에서 `growth` 탭 순서를 바꿀 수 있다. 각 언어의 `status_details.json`에서 `ui.status.growth.*`와 `ui.status.skillLevel` 문구를 바꾼다.

#### 경험치와 레벨업

[combat.json](../resources/config/combat.json)의 `growth.experience`가 지정한 [experience.json](../resources/config/experience.json)에서 몬스터와 레벨 차이, 필요 경험치를 편집한다.

| 항목 | 키 | 값 |
|---|---|---|
| `monsterExp` | 몬스터 캐릭터 ID | `level`은 몬스터 레벨, `exp`는 한 마리의 기본 경험치다. 미등록 ID와 기본 경험치가 0인 몬스터는 보상이 없다. |
| `levelGap` | `minGap` 이상 | `percent`로 지급 비율을 정하거나 `fixedExp`로 한 마리당 고정 지급량을 정한다. |
| `expToNextLevel` | 현재 캐릭터 레벨 | 다음 레벨로 올라가는 데 필요한 EXP. 1 이상의 정수로 1부터 상한 직전까지 빠짐없이 입력한다. |

예를 들어 `monsterExp`의 `"00000124": {"level":1,"exp":10}`은 1레벨 물슬라임의 기본 보상이 10 EXP라는 뜻이다. 이전 숫자 형식의 보상은 1레벨로 해석한다. `expToNextLevel`의 `"1": 100`, `"2": 200`이면 1레벨에서 3레벨에 이르기까지 총 300 EXP가 든다. 상한을 낮출 때는 뒤쪽 표를 남겨 둘 수 있다.

레벨별 필요 EXP는 표에 적힌 값을 그대로 읽으므로 각 구간을 개별적으로 조정할 수 있다. [현재 경험치 곡선과 전투별 지급량](../resources/battles/balance.md#경험치와-강화-비용)

레벨 차이는 **동료의 전투 시작 레벨 − 몬스터 레벨**이다. 차이 이하의 가장 큰 `minGap`을 적용하며, 해당 구간이 없으면 기본 경험치 전액을 준다. `minGap`은 중복되지 않는 양의 정수다. 한 구간에는 0~100 사이의 정수 `percent`와 0 이상의 정수 `fixedExp` 중 하나만 넣는다. `{"minGap":10,"fixedExp":1}`이면 10레벨 이상 높은 동료는 몬스터 한 마리당 1 EXP를 받는다. 보스 등 특정 몬스터에 `"ignoreLevelGap": true`를 추가하면 모든 구간에서 기본 보상을 지급한다.

동료 목록과 상세 상태창의 EXP 표시는 [status.json](../resources/ui/status.json)의 `gauges` 중 `exp` 항목에서 조정한다. 상태창의 최대 레벨 문구는 언어별 `status_details.json`에 있다. 승리 시에는 `battle.json`의 `battle.victory`와 `battle.result.*`를 사용한다.

#### 성장 포인트와 강화 효과

[combat.json](../resources/config/combat.json)의 최상위 `growth`에서 레벨 상한, 지급량과 강화 비용을 정한다. [실제 보상과 누적 비용](../resources/battles/balance.md#경험치와-강화-비용)은 게임별 밸런스 문서에서 확인한다.

| 키 | 형식과 허용 범위 | 용도 |
|---|---|---|
| `levelCap` | 정수 1~10,000 | 캐릭터 레벨 상한. `expToNextLevel`은 상한 직전까지 필요하다. |
| `experience` | 파일명 | [몬스터별 지급량과 레벨별 필요치](#경험치와-레벨업)를 읽는다. |
| `statPointsPerLevel` | 정수 0~10,000 | 레벨마다 지급할 능력치 점수. 생략한 이전 팩은 0이다. |
| `pointsPerLevel` | 정수 0~10,000 | 레벨마다 지급할 SP |
| `upgradeCosts` | 정수 1~10,000 네 개 | 현재 기술·특성 레벨 1~4에 대응하는 다음 단계의 SP 비용이다. |
| `maxTraitLevel` | 정수 1~5 | 특성 상한. 기술 상한은 `skillLevels.max`로 따로 정한다. |

- `growth`에는 `upgradeCosts`나 구형 `upgradeCost` 중 하나를 지정한다. `upgradeCost`는 1~10,000의 정수 하나로 모든 단계에 같은 가격을 적용한다.
- 기술의 `skills.<ID>.levels`와 [특성](../resources/config/traits.json)의 `definitions.<ID>.levels` 배열에는 2~5레벨 순으로 최대 네 항목을 둔다. 각 항목은 1레벨을 기준으로 설정한다. 이전 단계에 더하지 않는다. 배열이 없으면 강화를 제공하지 않는다.
- 기술은 `powerBonus`로 기본 위력에 더할 수치를 정한다. `battle_rules.json`에서 기본 위력을 지정한 치유 기술도 같은 보너스를 적용한다. `cost`, `range`, `radius`는 해당 단계의 MP 비용, 사거리, 범위로 대체한다. [현재 주문 설정](../resources/battles/skills.md#1장-기술과-현재-설정)과 [적용 전 성장안](../resources/battles/skills.md#파이어볼과-별똥별)을 구분한다.
- 공격 기술의 `damagePercent`는 방어력이나 마법 저항을 뺀 뒤 곱하는 비율이다. `strike`와 `spell`에 1~500을 지정할 수 있고 기본값은 100이다. 단계마다 `statusTag`로 상태를 연결하고 `descriptionKey`로 기술 설명을 바꿀 수 있다.
- `outerRings`를 지정하면 맨해튼 거리 1칸부터 `radius`까지 한 항목씩 둔다. 각 항목의 `damagePercent`는 중심과 같은 기준으로 적용한다. `statusChance`를 지정하면 해당 거리의 기본 상태 확률을 대체하고 대상별 저항을 반영한다.
- `impactScale`은 피격 연출의 크기 배율이다. 기본값은 1이고 0보다 크고 5 이하여야 한다. `impactPerTarget`을 켜면 범위 안의 각 대상에게 피격 연출을 재생한다.
- 특성은 `effect` 안에 바꿀 수치를 넣거나 `uses`로 발동 횟수를 정한다. `when`은 1레벨의 조건에 병합한다. 값이 `null`인 조건만 삭제한다. 예를 들어 집중 시전 5레벨의 `{"effect":{"damagePercent":20},"when":{"moved":null}}`은 이동 조건을 없애고 마법 종류와 마음 사용 여부는 그대로 유지한다. 회복 특성은 [단계별 실회복량](../resources/battles/balance.md#종족-특성과-마력재생)도 비교한다.
- 강화 단계와 지불액은 [저장 파일 형식](#저장-파일-형식)을 따른다. [저장 호환성 검증](code.md#성장-기록-복원)

### 전투 훈련장

[실행·조작과 설정 갱신](code.md#전투-훈련장) · [배치별 기대 결과](../resources/battles/balance.md#훈련장-비교-항목) · [훈련장 편성](../resources/battles/tests/training.json) · [전용 전장 목록](../resources/battles/tests/map_pool.json) · [자동 검사](../resources/battles/tests/checks.json)

훈련용 파일은 `resources/battles/tests/`에 둔다. 전장 목록은 기존 버전 1 규격을 사용한다. 지도와 소품 경로의 기준은 `resources/battles/`다. 새 맵은 전용 목록의 `maps`와 `pools.training.maps`에 등록한 뒤 배치의 `map`으로 지정한다. 본편의 `battles/map_pool.json`과 분리해 둔다. `fieldTiles: true`는 필드 타일과 절벽 재질을 쓰고, 소품의 `ground: true`는 평지의 다리 상판 등을 캐릭터와 선택 표시보다 먼저 그린다. 실제 이동은 전장 파일의 `blocked`, `elevations`, `slopes`가 결정한다.

**편성 변경 예시**　`training.json`의 `front` 배치에서 적 한 명의 방어력만 4로 올리려면 해당 배치의 `enemies`를 아래처럼 바꾼다. 다른 배치의 늑대는 그대로다. [피해와 반격 비교](../resources/battles/balance.md#비교-기준)

```json
"enemies": [
  {"unit": "wolf", "at": [6, 4], "passive": true, "hp": 8, "facing": "left", "combat": {"defense": 4}}
]
```

| `training.json` 버전 1 | 의미 |
|---|---|
| `default`, `seed`, `criticalPercent` | 첫 배치 ID, 양의 정수 시드, 기존 규칙의 치명타 고정 시 피해 비율(101~1000, 기본 150) |
| `hud` | UI 캔버스 기준으로 `title`, `prev`, `next`, `mode`, `reload`, `replay`, `detail`을 각각 [왼쪽, 위, 폭, 높이]로 지정한다. 글꼴과 테두리는 기존 전투 UI 설정을 따른다. |
| `units` | 이름별 공통 설정. `actor`에는 캐릭터 ID를 쓴다. 전투 수치의 기본값은 [전투 설정](../resources/config/combat.json)의 진영과 캐릭터 정의에서 가져온다. |
| `presets[]` | `id`, 번역 키 `label`, `map`, `allies`, `enemies`를 지정한다. 선택 항목인 `seed`로 해당 배치의 시드를 바꿀 수 있다. 배열 순서가 배치 전환 순서다. |
| `useRules`, `useElements`, `element` | `useRules`는 배치별로 [전투 규칙](#능력치와-확률-설정)을 적용할지 정한다. 기본값은 `true`다. `useElements`는 전체와 배치별로 정하며 전투 규칙이 필요하다. 유닛의 `element`는 이번 배치에서만 [기본 속성](#속성과-상성-설정)을 바꾼다. |
| 각 진영의 항목 | `unit`으로 공통 설정을 고른 뒤 이번 배치에서 바꿀 값만 쓴다. 객체는 속성별로 합치고 배열은 통째로 교체한다. `at`은 0부터 시작하는 [x, y]다. 생략하면 같은 순번의 진영 시작 칸을 사용한다. `facing`은 left, right, up, down 중 하나다. |
| `combat` | `maxHp`, `maxMp`, `attack`, `defense`, `magic`, `resistance`, `agi`, `move`, `basicAttack`을 지정한다. |
| `attributes` | `str`, `agi`, `vit`, `end`, `int`, `ward`, `wil`, `heart`로 능력치를 덮어쓴다. `investedAgility`는 현재 민첩 중 직접 배분한 점수다. 0부터 `agi`까지 지정하며 기본값은 0이다. [환산용 `base`](#능력치와-확률-설정)를 적용하는 유닛은 `attributes.agi`가 전투 민첩에 반영된다. 환산하지 않으면 `combat.agi`를 유지한다. |
| `classId`, `traits`, `flags` | 특성을 켜면 `classId`에 대응하는 직업 특성을 부여한다. `traits.personal`로 이번 배치의 개인 특성을 교체하며 빈 문자열은 슬롯을 비운다. `traits.additionalClasses`는 추가 직업 목록을 교체한다. `flags`는 완료한 사건·선택 플래그 ID의 배열이다. [특성 부여 방법](#부여-방법) |
| `statusModifiers`, `initialStatuses` | `statusModifiers.accuracy`와 `statusModifiers.resistance`는 캐릭터의 같은 키를 덮어쓴다. 초기 상태는 `"initialStatuses": {"poison": {}, "tailwind": {"turns": 2, "stacks": 2}}`처럼 지정한다. |
| `hp`, `mp`, `mpRegen`, `learnedSkills`, `equippedSkills` | 시작 HP와 MP는 생략 시 최대치다. `mpRegen`은 구형 규칙의 고정 회복량이며 기본값은 0이다. 버전 2는 [회복률](battle.md#자연-회복)만 사용한다. 전투에 쓸 기술은 [편성 규격](#전투-기술-편성)에 따라 선택한다. |
| `passive`, `infiniteHp`, `defending` | 정지 표적은 적 턴에 대기하며 조건이 맞으면 반격한다. 무한 HP는 피해 숫자를 표시하면서 HP를 유지한다. 방어는 해당 진영이 행동을 시작할 때 해제되므로 아군 선공 시 적의 방어 시험에 쓴다. |

번역은 `resources/locales/{언어}/training.json`과 같은 폴더의 `elements.json`, `status_effects.json`에서 관리한다. 설정별로 다시 읽을 수 있는 범위는 [훈련장 조작](code.md#전투-훈련장)을 따른다.

#### 훈련장 자동 검사

[checks.json](../resources/battles/tests/checks.json) 버전 1은 자동 검사에서만 읽는다. `actions[]`의 각 항목은 한 번의 행동을 지정한다. 유닛 번호는 아군부터 적 순으로 1부터 매긴다. 밸런스를 조정할 때 [배치별 기대 결과](../resources/battles/balance.md#훈련장-비교-항목)와 함께 검토한다.

| 필드 | 값과 순서 |
|---|---|
| `preset`, `actor`, `target` | 배치 ID, 행동할 유닛 번호, 중심 대상 번호 |
| `move`, `blocked`, `skill` | 선택 항목으로 이동할 좌표, 멈출 수 없는 좌표 목록, 기술 ID를 지정한다. |
| `mode` | `natural`, `hit`(기본), `miss`, `critical` 중 하나다. `natural`은 전투 규칙이 켜져 있을 때만 검사한다. |
| `targets`, `forecast` | 선택 가능한 유닛 번호 목록과 주 대상의 `[명중률, 명중 시 치명률, 일반 피해, 치명 피해, 처치 만분율, 반격 만분율]` |
| `elements`, `statusOdds` | 실제 대상 순으로 각각 `[유닛 번호, 상성 %, 일치 %, 예상 피해]`와 `[유닛 번호, 상태 성공률, 지속 턴]`을 나열한다. 명중·치명·상태 성공률은 98.5처럼 소수로도 지정할 수 있다. |
| `traits`, `spent`, `skipped` | 발동 가능한 `[유닛 번호, 특성 ID]` 목록, 대상의 특성 ID별 사용 횟수, 대상의 행동 생략 여부 |
| `removals` | 해제 예고의 `[유닛 번호, 상태 ID, 제거할 중첩, 남을 중첩]` 목록 |
| `statuses`, `stacks` | 행동 후 `[유닛 번호, 상태 ID, 남은 턴]`과 `[유닛 번호, 상태 ID, 남은 중첩]` 목록 |
| `stats` | `[유닛 번호, 능력치 키, 적용 후 수치]` 목록. 확률 계열은 일시적 보정분을 검사한다. |
| `hp`, `mp`, `active` | 행동 후 전체 참가자의 HP 배열, 행동한 유닛의 남은 MP, 다음에 조작할 유닛 번호 |

### 능력치와 확률 설정

[battle_rules.json](../resources/config/battle_rules.json) 버전 2는 [combat.json](../resources/config/combat.json)의 기술과 진영별 수치에 [게임별 판정 기준](../resources/battles/balance.md#능력치와-전투-판정)을 적용한다. `combat.json`의 `tactics`는 위치에 따른 피해율을 정한다. 본편은 다시 시작할 때 반영한다. 버전 1은 기존 환산과 명중·치명타·반격 규칙을 유지한다. 파일을 생략하거나 적용 범위를 끄면 구형 규칙을 쓴다.

| 설정 | 적용 방법 |
|---|---|
| `training`, `campaign`, `campaignRolls` | `training`은 훈련장, `campaign`은 본편의 적용 여부다. `campaignRolls`는 본편의 명중·치명타 추첨만 제어한다. 현재 순서대로 `true`, `true`, `true`다. |
| `scaling` | `attackPerStr`, `hpPerVit`, `magicPerInt`, `mpPerWil`은 1점당 각각 1, 10, 1, 10이다. 강인·항마 1점에 각각 방어·마법 방어가 1씩 오른다. 직접 배분한 민첩 `agilityPerMove`(10)점마다 이동력 +1, 최대 `moveCap`(+5)까지다. `heartPerPoint`는 별 마법에 적용하는 마음 계수(2)다. |
| `characters.<ID>.base` | 장비를 뺀 시작 시점의 `maxHp`, `maxMp`, `attack`, `defense`, `magic`, `resistance`다. 초기 능력치의 효과가 이미 포함된 값이다. `base`가 없으면 기존 전투 수치를 사용한다. |
| `characters.<ID>.attributes` | `base`에 대응하는 초기 능력치다. 현재 값에서 초기값을 뺀 차이만 환산해 `base`에 더한다. 파티원은 시작 데이터와 동일하게 설정한다. 회피·치명타·상태 저항에는 초기값을 포함한 현재 능력치를 쓴다. [훈련장 덮어쓰기](#전투-훈련장) |
| `characters.<ID>`의 추가 보정 | `accuracy`, `evasion`, `critical`, `criticalResistance`는 명중·회피·치명·치명 저항 보정치다. 각각 −100~100%p다. `physicalImmune`과 `magicImmune`은 해당 피해를 무효화한다. |
| `evasion`, `critical`, `statusResistance` | `base`는 시작 확률(%)이고 `perPointBp`는 1점당 만분율(50이면 0.5%p)이다. `statMax`로 능력치 효과를 제한한 다음 추가 보정을 합산해 `max`를 적용한다. 회피 상한은 40/60%, 치명·상태 저항은 50/70%다. 치명타는 명중한 경우에만 판정한다. `critical.damagePercent`와 `maxDamagePercent`는 기본·최대 치명 피해율(150/200%)이다. |
| `damage` | `minimum`은 면역을 제외한 피해 하한이다. `guardPercent`는 방어 중 받는 피해의 비율(1~100)이다. 50이면 절반을 받는다. |
| `skills.<ID>` | 물리는 기본적으로 명중·치명을 판정하고 마법은 확정 명중에 치명이 없다. `alwaysHit`, `canCrit`과 보정치 `accuracy`, `critical`로 조정한다. `power`는 기본 위력이다. 치유에는 최종 마력 × `healPerMagic`을 더한다. `touch`는 기본 6, 계수 1이다. `usesHeart`가 있는 기술에만 마음 보정을 더한다. `strike`는 강인, `spell`은 항마로 추가 상태에 저항한다. 상태 전용 기술의 `kind`는 `physical` 또는 `magic`이며 기본값은 `magic`이다. |

본편의 기초값이나 환산 계수를 바꾸기 전에 저장 파일을 백업한다. 새 최대치가 저장된 HP·MP보다 낮으면 불러올 수 없다. 이때는 이전 설정을 복원한 뒤 다시 불러온다. [환산 예시](../resources/battles/balance.md#기본-능력치와-배분) · [피해 계산](battle.md#명중부터-반격까지) · [훈련장 변경 결과](../resources/battles/balance.md#훈련장-비교-항목)

### 속성과 상성 설정

[속성 설정](../resources/config/elements.json) 버전 1을 [전투 규칙](../resources/config/battle_rules.json)과 함께 읽는다. 속성 설정 파일이 없으면 상성 보정을 생략한다.

| 키 | 적용 방법 |
|---|---|
| `campaign`, `training` | 본편과 훈련장 사용 여부를 따로 지정한다. 훈련장에서는 편성의 `useElements`도 켠다. |
| `disabledMaps` | 본편에서 모든 속성 보정을 생략할 전장 ID 목록이다. 첫 개울 전투 `ch1_creek`을 여기에 둔다. |
| `chart` | 행 키로 속성을 등록하고 각 행에 피격자 속성별 피해율을 쓴다. `chart.electric.water`가 150이면 전기 기술은 물 대상에게 1.5배 피해를 준다. 생략한 조합은 100%다. 범위는 정수 1~500이다. |
| `characters` | 전투 캐릭터 ID마다 등록된 속성 ID 하나를 지정한다. 적용 전장에서는 누락·복수 지정·미등록 속성을 허용하지 않는다. 이전 팩의 `traits.json`에 남아 있는 `characters.<ID>.element`도 읽으며 두 설정이 다르면 오류가 난다. |
| `skills` | 물리·마법 공격 ID마다 속성 하나를 지정한다. 예를 들어 `"lightning": "electric"`으로 연결한다. 생략한 공격과 반격은 무속성이다. 치유·엄호·상태 이상에는 상성을 적용하지 않는다. |
| `sameElement` | 공격자와 기술의 속성이 같을 때의 배율이다. 120이면 ×1.2, 100이면 보너스가 없다. 허용 범위는 정수 100~500이다. |
| `traitMin`, `traitMax` | 공격자와 피격자의 속성 특성 보정을 각각 100%에서 더해 하한과 상한을 적용한다. 기본은 50~150%다. |

새 속성은 `chart`에 행을 추가하고 기존 행에 새 방어 속성의 배율을 채운다. [한국어](../resources/locales/ko/elements.json)와 [영어](../resources/locales/en/elements.json)에 `element.<ID>.name`을, [상태창](../resources/ui/status.json)의 `symbols`에 같은 ID의 그림과 색을 지정한다. [게임별 상성표](../resources/battles/balance.md#속성-상성)와 [계산 순서](battle.md#전투-계산과-표시)는 전투 화면과 AI에 공통으로 적용된다.

[훈련장 편성](../resources/battles/tests/training.json)의 `test_mage`는 훈련용 고블린에 불 속성과 마력 12를 지정한 예다. `chart.electric.water` 변경 전후의 `element_area` 결과는 [훈련장 비교 항목](../resources/battles/balance.md#훈련장-비교-항목)에서 확인한다.

### 상태 이상과 저항

[상태 설정](../resources/config/status_effects.json)의 버전은 1이다. [전투 규칙](../resources/config/battle_rules.json)과 상태 설정에서 각각 `campaign` 또는 `training`을 켠다. 상태 설정이 꺼져 있으면 `status`·`buff`·`debuff` 전용 기술은 쓸 수 없고 피해 기술은 직접 피해만 처리한다. 기존 `skip`은 한 번의 행동을 막는다.

**설정 예시**　`definitions`에 상태를 만들고 [기술](../resources/config/combat.json)의 `statusTag`로 연결한다. 아래는 독안개가 적용하는 중독과 늑대의 저항을 발췌한 예다.

```json
{
  "definitions": { "poison": { "chance": 75, "turns": 3, "damagePerTurn": 3 } },
  "characters": { "00000123": { "resistance": { "poison": 20 } } }
}
```

| 설정 | 효과 |
|---|---|
| `chance`, `turns` | 기본 성공률 0~100과 대상의 행동 기회 1~99회다. 생략하면 100%, 1회다. |
| `skip`, `silence` | 각각 행동과 반격을 막거나 편성한 기술 사용만 막는다. 침묵 중에는 기본 공격·이동·대기가 가능하다. |
| `immobilize` | 이동력 증가 효과가 있어도 이동을 막는다. 공격·기술·반격은 가능하며 지속 시간이 끝나거나 상태가 해제되면 이동할 수 있다. |
| `damagePerTurn`, `movePenalty` | 매 턴 고정 HP 피해 0~10000과 이동력 감소량 0~100이다. 이동력은 0 아래로 내려가지 않는다. [능력치 보정](#버프와-디버프)을 포함해 한 가지 이상의 효과를 지정한다. |
| `characters.<ID>.accuracy`, `resistance` | 상태 ID별 성공 보정과 저항이다. 각 값은 −100~100%p다. 전체 상태에 적용하는 `"*"`와 개별 보정은 더한다. 버전 2는 강인 또는 항마로 얻은 저항에 이 보정을 더한다. 음수 저항은 해당 상태에 대한 약점이다. |
| `combat.json`의 `skills.<ID>` | `effect`가 `status`면 위력·주 능력치 없이 상태만 시도한다. `strike`나 `spell`에 태그를 붙이면 공격 명중과 별개로 살아남은 대상에게만 추가로 시도한다. 엄호·범위 처리를 마친 실제 대상마다 따로 판정한다. |

상태별 성공률과 지속 시간의 적용은 [전투 판정](battle.md#명중부터-반격까지)과 [특성과 상태](battle.md#특성과-상태)를 따른다. 무효와 저항은 구분해서 표시하며 둘 다 직접 피해나 소모 MP를 되돌리지 않는다.

**표시와 검사**　[한국어](../resources/locales/ko/status_effects.json)와 [영어](../resources/locales/en/status_effects.json)의 `status.<ID>.name`과 `.description`에 이름과 설명을 넣는다. 전투 상태창에서 남은 턴을 보고 마우스를 올려 설명을 읽는다. 설명에는 `{damage}`와 `{penalty}`를 쓴다. 기술 설명은 `{chance}`, `{turns}`, `{radius}`도 지원한다.

[훈련장 유닛별 저항 설정](#전투-훈련장) · [상태 성공률과 지속 시간 검사](#훈련장-자동-검사) · [판정 고정과 재현](code.md#전투-훈련장)

### 버프와 디버프

[상태 설정](../resources/config/status_effects.json)의 `definitions`에 효과를 두고 [기술 설정](../resources/config/combat.json)의 `skills`에서 `statusTag`로 연결한다. 버프와 디버프도 상태 설정의 `campaign`, `training` 스위치를 따른다. 새 기술을 파티에서 쓰려면 [기술 편성](#전투-기술-편성)에 추가한다. 1장 파티의 기본 편성은 유지하고 [훈련장](../resources/battles/tests/training.json)에 예시를 배치했다.

**범위 버프 예시**　나루가 용기의 노래를 부르면 대상과 주변 한 칸의 아군은 2턴 동안 공격과 마력이 3씩 증가한다. 마나 비용은 시전 한 번에 3이다.

```json
{
  "definitions": {
    "valor": { "turns": 2, "flat": { "attack": 3, "magic": 3 } }
  }
}
```

```json
{
  "skills": {
    "rally": {
      "mode": "instant", "effect": "buff", "target": "ally", "statusTag": "valor",
      "cost": 3, "range": 3, "radius": 1, "cast": 0.25
    }
  }
}
```

| 기술 설정 | 판정 |
|---|---|
| `effect: buff` | 양수 보정을 확정 적용한다. 저항·면역과 훈련장 회피 고정의 영향을 받지 않는다. `chance`는 생략하거나 100을 쓴다. |
| `target`, `range`, `radius` | 버프와 정화는 [기술 대상과 범위](#기술-대상과-범위)에서 같은 지정 방식을 쓴다. |
| `effect: debuff` | 적에게 음수 보정을 시도한다. `chance`와 [저항·면역](#상태-이상과-저항)을 적용한다. `buff`와 `debuff`에는 `power`와 주 능력치를 지정하지 않는다. |
| `effect: strike` 또는 `spell` | 디버프 태그를 붙이면 회피 여부와 무관하게 생존한 대상에게만 추가 판정을 한다. 저항해도 공격 피해는 유지한다. 피해와 반격 예상치는 행동을 시작할 때의 능력치로 산출한다. 반격을 실행할 때는 적용된 상태를 반영해 피해를 다시 계산한다. |

**수치**　같은 태그에 강화와 약화를 섞지 않는다. 다음 보정은 모두 정수이고 변화가 없는 키는 생략한다.

- `flat`은 고정값, `percent`는 원래 능력치의 백분율이다. `attack`·`defense`·`magic`·`resistance`·`agility`·`move`에 고정값 ±1~10000과 비율 ±1~100을 함께 쓸 수 있다. `resistance`는 마법방어력이다.
- `accuracy`·`evasion`·`critical`·`criticalResistance`·`statusAccuracy`·`statusResistance`는 `flat`에만 ±1~100%p를 넣는다. 마지막 두 항목은 모든 해로운 상태의 성공률과 저항에 적용한다. 명중·치명타는 [전투 규칙](../resources/config/battle_rules.json)의 판정 스위치와 상한을 따른다.
- 원래 능력치에 고정값 합계와 **원래 능력치 × 비율 합계 ÷ 100**을 더한다. 비율 부분은 한 번만 반올림하며 절댓값이 0.5면 1로 처리한다. 예를 들어 공격 8에 +2 및 +25%가 두 번 쌓이면 8 + 4 + 4 = 16이다. 이동력과 전투 능력치는 0 아래로 내려가지 않는다.
- `turns`는 [상태 지속 시간](#상태-이상과-저항)을 따른다. `maxStacks`는 1~9이고 기본값은 1이다. 같은 태그가 다시 성공하면 한도까지 1중첩씩 쌓고 지속 시간을 갱신한다. 한도에서는 시간만 갱신한다. 중첩은 `flat`과 `percent`에만 적용하며 같은 태그의 모든 중첩은 함께 만료된다.
- 효과명과 설명은 [한국어](../resources/locales/ko/modifiers.json)와 [영어](../resources/locales/en/modifiers.json)에 둔다. `{modifiers}`는 기술 설명에서 1중첩 수치, 전투 상태창 설명에서 현재 중첩 합계다. `{maxStacks}`는 한도다. 전투 상태창의 효과 색상은 [UI 설정](../resources/ui/ui_config.json)의 `colors.battleBuff`와 `colors.battleDebuff`로 바꾼다.
- [훈련장 자동 검사](#훈련장-자동-검사)에서는 `targets`로 선택 범위를, `stats`로 보정 결과를 확인한다.

### 상태 해제와 버프 제거

[기술 설정](../resources/config/combat.json)의 `skills`에서 아군 정화는 `cleanse`, 적의 버프 제거는 `dispel`로 지정한다. 아래 두 기술은 각각 상태 이상 한 종류와 버프 한 종류의 1중첩을 지운다. 새 기술은 [기술 편성](#전투-기술-편성)에 등록하고 [한국어](../resources/locales/ko/removal.json)와 [영어](../resources/locales/en/removal.json)에 이름과 설명을 둔다.

```json
{
  "clear_mind": {
    "mode": "instant", "effect": "cleanse", "cost": 1, "range": 3, "cast": 0.2,
    "remove": { "types": ["ailment"], "limit": 1 }
  },
  "unravel": {
    "mode": "instant", "effect": "dispel", "cost": 1, "range": 3, "cast": 0.2,
    "remove": { "limit": 1, "stacks": 1 }
  }
}
```

- `cleanse`는 [아군 대상 설정](#기술-대상과-범위)을 사용한다. `dispel`은 적에게만 쓰며 `target`을 생략한다.
- `remove`를 생략하면 해제 가능한 효과를 모두 지운다. `remove.types`는 정화에만 쓴다. 수면·중독·둔화·침묵은 `ailment`, 능력치 보정으로 적용한 약화는 `debuff`다. 기본은 두 종류 모두다. 특정 효과만 지우려면 `"remove": { "tags": ["poison"] }`처럼 상태 ID를 지정한다. `types`와 `tags`를 함께 쓰면 두 조건을 모두 만족해야 한다. 배열을 지정할 때는 중복 없이 한 항목 이상 넣는다.
- `remove.limit`은 유닛마다 해제할 서로 다른 효과 수, `remove.stacks`는 각 효과에서 뺄 중첩 수다. 각각 생략하거나 0이면 제한이 없다. 일부만 지운 경우 남은 중첩의 지속 시간은 그대로다. 기술 설명에는 `{removeLimit}`, `{removeStacks}`, `{radius}`를 쓸 수 있다.
- [상태 설정](../resources/config/status_effects.json)의 `definitions`에서 `removable`을 `false`로 지정하면 지속 시간이 끝날 때까지 보호한다. 기본값은 `true`다. `removalPriority`는 0~100이며 기본값은 0이다. 높은 수부터 해제하고 동점이면 상태 ID 오름차순을 따른다. `tags`를 생략하면 기존 일회성 공격 강화·가속 또는 노출·감속도 상태 ID가 있는 효과 다음에 처리한다. 방어·엄호·특성은 유지한다.
- 해제할 효과가 없어도 기술을 선택해 사거리를 볼 수 있다. 시전을 확정하려면 중심 또는 범위 안에 지울 수 있는 효과가 하나 이상 있어야 한다. [수면 해제 후 행동 가능 시점](battle.md#수면과-행동-기회) · [초기 상태 지정](#전투-훈련장) · [해제와 중첩 검사](#훈련장-자동-검사)

### 전투 특성 설정

[특성 정의](../resources/config/traits.json) 버전 1은 [전투 규칙](../resources/config/battle_rules.json) 안에서 사용한다. 훈련장은 두 파일의 `training`을, 본편은 두 파일의 `campaign`을 모두 켜야 한다. 현재 두 곳 모두 켜져 있다. 특성 파일을 생략하거나 이 파일의 스위치만 끄면 기존 능력치 판정에 특성이 붙지 않는다. [훈련장 설정 갱신](code.md#전투-훈련장)

#### 부여 방법

| 위치 | 역할 |
|---|---|
| `definitions.<특성 ID>` | 발동 시점, 조건과 효과를 정의한다. 이름과 설명은 [한국어](../resources/locales/ko/traits.json)와 [영어](../resources/locales/en/traits.json)의 `trait.<ID>.name`, `trait.<ID>.description`에 넣는다. 효과 수치는 `{mpPercent}`, `{hpPercent}`, `{mpBoost}`, `{power}`, `{damagePercent}`, `{healing}`, `{targetHpMax}`, `{terrainDiscount}` 등으로 삽입한다. |
| `races.<종족 ID>` | 기본 특성 ID 하나 또는 한 개 이상을 담은 배열을 쓴다. 흰여우는 `["mana_regen", "weapon_summon"]`을 순서대로 받는다. |
| `characters.<캐릭터 ID>` | `race`에 종족, `additionalClasses`에 추가 직업 ID 배열을 넣는다. 추가 직업도 `classes`에서 특성을 가져온다. 캐릭터의 단일 속성은 `elements.json`에 지정한다. |
| `characters.<캐릭터 ID>.personal` | 개인 고유 특성 1개를 설정한다. |
| `classes.<직업 ID>` | 현재 `classId`에 따라 직업 특성 1개를 추가한다. 직업이 바뀌면 다음 전투에서 새 직업의 특성을 읽는다. |
| `characters.<캐릭터 ID>.retiredTraits` | 기존 저장에서 사라진 특성에 쓴 SP를 복구한다. 특성 ID별로 과거의 단계별 비용(1~4개)을 등록한다. 예를 들어 `{"endure":[1,2,4,8]}`은 2단계 구매에 3 SP를 반환한다. [저장 복원](code.md#성장-기록-복원) 외에는 적용하지 않는다. |
| `characters.<캐릭터 ID>.story` | 완료된 사건 또는 선택 플래그를 키로, 얻는 특성 ID를 값으로 쓴다. 저장 이력을 복원하면 조건을 다시 판정한다. 한 번 부여된 이야기 특성은 직업 슬롯과 독립적이다. |
| [훈련장 편성](#전투-훈련장) | 유닛의 `classId`, `traits`, `flags`로 직업·슬롯·이야기 플래그를 시험한다. |

예를 들어 정지 상태에서 공격 마법을 쓰면 라운드당 한 번 위력을 5 올리는 특성은 아래처럼 만든다. `definitions` 안에 항목을 넣고 원하는 직업·캐릭터에 연결한다. 이 예시에서는 훈련장 루나의 개인 특성으로 지정한다.

```json
"steady_cast": {
  "trigger": "attack",
  "when": { "kind": "magic", "moved": false },
  "effect": { "power": 5 },
  "group": "casting",
  "priority": 20,
  "uses": 1,
  "reset": "round"
}
```

```json
{ "unit": "luna", "traits": { "personal": "steady_cast" } }
```

#### 발동 조건과 효과

`when`은 생략할 수 있다. 지정한 조건이 모두 맞아야 한다. `ownerHpMax`와 `targetHpMax`는 0~100의 HP 백분율 상한이며 경계값을 포함한다. 50이면 현재 HP의 두 배가 최대 HP 이하인지 검사한다. `skill`은 기술 ID 하나로 한정한다.

| `trigger` | 조건 | `effect` |
|---|---|---|
| `battleStart` | 전투 시작 시 한 번 적용한다. `when` 조건이나 횟수, 그룹, 우선순위는 지정하지 않는다. | `animation`에 캐릭터별 동작 키를 넣는다. `weapon_summon`은 `battle_summon`을 사용한다. 서로 다른 진입 동작을 동시에 부여할 수 없다. |
| `attack` | 공격 시도 시 `kind`가 `physical` 또는 `magic`인지 검사한다. `moved`, `rear`, `flank`, `highGround`, `dash`, `usesHeart`는 참·거짓 조건이다. `skill`과 양쪽 HP 조건도 쓸 수 있다. | `power`는 고정 위력, `damagePercent`는 [기본 피해 증가율](battle.md#전투-계산과-표시)(0~500%)이다. 설명의 `{movement}`는 해당 단계의 이동 조건을 표시한다. `accuracy`와 `critical`은 명중률과 명중 시 치명타 확률의 %p 보정이다. 확정 명중 및 치명 불가 설정은 유지한다. |
| `passive` | 상시 적용한다. 조건, 횟수, 그룹, 우선순위를 지정하지 않는다. | `basicRange`는 기본 공격과 반격의 최대 사거리, `magic`은 마력, `evasion`과 `criticalDamage`는 회피·치명 피해율 보정(%p)이다. 마력은 0~10000, 나머지는 0~100이다. |
| `turnStart` | [턴 시작 회복](battle.md#자연-회복)에 적용한다. | `hpPercent`, `mpPercent`는 최대치에 대한 비율이다. `mpBoost`는 MP 비율 회복량의 증폭률이다. |
| `movement` | 이동력과 지형별 이동 비용에 적용한다. | `move`를 기본 이동력에 더하고, 가장 큰 `terrainDiscount`만큼 험지 비용을 줄인다. 최저 비용은 1이며 높이 차에 따른 비용은 별도다. 나루는 기본 4칸에 길잡이 1칸을 더한다. 특성 강화 시 험지 할인만 증가한다. |
| `element` | `when.element`와 같은 속성의 공격에 상시 적용한다. `uses`, `group`, `priority`는 생략한다. | `dealtPercent`는 주는 피해, `receivedPercent`는 받는 피해의 증감률이다. `heat_resistance`는 불 공격에 `receivedPercent` −20을 적용한다. 설명에 `{dealtPercent}`, `{receivedPercent}`를 쓸 수 있다. |
| `heal` | 회복 직전 시전자와 대상의 HP, `moved`, `skill`을 검사한다. | `healing`을 합산한 뒤 0부터 잃은 HP 사이로 제한한다. |
| `lethal` | 피격자가 쓰러질 때 `ownerHpMax`를 검사한다. 반격도 포함한다. | `"survive": true`로 HP 1을 남긴다. 횟수 제한이 필수다. |
| `status` | 피격자의 `ownerHpMax`, 기술 ID와 `status`를 검사한다. `status`는 기술의 `statusTag`와 일치해야 한다. | `"block": true`로 해당 상태를 무효화한다. 기술 비용은 소비한다. |
| `statusModifier` | `when.status`를 생략하면 모든 상태에 적용한다. | `effect.accuracy`와 `effect.resistance`를 −100~100%p로 지정한다. 지속 보정에는 횟수·그룹·우선순위를 두지 않는다. |

- `group`은 함께 비교할 특성 그룹, `priority`는 그룹 안의 우선순위다. [부여 순서](code.md#특성-적용과-턴-진행) · [우선순위와 동률 처리](battle.md#특성과-상태)
- `uses`는 1~10000이며 생략하면 제한이 없다. `reset`은 `battle`이 기본값이고 `round`면 새 라운드마다 초기화한다. 공격 시도에서 발동한 보정은 빗나가도 사용한다.
- `hidden`을 켜면 전투 화면에 이름·설명·출처를 표시하지 않는다. [1장 공개 시점](../resources/battles/balance.md#1장-기준-전투)
- [공용 기술](../resources/config/combat.json)의 `effect`가 `skip`이면 `statusTag`가 필요하고 위력과 주 능력치는 사용하지 않는다. [상태 설정](#상태-이상과-저항)에 등록된 태그는 `skip`이 켜져 있어야 한다. `slow`와 `expose`에도 태그를 지정할 수 있다. 시험 기술 `mist_dream`은 1장 본편의 보유 기술에 추가하지 않았다.
- 발동 예고와 사용 횟수는 [훈련장 자동 검사](#훈련장-자동-검사)의 `traits`, `spent`, `skipped`로 확인한다.

### 기술 대상과 범위

`skills.<ID>.range`는 시전자에서 중심까지의 최대 거리로 1 이상의 정수다. 최대 사거리와 효과 반경은 가로·세로 칸 수를 더한 맨해튼 거리로 잰다. [발사 위치 설정](#공격-방식과-연출)에 따라 가까운 칸이 추가로 제외될 수 있다. 중심에는 살아 있는 유닛이 있어야 한다. 자신을 중심으로 허용한 기술은 거리 0에서도 지정할 수 있다.

`target`은 `heal`, `buff`, `shield`, `cleanse`에 지정할 수 있다. 생략 시 `heal`은 `otherAlly`, 나머지 세 효과는 `ally`다. 치유의 손길은 `"target": "ally"`로 지정한다.

| `target` | 선택할 수 있는 중심 | 범위 안의 시전자 |
|---|---|---|
| `ally` | 자신을 포함한 아군 | 다른 아군을 중심으로 해도 시전자를 포함한다. |
| `otherAlly` | 자신을 제외한 아군 | 반경 안에 있어도 시전자를 제외한다. |
| `self` | 자신만 | 자신이 중심이다. 반경이 있으면 주변 아군도 포함한다. |

`radius`는 중심에서 주변까지의 반경이다. 생략하거나 0이면 단일 대상, 1이면 중심과 상하좌우 한 칸이다. 중심과 같은 진영의 생존자에게 한 번씩 적용한다. `cover`, `empower`, `haste`는 시전자를 제외한 아군에게 쓴다. `cover`는 반경 0만 허용한다. [해제할 효과가 필요한 경우](#상태-해제와-버프-제거) · [범위 판정 구현](code.md#전투)

### 공격 방식과 연출

[전투 설정](../resources/config/combat.json)의 `skills`에 원하는 ID로 기술을 추가한다. [한국어](../resources/locales/ko/skills.json)와 [영어](../resources/locales/en/skills.json)의 `skill.{id}.name`과 `skill.{id}.description`을 채우고 `basicAttack` 또는 보유 `skills`에 연결한다. 실행 파일은 그대로 두고 변경한 묶음으로 게임을 다시 시작한다.

| 항목 | 의미 |
|---|---|
| `mode` | `melee`는 근접 동작, `projectile`은 투사체 이동, `instant`는 선택한 대상 위치에 바로 발현한다. 빈칸은 선택할 수 없다. |
| `effect`, `power` | 판정 종류와 기본 위력이다. 물리는 `strike`, 마법은 `spell`을 쓴다. `shield`는 [보호막](#보호막)으로 물리·마법 피해를 먼저 흡수한다. `power`는 0 이상이고 기본값은 0이다. [규칙별 위력 설정](#능력치와-확률-설정) |
| `primary` | 기본값은 `none`이다. `strength`, `agility`, `vitality`, `endurance`, `intelligence`, `willpower` 중 하나를 쓸 수 있다. 공격 피해에 주 능력치를 따로 더하는 것은 구형 규칙에서만 적용한다. [현행 피해 계산](battle.md#명중부터-반격까지) |
| `cost`, `range`, `radius`, `target` | `cost`는 시전당 MP 비용으로 0 이상의 정수다. 거리·반경과 시전자 포함 여부는 [기술 대상과 범위](#기술-대상과-범위)를 따른다. |
| `cast` | 시전 시간(초). 생략하면 근접은 공격 모션의 타격 시점, 다른 두 방식은 0초를 쓴다. |
| `launchFromNextCell` | 기본값은 `false`다. `true`는 자신을 대상으로 삼지 않는 `projectile` 기술에 쓰며 `range`가 2 이상이어야 한다. 최소 사거리는 맨해튼 거리 2다. 상하좌우 한 칸은 제외하고 바로 대각선에 있는 대상은 허용한다. 시전·비행 효과의 출발점은 시전자와 목표를 잇는 직선 위에서 시전자로부터 한 칸 떨어진 지점이다. [1장 주문](../resources/battles/skills.md#1장-기술과-현재-설정) |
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

#### 보호막

[전투 규칙](../resources/config/battle_rules.json) 버전 2에서 `skills.<ID>.shieldMagicPercent`로 최종 마력의 몇 퍼센트를 보호량에 더할지 정한다. 범위는 0~500이다. 기본 위력과 마음 보정을 합산하고 마지막에 반올림한다. `shieldTurns`는 보호받는 대상의 행동 기회 수로 1~99를 지정한다. 둘 다 기본값은 0이다. 지속 시간을 생략하거나 0으로 두면 소진되거나 전투가 끝날 때까지 유지한다.

대상이 자신에게 시전한 행동은 지속 시간에서 제외한다. 공격과 반격을 막을 때마다 남은 보호량이 줄고 턴마다 충전되지는 않는다. 새 보호막은 더 강할 때 교체하며 같은 양이면 더 오래 유지되는 쪽을 쓴다. [전투 화면 설정](../resources/ui/battle_ui.json)의 `unitHp.shield`는 HP 막대 아래에 남은 보호량을 최대 HP에 비례해 표시하는 막대의 색이다.

[별의 보호](../resources/battles/skills.md#불의-보호와-별의-보호) `star_guard`는 첫 습득 시 1레벨이다. MP 3으로 이동 후에도 자신이나 3칸 이내 아군 한 명에게 2턴 동안 `반올림(최종 마력 × 0.5 + 마음 × 2)`의 보호막을 씌운다. [시전 연출](../resources/sources/chapter1/star_guard/effect.json)은 [24프레임 생성기](../resources/sources/chapter1/star_guard/make.cjs)에서 만든다. 훈련장의 같은 이름 배치에서 자신과 동료를 각각 대상으로 확인한다.

#### 효과 폴더

[가시덩굴](../resources/battles/skills.md#가시덩굴) `thorn_vine`은 나루가 합류할 때 치유의 손길과 함께 장착하는 나무 속성 주문이다. 이동 후에도 시전할 수 있다. [1장 기술 원본](../resources/sources/chapter1/skills.json)과 [전투 설정](../resources/config/combat.json)에서 기본 위력은 3이다. 1~5레벨의 `damagePercent`는 80·88·96·112·128이며 최종 피해만 반올림한다. [24프레임 효과](../resources/sources/chapter1/thorn_vine/effect.json)는 대상의 발밑에서 0.66초간 재생된다.

4레벨부터 [속박](../resources/config/status_effects.json) `root`이 한 턴 동안 이동을 막는다. 5레벨은 반경 2칸의 적을 공격한다. 중심·1칸·2칸의 `damagePercent`는 128·96·64이고 기본 속박 확률은 100%·80%·60%다. 피해를 입은 적도 각자 마법 상태 저항에 따라 속박에 저항할 수 있다. [레벨별 전투 비교](../resources/references/field/vine_levels/vines_all.gif)

[치유의 손길](../resources/battles/effects/healing_touch/effect.json)은 `visual: "healing_touch"`로 지정한다. 준비 자세가 끝나고 시전 효과가 0.30초간 재생된 뒤 대상의 발을 기준으로 원형 빛과 회복 표시가 0.80초 동안 올라온다. [BakeHealingTouch.ps1](../resources/sources/chapter1/BakeHealingTouch.ps1)을 실행하면 160×160px 크기의 24프레임을 6열로 묶은 발광 시트와 일반 시트를 다시 만든다.

1장 [파이어볼](../resources/battles/effects/ember/effect.json)은 [기술 설정](../resources/config/combat.json)에서 `arcHeight`를 0으로 두어 직선으로 가속한다.

[별똥별](../resources/battles/effects/starlight/effect.json)은 [시트 생성 코드](../resources/sources/chapter1/BakeEffects.cpp)에서 별과 빛을 원본의 126.5%로 그린다. 비행과 명중 모두 80×80px 프레임의 중심을 기준점으로 쓴다. 명중하면 별과 꼬리가 함께 사라지면서 금빛 섬광과 작은 별 다섯 개가 퍼진다. `burst_light.png`와 `burst.png`는 각각 176×176px 프레임 24개를 6열로 묶어 기본 명중 시간 0.38초 동안 재생한다. `aboveBars`를 켜서 체력바 앞에 효과를 그리고 그 위에 피해 숫자를 표시한다.

새 효과는 폴더에 `effect.json`과 PNG 시트를 함께 둔다. `layers`의 순서대로 그린다.

- 기본 근접 공격은 [공통 명중 효과](../resources/battles/effects/basic_impact/effect.json)를 쓴다. [활](../resources/battles/effects/shaft/effect.json)과 두 지팡이는 `impactEffect`에 같은 효과의 폴더 이름을 지정한다. 화살의 비행, 지팡이의 궤적과 타격 정지는 개별 동작에 남긴다.
- `impactEffect`는 같은 상위 폴더에 있는 명중 전용 효과의 `layers`, `duration`, `targetHeight`, `bounce`를 가져온다. 참조를 중첩하거나 명중 레이어를 중복으로 지정할 수 없다. 시전이나 비행 레이어가 없으면 참조하는 쪽의 `layers`는 생략할 수 있다. 기본 공격과 반격이 빗나가거나 대상이 면역이면 명중 효과와 타격 정지를 건너뛴다.

- `phase`는 `cast`(시전), `flight`(비행), `impact`(명중 후) 중 하나다. 재생 시간이 없는 단계는 건너뛴다. `duration`은 명중 후 재생 시간으로 기본 0.38초다.
- 각 레이어에 파일명 `image`와 한 프레임 안의 기준점 `anchor: [x, y]`를 지정한다. `frames`는 전체 프레임 수로 기본값은 1이다. `columns`는 한 행에 들어갈 수로 기본값은 전체 프레임 수다. 같은 크기의 프레임을 왼쪽에서 오른쪽으로 채우고 다음 줄로 넘어간다. 마지막 행의 남는 칸도 확보한다.
- `at`은 `source`, `moving`, `target`을 지원한다. 시전·비행·명중 단계의 기본 위치가 각각 이 순서다. `sourceHeight`와 `targetHeight`는 발에서 위로 잰 기준 높이로 기본 44px, 36px이다. 바닥 효과는 `targetHeight`를 0으로 둔다.
- `blend`는 기본 `alpha`, 발광용은 `add`다. 오른쪽을 향한 그림에 `orient: true`를 지정하면 비행 방향에 맞춰 회전한다. `stretch: true`는 오른쪽 끝을 기준점으로 둔 꼬리 그림을 시전자부터 현재 위치까지 늘린다.
- `aboveBars`는 체력바 앞에 그릴지 결정한다. `lean`은 근접 기본 공격의 준비 동작에서 몸을 뒤로 빼는 거리 또는 전용 동작이 없는 시전자의 반동 크기다. `bounce`는 피격 동작이 없는 대상의 반동 거리다. 두 값은 칸 단위이며 기본값은 0이다.
- `lunge`는 근접 기본 공격과 반격 때 스프라이트에 더하는 전진 거리다. 설정 범위는 0~1칸, 기본값은 0.27칸이다. 루나와 나루는 발 디딤이 그림에 들어 있어 `lean`과 `lunge`를 둘 다 0으로 둔다. 돌진 기술의 이동 거리는 별도로 정한다.
- [combat.json](../resources/config/combat.json)의 `basicMeleeVisuals`는 캐릭터 ID와 `battles/effects` 아래의 효과 폴더 이름을 연결한다. 근접 기본 공격과 반격에 사용하며, 생략한 캐릭터는 기본 기술의 `visual`을 따른다. [루나](../resources/battles/effects/cinder_strike/effect.json)와 [나루](../resources/battles/effects/sprout_strike/effect.json)의 `hitStop`은 타격 순간 공격 동작을 멈추는 시간으로 각각 0.024초, 약 0.0167초다. 설정 범위는 0~0.15초, 기본값은 0초다. 빗나감과 면역에는 일시 정지와 `impact` 효과를 적용하지 않는다.

이전 묶음의 개별 `projectile` 값은 제거하고 각 기술에 `mode`를 지정한다. 1장 [설치 원본](../resources/sources/chapter1/skills.json)과 [시트 내보내기 도구](../resources/sources/chapter1/BakeEffects.ps1)는 제작용이다. 게임은 배포된 설정과 시트만 읽는다. 다른 게임의 효과를 추가할 때 이 도구를 수정할 필요가 없다.

### 전투 효과음

[전투 설정](../resources/config/combat.json) 최상위의 `"battleSounds": "sounds.json"`으로 [전투 효과음 목록](../resources/battles/sounds/sounds.json)을 선택한다. 목록과 WAV 파일은 모두 `resources/battles/sounds/`에 둔다. 파일을 수정하고 본편이나 훈련장을 다시 실행하면 적용된다. `battleSounds`를 생략하면 아래 소리가 꺼지고 [처치 연출](#몬스터-처치-연출)의 설정은 유지된다.

`entries`와 `basicMelee`는 캐릭터 ID를, `skills`는 기술 ID를, `items`는 [소지품 목록](../resources/config/inventory.json)의 아이템 ID를 키로 쓴다. 아래 예시는 루나의 지팡이 소환음과 기본 공격음, 파이어볼의 세 단계, 일반 피격음을 설정한다.

```json
{
  "entries": {
    "00000001": { "file": "staff_summon.wav", "volume": 64, "at": 0.2 }
  },
  "basicMelee": {
    "00000001": {
      "swing": { "file": "staff_heavy_swing.wav", "volume": 78, "at": 0.28 },
      "hit":   { "file": "staff_heavy_hit.wav", "volume": 78, "at": 0 }
    }
  },
  "skills": {
    "fireball": {
      "cast":   { "file": "ignite.wav", "volume": 46, "at": 0 },
      "flight": { "file": "flame.wav",  "volume": 67, "at": 0 },
      "impact": { "file": "burst.wav",  "volume": 62, "at": 0 }
    }
  },
  "reactions": {
    "hit": { "file": "hit.wav", "volume": 68, "at": 0 }
  }
}
```

- `file`은 같은 폴더의 파일 이름이다. 여러 기술이 한 파일을 공유할 수 있다.
- `volume`은 마스터와 효과음 설정에 추가로 곱할 0~100 사이의 백분율이다. 기본값은 100이다. 한 소리만 끄려면 0으로 두거나 해당 항목을 생략한다.
- `at`은 **해당 단계** 안의 시작 비율이다. 0 이상 1 미만이며 기본값 0은 단계 시작과 동시에 재생한다. 예를 들어 비행 시간이 0.53초일 때 `flight.at`이 0.5이면 발사 0.265초 뒤에 재생한다. 음원의 길이와 음높이는 변하지 않는다.

| 위치 | 재생 조건 |
|---|---|
| `items.{아이템 ID}` | 전투에서 소모품을 사용했을 때만 한 번 재생한다. `at`은 회복 표시 0.65초 안의 시작 비율이다. 회복초·빵·열매는 [씹는 소리](../resources/battles/sounds/item_bite.wav), 맑은샘물은 [마시는 소리](../resources/battles/sounds/item_drink.wav)를 쓴다. |
| `entries.{캐릭터 ID}` | 전투 시작과 재도전 시 해당 캐릭터가 바라보는 방향의 전투 진입 동작에 맞춰 한 번 재생한다. 진입 동작이 없으면 생략한다. |
| `basicMelee.{캐릭터 ID}.swing` | 근접 기본 공격과 반격에서 휘두르는 소리. `at`은 공격 시작부터 타격까지의 시간에 적용한다. |
| `basicMelee.{캐릭터 ID}.hit` | 일반 피해가 발생한 순간의 타격음. 치명타는 기존 `reactions.critical`을 우선한다. 빗나감과 면역에는 타격음을 재생하지 않는다. |
| `basicMelee.{캐릭터 ID}.hitLeadSeconds` | 한 파일 안에서 물어뜯는 소리처럼 실제 타격이 들리는 지점까지의 시간(초). 타격음 재생 시점을 이만큼 앞당기되 해당 공격 시작보다 빨리 재생하지 않는다. 생략하면 0초다. |
| `basicMelee.{캐릭터 ID}.useHitOnCritical` | 켜면 치명타에도 해당 인물의 타격음을 한 번만 재생한다. 기본값은 꺼짐이다. |
| `castLead` (선택) | 시전 동작에 준비 구간이 있을 때만 한 번 재생한다. `at`은 준비 구간에서의 비율이다. |
| `skills.{id}.cast` | 공격 준비나 시전. 일반 근접 공격의 휘두르기와 활시위 소리도 이 단계에 있다. |
| `skills.{id}.flight` | 투사체가 발사된 뒤부터 도착할 때까지. `projectile` 기술에만 지정한다. |
| `skills.{id}.impact` | 공격이 닿거나 치유·보호·상태 변화 등이 적용될 때. 모두 빗나가거나 막히면 생략한다. |
| `reactions.hit`, `critical`, `tick` | 실제 피해를 받은 순간의 일반·치명·턴 피해 반응. 치명 또는 턴 피해 항목이 없으면 일반 피격음을 쓴다. |
| `reactions.miss`, `immune`, `resisted` | 빗나감·면역·상태 변화 저항. 피격음과 구분한다. |

루나의 [소환음](../resources/battles/sounds/staff_summon.wav)은 진입 동작 5장 중 두 번째 장에서 시작한다. 6fps에서 `5 / 6 × 0.2`는 약 0.17초다. 소리가 커지다가 네 번째 장에서 지팡이가 나타날 때 맑게 울린다. 진입음만 끄려면 해당 캐릭터의 `volume`을 0으로 두거나 항목을 지운다. 여러 캐릭터가 함께 등장하면 각자 동작의 길이를 기준으로 `at`을 계산한다. 루나와 나루는 같은 파일을 같은 시점에 소환음으로 써서 함께 등장해도 한 번만 울린다.

루나와 나루는 [C5 시안](../resources/references/staff_hits/c_series/C5.wav)을 각각 양손용 `staff_heavy`와 한손용 `staff_light`로 나눠 쓴다. 루나와 나루의 `swing.at`은 각각 0.38과 0.43이다. 공격 시작 후 약 0.111초와 0.125초에 휘두르는 소리가 시작되고 두 사람 모두 약 0.292초에 타격음이 이어진다. `basicMelee`에 등록한 캐릭터는 근접 기본 공격과 반격에서 전용 소리가 공통 기술음과 일반 피격음을 대체한다. 캐릭터 항목을 지우면 공통 설정으로 돌아간다. 항목을 유지하고 `swing` 또는 `hit`만 생략하면 해당 단계가 무음이 된다. 산늑대(`00000123`)는 일반 공격과 반격이 명중할 때 [C안 물어뜯기](../resources/battles/sounds/wolf_bite.wav)를 한 번 재생한다. `hitLeadSeconds`를 0.175로 두어 달려들 때 으르렁거리는 소리가 시작되고, 타격 순간에 이가 맞물린다. 산늑대는 치명타에도 같은 소리를 쓴다. 빗나감과 면역에는 각각의 판정음만 사용한다.

범위 공격은 한 번의 시전과 명중에 기술음과 반응음을 각각 한 번만 재생한다. 여러 결과가 섞이면 피해를 우선하고 치명타가 있으면 치명음을 쓴다. 반격은 반격자의 기본 공격 설정을 따른다. 소리 파일을 읽을 수 없으면 해당 경로를 로그에 남기고 나머지 연출을 계속한다.

### 몬스터 처치 연출

[전투 설정](../resources/config/combat.json) 최상위의 `"enemyDefeatEffect": "stardust"`가 [별가루 설정](../resources/battles/effects/stardust/effect.json)을 선택한다. 폴더를 복사하고 이 값을 새 폴더 이름으로 바꾸면 다른 색과 속도를 시험할 수 있다. 본편과 훈련장을 다시 실행하면 반영된다. 항목을 생략하면 적은 0.18초 동안 서서히 사라진다.

`battles/effects/{enemyDefeatEffect}/effect.json`에는 아래 항목을 쓴다. 몬스터의 전투 시트에서 직접 입자 위치를 구하므로 별도 이미지가 필요 없다.

| 항목 | 별가루 설정 | 조절 방법 |
|---|---|---|
| `duration` | 0.83 | 피격이 끝난 뒤 시각 효과를 재생할 시간(0.05~5초) |
| `sound.file` | `stardust.wav` | `effect.json`과 같은 폴더에 있는 효과음 파일 이름 |
| `sound.volume` | 68 | 마스터와 효과음 볼륨에 추가로 곱할 비율(0~100%, 생략 시 100) |
| `sound.at` | 0 | 연출 중 소리를 내기 시작할 시점(0 이상 1 미만, 생략 시 0) |
| `color`, `highlight` | [255, 193, 68], [255, 253, 227] | 기본색과 밝은 중심색. RGB 각 0~255 정수 |
| `particleCount` | 78 | 몸에서 피어오르는 작은 입자 수(0~512 정수) |
| `rise`, `spread` | 92, 46 | 입자가 오르는 높이와 좌우로 퍼지는 폭(각 0~512px) |
| `ringRadius` | 58 | 바닥 빛고리의 가로 반지름(0~256px). 0이면 숨긴다. |
| `glow` | 1 | 몸과 별 주위에 번지는 빛의 세기(0~2). 0이면 끈다. |
| `glints` | 별 9개 | 각 별을 `[x, y, 시작 비율, 반지름]`으로 지정한다. 최대 64개이며 `[]`로 비울 수 있다. |

발을 원점으로 오른쪽과 아래쪽이 양수다. 예를 들어 `[-9, -34, 0.223, 15]`는 발에서 왼쪽 9px, 위쪽 34px를 기준으로 전체 시간의 22.3% 지점에 반짝이기 시작한다. 좌표는 각각 −512~512px, 시작 비율은 0 이상 1 미만, 반지름은 1~64px다.

효과음은 선택 사항이다. 예를 들어 `"sound": { "file": "stardust.wav", "volume": 68, "at": 0.25 }`로 설정하면 피격이 끝나고 별가루가 퍼지기 시작한 뒤 전체 연출 시간의 25% 지점에서 소리가 난다. `duration`을 바꿔도 음원 자체의 길이와 음높이는 유지한다. `sound`를 생략하거나 `volume`을 0으로 두면 시각 효과만 재생한다. 범위 공격으로 같은 순간에 여러 적이 쓰러지면 한 번만 들린다.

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
| `counterFromRear` | `false` | 구형 규칙에서 후방 물리 기본 공격을 받았을 때 반격을 허용할지 정한다. |
| `countersPerRound` | 1 | 구형 규칙에서 유닛마다 한 라운드에 가능한 반격 횟수다. 0이면 반격을 끈다. |

정수 설정은 0~1000이다. 생략한 항목은 엔진에서 민첩 순서, 보정과 돌진 수치 0, 구형 규칙에서 후방 반격 허용 및 라운드당 반격 1회로 해석한다. 버전 2에서는 방향·횟수 제한 없이 [회피·방어 성공 시 반격](battle.md#회피와-방어-성공-시-반격)한다. [위치별 보정 조건](battle.md#명중부터-반격까지) · [배율과 방어 적용 순서](battle.md#전투-계산과-표시)

## 언어와 화면

`locales/languages.json`에 `default`와 언어별 `code/name/dialogueFolder`를 등록한다. 현재 기본 언어는 `ko`다. `locales/{code}/` 바로 아래 JSON을 파일명 순으로 합치며 단일 `locales/{code}.json`도 지원한다.

- 번역 파일은 UTF-8, 버전 1, `strings` 객체와 선택 `font`(`fonts/`의 TTF·OTF)를 쓴다. 중복 키, 잘못된 JSON, 한 언어 안의 서로 다른 글꼴 지정은 허용하지 않는다.
- `character.{id}.name`, `map.{chapter}.{y}_{x}`, `skill.{id}.name`과 `.description`처럼 표시 문구를 키로 관리한다. 캐릭터 그림과 이름을 공유하는 인물도 각 ID에 해당하는 이름 키를 언어별로 등록한다. `{cost}`·`{range}`·`{power}` 등 토큰 종류와 개수를 보존한다. 누락·빈 문구·토큰 오류는 기본 언어로 대체하고, 기본값도 없으면 키를 표시하고 로그를 남긴다.

### 필드 메뉴와 전투 HUD

`ui/` 안에서 상대 경로를 사용한다. 기본 배경색은 필드 메뉴가 차콜, 전투 HUD가 남색이며 테두리는 금색이다. 색은 `#RRGGBB`, `#RRGGBBAA` 또는 공용 색상 키로 지정한다. 설정은 시작 시 읽으며 변경 후 재실행한다.

| 파일 | 조정할 내용 |
|---|---|
| `ui_config.json` | 1768×1000 캔버스, 글꼴·색상, 9분할 프레임, 아이콘, 음원, `fieldMenu`와 `battleHud`. `preview.enabled`의 기본값과 현재 값은 `false`다. 미리보기에 쓸 파일은 `preview.file`로 지정한다. [미리보기 적용 범위](code.md#필드-메뉴와-언어) |
| `field_menu.json` → `field_ui.json` | 항목 순서·활성 여부·단축키·간격, `style`이 가리키는 탐색 HUD·대화창·선택 표시·장식. 키 충돌 시 기존 조작을 우선한다. |
| [map.json](../resources/ui/map.json) | `field_menu.json`의 `map` 항목이 가리키는 지도 화면이다. `window`는 최대 크기, `labels.current`와 `labels.visited`는 현재 위치와 방문 수(`{count}`)의 번역 키다. `places[]`의 `chapter`는 장 번호, `maps`는 한 장소로 묶을 맵 좌표 `[x, y]`의 목록, `at`은 지도에서 오른쪽·아래로 증가하는 정수 격자 좌표다. `indoor`는 실내 표시, `label`은 짧은 지명 번역 키다. 생략하면 기본 지명을 쓴다. [1장 설치 원본](../resources/sources/chapter1/install.py)의 `setup_map()`에서 같은 집의 위층과 아래층을 묶는다. |
| `inventory.json`, `journal.json` | 탭, 목록, 설명과 확인 문구. 별도 장비 화면을 정의한 이전 팩에서만 `equipment.json`을 읽는다. 저장 화면은 `save_load.json`에서 정한다. |
| [status.json](../resources/ui/status.json) | 파티 행·상세 탭·게이지·초상화. 필드 크롭은 픽셀 `[x, y, 너비, 높이]`다. 현재 1장의 `gauges`는 HP·MP·EXP 순이다. |
| `settings.json` | 환경설정 창 크기와 배경 밝기 선택지. `cameraZoomPresets`는 환경설정과 마우스 휠에서 공유한다. 기본값과 1장 설정은 `[0.5, 1, 2, 3, 4]`다. 이 목록 안에서 1을 포함해 중복 없이 오름차순으로 지정한다. |
| [battle_ui.json](../resources/ui/battle_ui.json) | `battleHud.style`로 연결한다. `tiles`, `unitHp`, `arrow`, `frame`, `gauge`, `command`, `hint`, `tooltip`으로 전장 표시와 명령, 조작 안내를 조정한다. `unitHp.offset`은 캐릭터의 보이는 맨 윗부분에서 체력바 채움 영역의 아래쪽 중앙까지의 거리다. 1장은 `arrow.visible`을 `false`로 두고 `unitHp.visible`은 `true`로 유지한다. |

**지도 표시 설정**

1장의 [map_style.json](../resources/sources/chapter1/map_style.json)에 `window`와 연결도용 `style`, [전경 지도](#전경-지도)의 `panorama`와 [월드맵](#월드맵)의 `worldMap`을 지정한다. `setup_map()`이 장소 목록과 번역 키를 합쳐 [ui/map.json](../resources/ui/map.json)을 만든다. 재설치할 때 유지할 변경은 제작 원본에 반영한다. 게임은 설치한 파일만 읽는다. 이전 지도에 필수 `style`이 없거나 표식을 그릴 수 없으면 해당 파일과 원인을 로그에 남기고 지도 메뉴만 끈다.

- `style.baseWindow`는 한 장소만 보일 때의 창 크기다. 방문한 장소들의 격자 범위가 한 칸 늘 때마다 해당 축에 `windowStep`을 더한다. 너비는 `minWidth` 이상, 두 축은 `window` 이내로 맞춘다. `margin`은 좌우·상하 각 여백, `maxSpacing`은 칸 간격의 상한, `centerOffset`은 중심 이동량이다. 크기와 거리는 UI 캔버스 단위로 쓴다.
- `labelTop`은 표식 중심에서 지명 상단까지의 거리, `labelHeight`는 지명 영역 높이, `labelPadding`은 글자 양옆 여백이다. `pathInset`만큼 선 양 끝을 표식 중심에서 띄운다. 아래로 뻗는 선은 `labelClearance`의 가로 반폭과 아래쪽 높이로 정한 지명 영역을 벗어난 뒤 그린다.
- `road`는 실외끼리, `door`는 한쪽 이상이 실내인 장소를 잇는 선이다. `color`와 `width`를 지정한다. 실선은 `dash`와 `gap`을 모두 생략한다. 점선은 둘 다 1 이상으로 지정한다.
- `outdoor`·`indoor`·`current`에는 지명 색 `label`과 하나 이상의 `layers`를 둔다. 배열 앞에서부터 겹쳐 그린다. 현재 위치에서는 `current`를 먼저 그리고 그 위에 실외 또는 실내 표식을 그린다. 각 층은 `shape`, `size`(전체 크기), `color`를 지정한다. `offset`은 중심 기준 이동량, `currentColor`는 현재 위치에서 쓸 색이다.
- `shape`는 `gem`, `star`, `circle`, `icon`, `arrow` 중 하나다. `circle`은 `segments`(3~512), `outline`, `outlineWidth`를 지정한다. `icon`은 공용 시트의 `sprite` 또는 `viewBox` 안의 점 목록 `paths`를 사용한다. `stroke`가 양수인 선은 경로마다 최소 두 점, 채운 도형은 최소 세 점이 필요하다. [교체 시험 방법과 화면 비교](code.md#리소스-교체와-오류-검증)

**전투 화면 배치**

- `backdrop.visible`은 전장 뒤의 밤하늘을 켠다. `center`와 `edge`는 중앙과 가장자리 색, `star`와 `stars`는 별의 색과 개수(0~1024)다.
- `ui_config.json`의 `battleHud.actor`는 아군 한 명의 상태창 크기(기본 288×104)를 정한다. `unitPanel`은 아군과 적의 상태창에 공통으로 적용한다. `layout.maxPanelWidthRatio`는 상태창과 기술 목록의 최대 너비를 캔버스 너비에 대한 비율로 정한다. `frame.panelCut`은 모서리를 깎는 크기다.
- `actor.useDialoguePortraits`를 켜면 `field_ui.json`의 `dialogue.portraits`에서 해당 인물의 초상화를 찾는다. `actor.dialogueCrop`은 이미지에 대한 비율 `[x, y, 너비, 높이]`다. 초상화가 없으면 전투 애니메이션을 사용한다. 아군은 `actor.crop`으로 자르고 적은 프레임 위쪽 여백만 덜어 낸다.
- `roster.visible`은 왼쪽 위의 아군 전체 목록을 켠다. 끄면 선택한 아군만 표시한다. `size`는 초상화 최대 크기, `gap`은 행 간격, `inset`은 초상화 안쪽 여백이다. `ally`와 `enemy`는 진영별 색이고 `inactive`는 행동을 마쳤거나 잠들거나 쓰러진 인물의 색이다.
- `battleHud.command`는 캐릭터 오른쪽에 세로로 놓는 각 버튼의 크기다. 기본값은 112×44이고 버튼 사이의 세로 간격은 `battleHud.gap`의 절반이다. 선택한 캐릭터 오른쪽에서 `battleHud.gap`만큼 띄운 뒤 `layout.commandOffset`으로 행동 버튼과 기술·아이템 목록 위치를 함께 조절한다. 주변 캐릭터와 겹쳐도 위치를 유지한다. `icons.move`, `icons.attack`, `icons.skill`, `icons.item`, `icons.defend`에 이동·공격·기술·아이템·대기 아이콘을 둔다. `icons.item.sprite`는 공용 시트의 `inventory`를 가리킨다. 이동 버튼은 맨 위에 표시하며 이동 후에는 다른 버튼을 옮기지 않고 숨긴다.
- 오른쪽 위 롤백 버튼은 `icons.rollback`과 번역 키 `battle.hud.rollback`을 사용한다. `hint.visible`을 꺼도 취소할 수 있는 동안에는 버튼이 보인다.
- 기술과 아이템 목록은 `skills.maxRows`로 한 번에 표시할 항목 수를 정하고 `rowHeight`로 행 높이를 정한다. 기술 목록은 `width`, 아이템 목록은 그 1.2배를 기준으로 화면에 맞춘다. 아이템 안내는 한 행을 더 쓴다.
- [한국어](../resources/locales/ko/battle.json)와 [영어](../resources/locales/en/battle.json)의 `battle.hud.items`, `battle.hud.useItem`, `battle.hud.itemTarget`, `battle.hud.noRecipient`, `battle.hud.depleted`는 명령, 사용 안내, 범위와 대상 선택, 대상 없음, 수량 소진을 표시한다. 아이콘과 물품 이름은 [소지품 설정](#소지품과-장비)을 공유한다.

`unitPanel.showStats`는 능력치 요약, `unitPanel.showTraits`는 보유 특성 목록, `tiles.showPathDots`는 이동 경로의 점을 제어한다. 1장에서는 세 값을 모두 `false`로 둔다. 항목을 생략하면 기존 리소스와 호환되도록 `true`로 처리한다. 상태 이상과 버프·디버프, 이동 가능 범위와 목적지 테두리는 이 설정과 관계없이 표시된다.

`field_ui.json`의 `hover`에서 적·상호작용·이동 가능·이동 불가 타일의 강조 색을 각각 `enemy`, `interactable`, `walkable`, `blocked`로 설정한다. 투명도를 포함한 색상이나 공용 색상 키를 쓸 수 있다.

**동료 상태창**　파티 목록에서 동료를 선택한다. `switchKey`(기본 Q) 또는 다음 동료의 초상화로 전환한다. 기본 능력치 행에는 이름과 현재 수치를 표시하고, 배분할 점수가 있을 때만 `+` 버튼을 둔다. 행에 마우스를 올리면 오른쪽에 `stat.<ID>.description`을 띄운다. 기력의 ‘최대 MP 증가’처럼 효과를 짧은 명사구로 적는다. 포인터를 행 밖이나 `+` 버튼으로 옮기면 설명을 닫는다. 행을 클릭해도 설명이 고정되거나 점수가 배분되지 않는다. 마음은 공개 후 현재 수치를 보여 주며 설명은 `???`로 표시한다.

종합 능력치에 포인터를 올리면 수치의 구성 내역과 최종 계산 결과만 표시한다. 배분 내역은 ‘항마 0’처럼 능력치 이름 뒤에 투자한 점수를 적는다. 보유 특성 카드에는 특성 설명을 표시한다. 두 창 모두 좌클릭하면 고정된다. 고정한 설명이 칸을 넘을 때만 스크롤바가 나타난다. 마우스 휠이나 스크롤바 드래그로 본문을 읽는다. 다른 항목을 선택하면 첫 줄부터 표시한다. 같은 항목을 다시 클릭하거나 × 또는 Esc로 고정을 푼다. 키보드는 Tab으로 종합 능력치에 진입하고 위아래로 항목을 고른다. 포인트가 남아 있을 때 Tab을 다시 누르면 투자로 돌아간다.

- `combatStats`에는 `attack`, `defense`, `magic`, `resistance`, `hpRegen`, `mpRegen` 중 표시할 항목을 순서대로 넣는다. 계산은 전투와 같은 규칙을 쓴다. 흰여우의 MP 재생 비율은 [traits.json](../resources/config/traits.json)의 `definitions.mana_regen.effect.mpPercent`로 정한다. [현재 회복량과 반올림](../resources/battles/balance.md#종족-특성과-마력재생)
- `symbols`에는 탭·속성·특성별 아이콘 경로와 색을 둔다. `hoverDelay`는 초 단위 대기 시간, `traitHeight`는 특성 두 줄의 전체 높이, `tooltipPadding`은 설명창 안쪽 여백이다. 특성은 5열 2행으로 배치한다. 카드에는 아이콘과 이름을 표시하고 마우스를 올리면 출처·레벨·효과를 보여 준다. 11개부터 이전·다음 페이지 버튼과 현재 쪽수를 표시한다. 마지막 페이지에서도 카드 크기를 유지한다.
- 장비 탭은 [소지품과 장비](#소지품과-장비)의 현재 착용 목록을 읽는다. 인벤토리 설정이 없는 리소스 묶음은 기존 `status.json`의 `equipment.<캐릭터 ID>`를 표시용으로 쓸 수 있다.
- [가방 화면](../resources/ui/inventory.json)의 `window`는 창 크기다. `columnWidths`의 세 수는 왼쪽 캐릭터·능력치, 가운데 목록, 오른쪽 아이템 정보의 너비 비율이다. 1장은 `[574, 536, 402]`를 쓴다. `grid`는 [열 수, 행 수] 순이며 각 값은 1~8이다. 생략하면 `[5, 5]`이고 1장은 `[5, 6]`으로 한 페이지에 30칸이다. `detailIconSize`는 아이템 정보의 아이콘 크기다. `tabs`의 `all`은 전체, `weapon`·`armor`·`accessory`·`shoes`는 해당 `slot`, `consumable`은 소모품, `keyItem`은 사건 중요품을 표시한다. 왼쪽 장비 칸은 물품 정의에서 부위가 처음 나타나는 순서대로 만든다. 상단의 골드 아이콘은 공용 시트의 `coins`다.
- 소지품 전신 일러스트는 [inventory.json](../resources/ui/inventory.json)의 `portraits.file`에 UI 폴더 기준 시트 경로를, `portraits.regions.<캐릭터 ID>`에 왼쪽 위부터 잰 픽셀 단위의 `[x, y, 너비, 높이]`를 지정한다. 지정한 영역이 없거나 읽을 수 없으면 해당 인물의 대화 초상화를 쓰고, 초상화도 없으면 대기 동작을 표시한다.
- 1장은 [전신 원본](../resources/sources/chapter1/portraits/inventory.png)을 [소지품 전용 시트](../resources/ui/portraits/inventory.png)로 설치한다. [루나](../resources/references/soft_anime_01/chapter1/inventory_luna.png) · [나루](../resources/references/soft_anime_01/chapter1/inventory_naru.png) · [생성 기록](../resources/references/soft_anime_01/chapter1/installed.imagegen.json)
- 소지품의 종합 능력치는 `status.json`의 `combatStats` 순서로 배치하고 이동과 속도를 추가한다. 수치 내역과 최종값은 상태창과 같은 형식으로 표시하며 `hoverDelay`와 `tooltipPadding`을 공유한다.

`status.json`의 `effectKinds`에 기술 효과별 설명 키를 둔다. 개별 기술 설명을 기본 언어에서도 찾지 못하면 해당 효과의 설명을 사용한다. `strike`, `spell`, `cover`는 필수다. `heal`, `empower`, `expose`, `haste`, `slow`, `buff`, `debuff`, `cleanse`, `dispel`을 생략하면 해당 효과는 공통 미등록 문구를 쓴다.

대화 초상화는 `field_ui.json`의 `dialogue.portraits`에 화자 이름 키와 이 파일 기준의 상대 경로로 등록한다. `portraitHeightTiles`는 기본 5.75칸이며 0이면 숨긴다. `portraitMaxWidthRatio`는 대화창 너비 대비 최대 폭(기본 0.25)이며 원본 비율을 유지한다. `portraitAlignment`는 남는 공간에서 왼쪽 0, 가운데 0.5, 오른쪽 1로 지정한다. 두 값 모두 0~1 범위다. 이름표가 초상화를 따라간다.

- 1장은 `character.00000001.name`에 `portraits/luna.png`, `character.00000121.name`에 `portraits/naru.png`를 쓴다. 설치 원본은 `resources/sources/chapter1/portraits/`에 둔다.
- 대화용 초상화는 중학생 또래의 정면 상반신을 그린다. 귀 끝까지 들어오는 1254×1254 투명 PNG에 두 사람의 눈높이와 선 굵기, 명암을 맞춘다. [루나](../resources/sources/chapter1/portraits/luna.png)는 짧은 은백색 머리와 루비색 눈을 지녔다. 화면 오른쪽 귀 아래에 금색 네 갈래 별핀으로 와인색 리본을 고정한다. 필드와 마찬가지로 대화, 타이틀, 스토리 일러스트에도 머리띠를 그리지 않는다. [나루](../resources/sources/chapter1/portraits/naru.png)는 호박색 눈과 바깥으로 뻗는 짧은 머리, 정수리의 둥글게 말린 머리카락과 두 개의 술이 달린 붉은 매듭을 살린다. 나루는 루나보다 조금 더 활짝 웃으며 말한다. 나루의 얼굴에는 주근깨를 넣지 않는다. [루나 대화 화면](../resources/references/soft_anime_01/applied/dialogue_luna.png) · [나루 대화 화면](../resources/references/soft_anime_01/applied/dialogue_naru.png) · [표정과 대사 연출](#표정과-대사-연출)

`gem.showCorners`와 `gem.showAccent`는 기본으로 끄며 `gem.visible`을 끄면 보석 전체를 숨긴다. 필수 설정이 없으면 메뉴를 비활성화한다. 선택 아이콘과 음원은 누락돼도 텍스트와 무음으로 조작할 수 있어야 한다.

[메뉴](../resources/references/field_ui/menu.png) · [소지품](../resources/references/field_ui/inventory_items.png) · [루나 장비](../resources/references/field_ui/inventory_luna.png) · [나루 장비](../resources/references/field_ui/inventory_naru.png) · [착용 비교](../resources/references/field_ui/inventory_compare.png) · [착용 결과](../resources/references/field_ui/inventory_equipped.png) · [해제 비교](../resources/references/field_ui/inventory_remove.png) · [중요품](../resources/references/field_ui/inventory_story.png) · [파티 목록](../resources/references/field_ui/party-status.png) · [기술 상세](../resources/references/field_ui/party-status-skills.png) · [이전 상태 시안](../resources/references/field_ui/status.png)

[이동 후 명령](../resources/references/field_ui/battle_items_moved.png) · [전투 소모품 목록](../resources/references/field_ui/battle_items.png) · [아군 선택](../resources/references/field_ui/battle_item_target.png) · [HP 회복](../resources/references/field_ui/battle_item_hp.png) · [MP 회복](../resources/references/field_ui/battle_item_mp.png)

[부위별 장비](../resources/references/field_ui/inventory_slot.png) · [승리와 경험치 집계](../resources/references/field_ui/victory_exp.gif) · [레벨업 결과](../resources/references/field_ui/victory_level.png)

### 전경 지도

[ui/map.json](../resources/ui/map.json)의 선택 항목 `panoramas[]`에 장별로 한 항목을 둔다. 같은 장에 발자취 지도 `atlases[]`와 중복해서 등록할 수 없다. 전경이 없으면 기존 표시 방식을 유지한다. 전경 파일이나 설정을 읽지 못하면 로그에 원인을 남기고 방문한 장소의 연결도를 표시한다.

- `chapter`와 `sheets[]`를 지정한다. 같은 장의 모든 묶음은 하나의 좌표계에 그린다. `xAxis`·`yAxis`·`rise`는 가로 한 칸, 세로 한 칸, 높이 한 단계에 해당하는 화면 이동량이다. 좌표는 확대 전 그림 기준의 픽셀 쌍이다.
- `layers[]`는 그리는 순서다. `map`은 `places[].maps`의 대표 좌표 하나, `image`는 UI 폴더 기준의 투명 PNG 경로다. `offset`은 왼쪽 위, `label`은 이름표 중심이다. `pin`은 야외에서는 지면 높이 0인 원점, 실내에서는 건물 위치다. 같은 집의 여러 층을 합쳐 한 장을 지정하고 그 장의 모든 장소를 한 번씩 포함한다.
- 실내 그림에 `district: [맵 X, 맵 Y]`를 지정하면 같은 장의 해당 야외 구역에 진입할 때 건물과 이름을 함께 공개한다. `district`를 생략한 장소는 도착한 기록이 있어야 표시한다. 소속 관계로 실내 방문 기록을 만들거나 바깥 지형을 공개하지 않는다.
- 챕터 지도에서는 현재 칸에 점을 고정하고 위쪽에 화살표를 그린다. `panorama.presentation.arrowColor`는 화살표 색이다. 1장은 빨간색 `#F23535`를 쓰고, 이 항목을 생략한 지도는 `pinColor`를 따른다. [지도 스타일](../resources/sources/chapter1/map_style.json)의 `style.current.bobHeight`는 수직 진폭(기본 5px), `bobPeriod`는 왕복 시간(기본 1.3초)이다. 지명은 화살표가 움직이는 전체 공간을 비켜 배치한다.
- `chapterScale`은 방문지 수에 상관없이 유지하는 배율이다. `margin`은 여백, `panSpeed`는 키보드 이동 속도다. 실내는 `singleWindow` 안에 `houseScale` 이내로 건물과 이름만 표시한다. 창 크기를 생략하면 `window`를 쓴다.
- `icons.indoor`·`icons.chapter`·`icons.world`는 실내·야외·월드맵 아이콘이다. `tabWidth`·`iconSize`·`houseLabelSize`로 버튼 너비, 아이콘 크기, 집 이름의 글자 크기를 지정한다. `backgroundTop`·`backgroundBottom`, `indoorTop`·`indoorBottom`은 배경색, `plate`·`trim`은 이름표 색이다. `pinColor`는 표식 색, `pinRadius`와 `worldPinRadius`는 각각 챕터 지도와 월드맵 표식의 반지름이다.
- 1장은 [map_layers.py](../resources/sources/chapter1/map_layers.py)가 실제 지형·고도·건물 배치에서 흰여우 마을과 뒷산을 같은 `unit`으로 투영한다. 별바라기 언덕 동쪽과 첫 오르막 서쪽의 경계를 맞춘다. [BakeMap.ps1](../resources/sources/chapter1/BakeMap.ps1)이 야외 11곳과 건물 10채를 [각각 저장한다](../resources/ui/maps/chapter1/). 구역의 길과 현관 계단은 지형에 포함하고 건물 외관은 실내 화면에서도 사용한다.
- 프로젝트 루트에서 `python -B resources/sources/chapter1/install.py --map-only`를 실행하면 설치된 필드를 기준으로 지도와 한·영 문구를 갱신한다. Windows용 PowerShell 7이 필요하다. 1장 전체 설치에도 같은 생성 절차가 포함된다. [동작 및 측정 방법](code.md#전경-지도-검증)

### 월드맵

[ui/map.json](../resources/ui/map.json)의 `worldMap`은 모든 장이 공유하는 배경과 장소별 표식을 지정한다. [전경 지도](#전경-지도)가 있는 장에서 사용한다.

- `image`는 UI 폴더 기준 그림 경로다. 화면 가운데에 원래 비율로 그림 전체를 맞춘다. 글자와 표식은 게임에서 그린다.
- `places[]`에 장소별로 `label`, `at`, `chapter`를 지정한다. `label`은 고유한 번역 키다. `at`는 그림 왼쪽 위를 `[0, 0]`, 오른쪽 아래를 `[1, 1]`로 하는 가로·세로 비율이다. `color`에는 표식 색상이나 UI 색상 키를 쓴다. 생략하면 전경 지도의 `pinColor`를 쓴다. 이전 형식의 `chapters[]`도 읽을 수 있다.
- `chapter`는 방문을 판정할 양의 장 번호다. 해당 장에서 맵 하나에 도착하면 표식을 공개한다. 같은 장에 여러 장소가 있으면 각각 `maps`에 도착지 좌표 목록을 지정한다. 예를 들어 `"maps": [[3, 2], [4, 2]]`는 그 장의 두 맵 중 한 곳에 도착해야 한다. 좌표는 [저장 기록](#저장-파일-형식)의 맵 좌표와 같다.
- `chapter`가 `null`이면 위치만 보관하고 표식을 숨긴다. 왕도는 방문 시점이 정해진 뒤 `chapter`와 필요한 경우 `maps`를 지정한다. 마법 도시와 왕도는 서로 다른 장소다.
- [제작 원본](../resources/sources/chapter1/map_style.json)에 흰여우 마을, 산자락 마을(가칭), 마법 도시, 왕도를 둔다. [설치 스크립트](../resources/sources/chapter1/install.py)의 `setup_map()`에서 [한국어](../resources/locales/ko/ui.json)와 [영어](../resources/locales/en/ui.json) 이름을 제공한다.
- 공개된 표식이 없으면 지구본을 숨긴다. 월드맵 설정이나 그림을 읽을 수 없으면 원인을 로그에 남기고 실내와 챕터 지도를 유지한다.
- 1장 배경 교체 시 [원본 PNG](../resources/sources/chapter1/world_map.png)를 교체하고 필요한 경우 [map_style.json](../resources/sources/chapter1/map_style.json)의 `at`를 옮긴다. 프로젝트 루트에서 `python -B resources/sources/chapter1/install.py --map-only`를 실행하면 [게임용 그림](../resources/ui/maps/world_map.png)과 위치 설정을 함께 설치한다.

### 새로시작 오프닝

- 시작 챕터의 `maps/world/chapterN/opening.json`은 선택 사항이다. `version`은 1이며 `image`는 첫 그림, `chapterKey`와 `titleKey`는 장 번호와 장 제목의 번역 키다. 모든 파일 경로는 해당 챕터 폴더 기준이며 상위 경로는 허용하지 않는다.
- 시간은 새로시작을 누른 순간부터 초 단위로 센다. `fadeSeconds`는 첫 그림이 완전히 밝아지는 시점, `cardAt`은 장 제목을 띄우기 시작하는 시점, `revealAt`은 다음 그림을 여는 시점, `duration`은 첫 사건으로 넘어가는 시점이다. 앞에서부터 양수로 오름차순을 지킨다.
- `cardFadeInSeconds`와 `cardFadeOutSeconds`는 장 제목이 나타나고 사라지는 데 걸리는 시간이다. 두 값은 양수이고 합이 `revealAt - cardAt` 이하여야 한다. 남은 시간 동안 제목을 선명하게 유지한다. 생략하면 각각 전체 제목 구간의 28%, 21%를 쓴다.
- `nextImage`는 첫 대사 직전에 보여 줄 그림이다. `effect`는 첫 그림에 적용하는 프래그먼트 셰이더로 `texture`와 `seconds`를 받고 정점 색의 알파를 유지한다. `soundtrack`은 도입부 전체에 쓰는 곡으로 [배경음악의 사용 여부와 음량](code.md#사건과-저장)을 따른다. 셋 모두 생략할 수 있다. 효과를 쓸 수 없으면 원화를 그대로 보여 준다.
- 1장은 `resources/sources/chapter1/opening.json`에서 00과 01을 연결한다. 1초에 밤 장면이 완전히 보인다. 5.9초부터 0.6초 동안 장 제목이 나타나고 1.1초간 유지된다. 7.6초부터 3초간 페이드아웃한 뒤 10.6초에 01이 밝아지기 시작한다. 11.8초에 첫 대사를 띄운다. `opening.frag`의 좌표는 1672×941 원화 기준이다. 00에는 밤하늘의 고정된 별만 그린다. 2.84초부터 5.48초까지 셰이더가 별똥별과 꼬리를 그린다. `opening.wav`는 그대로 설치한다. 음향을 바꿀 때만 NumPy가 설치된 환경에서 `python -B resources/sources/chapter1/opening_audio.py`로 다시 만든다. 오프닝 원본과 번역은 `python -B resources/sources/chapter1/install.py --story-only`로 설치한다.

### 시작 화면

- `ui/title.png`와 필드 메뉴가 있으면 타이틀을 연다. 배경이 없으면 필드에서 시작하고 `title_scene.json`이 없으면 정지 배경을 쓴다. 정지 배경에도 메뉴 설정을 적용하려면 `title_scene.json`에서 `animated`를 `false`로 지정한다.
- `title_scene.json`의 선택 항목 `style`은 1768×1000 좌표를 사용한다. `logoCenter`, `logoSize`, `buttonOrigin`, `buttonSize`는 두 숫자의 배열이며 순서대로 로고 중심·최대 크기·첫 버튼 좌상단·버튼 크기다. `buttonStep`은 버튼 사이의 세로 이동량이며 버튼 높이 이상이어야 한다. 네 버튼이 모두 화면에 들어와야 한다.
- `style`의 `fontSize`, `showStars`, `selectedStar`, `shadow`, `logoText`, `logoOutline`은 버튼 글자 크기, 버튼 별 장식 표시, 선택 별 색, 그림자, 대체 로고 글자와 테두리 색이다. `normal`과 `selected`에서 `top/bottom/edge/inset/accent/text`로 위쪽·아래쪽·테두리·안쪽 선·장식·문자 색을 지정한다. 기본 배치는 1장과 같다.
- 1장 [타이틀 원화](../resources/sources/chapter1/title_source.png)는 [1번 안](#일러스트-화풍)을 따른다. 루나는 화면 오른쪽에서 검지 끝에 닿은 별을 바라본다. 머리끝과 리본, 망토가 바람에 흔들린다. [기본 화면](../resources/references/soft_anime_01/applied/title.png) · [눈을 반쯤 감은 순간](../resources/references/soft_anime_01/applied/title_half.png) · [눈을 감은 순간](../resources/references/soft_anime_01/applied/title_blink.png)
- 1장에서는 1672×941 크기의 원화를 정지 화면 `title.png`와 움직임을 적용하는 `title_actor.png`에 함께 쓴다. 같은 구도의 `title_blink_half.png`와 `title_blink_closed.png`에서 `blink.eyes`로 지정한 눈 부분만 덧그린다. 원화의 별에 반짝임과 입자가 맞도록 중심을 `[904, 252]`, 반지름을 49, 손끝 반사광 위치를 `[904, 279]`로 정한다. `bob`을 0으로 두어 별은 제자리에서 반짝인다.
- `title_logo_{code}.png`는 투명 PNG다. 한국어는 ‘별의 마녀 / 루나’, 영어는 ‘Luna, / the Star Witch’ 두 줄로 이름을 크게 쓴다. 해당 언어 로고가 없으면 `ui.title.name`을 그린다.
- `title_scene.json` 버전 1의 `periodSeconds`는 양수이며 기본 8초다. 1장은 한 주기에 별과 호흡이 두 번 반복된다. `star.enabled`를 끄거나 `star`를 빼면 별·입자·반사광이 함께 사라진다. 켤 때는 `center/reflection/radius/bob`을 둔다.
- `wind`는 영역·고정점·끝점과 휘어짐을, `breathing`은 양 어깨·반경·상승량을 지정한다. `blink.eyes`에 눈 영역을 맞추고 `phases`(주기 비율)와 `starts`(초) 중 하나로 시점을 정한다. 1장은 20%·78.5% 지점에서 각각 0.19초간 깜빡인다.

## 캐릭터 제작

`sprites/{동작}/front.png`와 `back.png`는 투명 PNG다. 같은 크기의 프레임을 간격 없이 가로로 잇는다. 정지 한 장은 `frames: 1`, `fps: 0`으로 정의할 수 있다. 앞은 화면 왼쪽 아래, 뒤는 왼쪽 위를 향하고 수평 반전으로 네 방향을 맞춘다. 각 방향에 `image/frames/fps/loop`를 두고 `frameAnchors`를 쓰면 프레임 수와 맞춘다.

기준 프레임은 `character_info.json`의 128×128px이다. `cameraZoom`이 1이면 원본 한 프레임을 설계 화면에 1:1로 그린다. 시트 폭을 `frames`로 나눈 한 프레임의 폭과 시트 높이는 기준 크기의 동일한 양의 정수 배여야 한다. 현재 소품을 포함한 캐릭터 정의 22종은 모두 기준 크기를 쓴다. 루나·나루의 한 방향 대기 시트는 14464×128px, 4프레임 시트는 512×128px다. `anchor`, `frameAnchors`, `collisionRadius`, 상태창 크롭은 128×128 기준 픽셀로 적는다.

| 1장 인물 | 외형과 장비 |
|---|---|
| 루나 `00000001` | [은백색 단발과 와인색 리본, 금색 별핀](../resources/references/luna_crimson/approved.png), 루비색 눈, 진홍색 망토, 닫힌 갈색 옆가방 |
| 나루 `00000121` | 끝이 바깥으로 뻗친 흰 단발, 위로 말린 머리카락, 호박색 눈, 주황색 매듭 장식, 청록 망토, 갈색 백팩 하나 |

루나와 나루는 작은 흰여우 귀와 꼬리 하나가 있다. 필드 대기 키는 두 사람 모두 귀 끝부터 부츠 밑까지 102픽셀이다. [시작 능력치](../resources/battles/balance.md#기본-능력치와-배분) · [직업과 기술](../resources/battles/balance.md#루나와-나루의-직업)

루나는 [필드 대기와 걷기](../resources/references/soft_anime_01/pearl/motion.gif)에서 빈손이다. 전투가 시작되면 [지팡이 소환](../resources/references/luna_128/ribbon_staff.gif)을 한 번 재생한다. 불빛이 장착한 지팡이로 변하고 루나는 지팡이를 두 손으로 잡는다. 전투 대기(`battle_idle`), 이동(`battle_walk`), 피격(`battle_hurt`) 중에도 지팡이를 유지한다. 짧은 은백색 머리와 금색 네 갈래 별핀을 유지한다.

나루는 필드에서 빈손으로 다니고 전투 중에는 초록색 한손 지팡이를 든다. [원본과 시트 제작 스크립트](../resources/sources/chapter1/characters/00000121/sources/summon/Pack.ps1)는 각 동작의 손 위치를 기준으로 소환·대기·이동·피격 시트를 만든다. 실행하면 제작용 `sprites` 폴더가 갱신된다. 게임에 반영할 때는 이 네 폴더를 `resources/characters/00000121/sprites/`에도 복사한다.

**장비 외형**　[캐릭터 설정](../resources/characters/00000001/character.json)의 각 방향별 동작에 선택 항목 `equipment`를 둘 수 있다. 각 항목의 `item`은 [장비 ID](#소지품과-장비), `image`는 해당 캐릭터 폴더 기준의 투명 PNG다. 원본과 픽셀 크기, 프레임 수, 순서가 같아야 한다. 한 방향의 한 동작에 같은 장비를 두 번 등록할 수 없다. 착용한 항목만 배열 순서로 합성한다. `tint: true`는 원래 투명도를 유지한 채 색만 바꾼다. 기본값은 `false`로, 무기처럼 기존 실루엣을 벗어나는 부분도 표시한다. 레이어가 없거나 해당 장비를 해제하면 기본 그림이 보인다.

1장에서는 루나에게만 적용한다. [시범 장비](../resources/sources/chapter1/equipment_samples.json)는 푸른별 로브, 은방울꽃 드레스, 초승달 지팡이다. 두 의상은 필드·전투 캐릭터와 소지품 전신화, 대화 초상화, 초상화를 사용하는 전투 인물창에 반영한다. 지팡이는 전투 중 무기를 드는 동작에만 적용한다. 기존 견습 장비와 능력치가 같다. 새 게임의 가방에 한 개씩 지급한다. 기존 저장을 불러온 경우에도 [꿀단지 잡화점](#잡화점) 구매 목록 첫 페이지에서 세 가지 모두 0G에 구입할 수 있다. 나루와 이야기 삽화는 기존 그림을 유지한다.

### 장비별 전신화와 대화 초상화

[캐릭터 설정](../resources/characters/00000001/character.json)의 선택 항목 `equipmentPortraits`는 배열이다. 각 항목에 장비 ID인 `item`과 캐릭터 폴더 기준 PNG 경로인 `inventory` 또는 `dialogue`를 넣는다. 하나 이상의 그림이 필요하다. 착용한 항목이 여러 개면 배열에서 먼저 일치하는 한 항목을 사용한다. 지정하지 않은 그림과 해당 장비를 벗었을 때의 그림은 기존 UI 설정을 따른다.

- `inventory`는 해당 동료가 소지품 화면에서 선택됐을 때 보이는 투명 전신화다.
- `dialogue`는 화자의 이름 키가 캐릭터의 `name`과 같을 때 사용하는 상반신 그림이다. 표정 지정이 없는 대사와 전투 인물창에서는 이 그림을 그대로 사용한다.
- `expressionHeight`를 지정하면 [표정 프레임](#표정과-대사-연출)의 위쪽과 의상 그림의 아래쪽을 이어서 그린다. 의상 그림의 맨 위에서부터 센 픽셀 수로, 1 이상이고 전체 높이보다 작아야 한다. 표정 프레임의 크기가 다르면 같은 비율로 자른다. 이 항목을 생략하면 상반신 전체가 교체된다.

1장은 [푸른별 로브](../resources/characters/00000001/equipment/sapphire_robe/inventory.png)와 [은방울꽃 드레스](../resources/characters/00000001/equipment/lily_dress/inventory.png)에 660×1024 전신화, 477×477 상반신 그림을 각각 한 장씩 쓴다. 상반신의 위쪽 314행을 기존 표정에서 가져온다. 표정 미지정 시에는 평온한 얼굴을 쓴다. [원화와 정렬값](../resources/sources/chapter1/portraits/outfits/)을 변경한 뒤 프로젝트 루트에서 `node resources/sources/chapter1/BakeEquipmentPortraits.cjs`를 실행한다. FFmpeg는 PATH 또는 `FFMPEG`에 지정한다. `tmp/portrait-preview/<장비 ID>/`의 두 PNG를 확인한 뒤 캐릭터의 같은 장비 폴더에 설치한다.

[소지품 전후](../resources/references/portraits/luna_equipment/inventory-comparison.png) · [대화 전후](../resources/references/portraits/luna_equipment/dialogue-comparison.png) · [전체 표정](../resources/references/portraits/luna_equipment/expressions.png) · [제작 기록](../resources/references/portraits/luna_equipment/portraits.imagegen.json)

### 동작별 장비 시트 제작

[장비 시트 제작](../resources/sources/chapter1/BakeLunaEquipment.cjs)은 [기본 장비 캡처](code.md#변경-후-검증) 뒤 프로젝트 루트에서 `node resources/sources/chapter1/BakeLunaEquipment.cjs`로 실행한다. FFmpeg를 PATH 또는 `FFMPEG`로 지정한다. `tmp/equipment-preview/0/`의 기본색 시트와 내려치기의 손잡이 궤적을 사용한다. `tmp/equipment-layers/`의 장비별 폴더를 확인하고 [캐릭터 장비 폴더](../resources/characters/00000001/equipment/)에 반영한다. 새 아이콘은 [도안](../resources/sources/chapter1/inventory_icons.json)을 사용하며 생성한 `gear.png`는 [1장 원본](../resources/sources/chapter1/gear.png)과 [소지품 시트](../resources/ui/icons/gear.png)에 함께 반영한다. [필드 비교](../resources/references/field/luna_equipment/luna-field.gif) · [전투 비교](../resources/references/field/luna_equipment/luna-battle.gif)

[은방울꽃 드레스 제작](../resources/sources/chapter1/BakeLunaDress.cjs)은 장비 시트를 만든 뒤 같은 루트에서 `node resources/sources/chapter1/BakeLunaDress.cjs`로 실행한다. 기본 동작의 허리·손 위치에 맞춰 소매, 꽃잎 모양 치마, 등 리본을 그리고 꼬리와 지팡이가 앞에 오는 부분은 비워 둔다. [내려치기](../resources/sources/chapter1/BakeLunaOverhead.cjs)의 팔꿈치와 손잡이 좌표를 공유한다. `tmp/equipment-layers/lily_dress/`의 앞뒤 18개 PNG를 [드레스 폴더](../resources/characters/00000001/equipment/lily_dress/)에 설치한다. [루나의 동작 설정](../resources/characters/00000001/character.json)에서 `lily_dress`는 지팡이보다 먼저 합성하며 `tint`를 생략한다. 게임 실행 중에는 제작 도구를 사용하지 않는다.

[필드 의상 비교](../resources/references/field/luna_dress/luna-field.gif) · [전투 의상 비교](../resources/references/field/luna_dress/luna-battle.gif) · [장비 선택](../resources/references/field/luna_dress/inventory_outfit.png) · [불러온 직후](../resources/references/field/luna_dress/outfit_restored.png)

[시전 동작 제작](../resources/sources/chapter1/BakeStaffStrikes.ps1) 시 `-LunaCast`는 [루나](../resources/sources/chapter1/BakeLunaCast.hpp), `-NaruCast`는 [나루](../resources/sources/chapter1/BakeNaruCast.hpp)의 `sprites/battle_cast`만 다시 만든다. `-Cast`는 두 사람의 시트를 모두 다시 만든다. 나루는 1장 제작 원본도 함께 갱신한다. 두 캐릭터 모두 주문 종류에 관계없이 각자의 시전 동작을 공유한다. 투사체는 `sourceHeight`로 출발 높이를 정하고, 대상에게 바로 나타나는 마법은 `at: "target"`과 `targetHeight`로 표시 위치를 정한다.

루나의 양손 내려치기는 [BakeLunaOverhead.cjs](../resources/sources/chapter1/BakeLunaOverhead.cjs)와 [앞뒤 원본](../resources/characters/00000001/sources/overhead_body.png)을 사용한다. 원본에는 전투 색상이 이미 적용되어 있다. 프로젝트 루트에서 `node resources/sources/chapter1/BakeLunaOverhead.cjs tmp/luna-overhead`를 실행한다. FFmpeg가 PATH에 없으면 마지막 인수로 실행 파일 경로를 지정한다. [캐릭터 설정](../resources/characters/00000001/character.json)의 프레임별 기준점을 사용하므로 시트와 설정을 함께 확인한다. 검토한 `overhead_front.png`와 `overhead_back.png`를 [루나의 근접 공격 폴더](../resources/characters/00000001/sprites/battle_basic_melee/)에 넣는다.

나루의 오른쪽 귀에서 왼팔 쪽으로 베는 한손 공격은 [BakeNaruSweep.cjs](../resources/sources/chapter1/BakeNaruSweep.cjs)로 만든다. 프로젝트 루트에서 `node resources/sources/chapter1/BakeNaruSweep.cjs tmp/naru-sweep`를 실행한다. `sweep_front.png`와 `sweep_back.png`는 [전투용](../resources/characters/00000121/sprites/battle_basic_melee/)과 [제작용](../resources/sources/chapter1/characters/00000121/sprites/battle_basic_melee/)에 함께 넣고, 양쪽 캐릭터 설정의 `battle_basic_melee`에 `sweep.json`의 프레임 수와 기준점을 사용한다.

일반 공격의 명중 효과는 `node resources/sources/chapter1/BakeBasicImpact.cjs tmp/basic-impact`로 만든다. [생성 코드](../resources/sources/chapter1/BakeBasicImpact.cjs)가 내보낸 `effect.json`, `glow.png`, `impact.png` 세 파일을 [공통 명중 효과 폴더](../resources/battles/effects/basic_impact/)에 넣는다. 두 명령 모두 마지막 인수로 FFmpeg 경로를 지정할 수 있다. 무기 궤적은 캐릭터 시트에 들어 있으며 명중 효과는 대상 위치에서 0.30초 동안 재생한다.

[초기 제작 원화](../resources/characters/00000001/sources/)와 [생성 기록](../resources/characters/00000001/sources/luna_128.imagegen.json)을 참고한다. [초기 설치본](../resources/backup/chapter1-20261225-015742/characters/00000001/)에는 `character.json`, 앞뒤 시트 8장, 미리보기 1장이 들어 있다.

### 루나와 나루의 필드 B안

[필드의 앞뒤 모습](../resources/references/soft_anime_01/field_look_b/poses.png)은 두 사람의 대화 일러스트를 기준으로 한다. 루나는 별핀과 와인색 리본, 나루는 주황색 매듭과 위로 말린 머리카락으로 구분한다. 루나는 가방을 앞에 메므로 [뒷모습](../resources/references/soft_anime_01/field_look_b/map_climb.png)에는 어깨에서 허리로 이어지는 사선 끈만 보인다. 나루의 등에는 갈색 백팩이 보인다. [소나무 숲](../resources/references/soft_anime_01/field_look_b/creek_entry.png) · [대화 중 앞뒤 모습](../resources/references/soft_anime_01/field_look_b/visual_ripple.png) · [제작 기록](../resources/references/soft_anime_01/field_look_b/installed.imagegen.json)

[Pack.ps1](../resources/sources/chapter1/field_look_b/Pack.ps1)의 `-OutputDirectory`에 새 폴더를 지정한다. [FieldAtlas.cs](../resources/sources/chapter1/field_look_b/FieldAtlas.cs)는 대기용 몸체의 앞면은 `frontBase.png`, 뒷면은 루나의 경우 `backStrapBase.png`, 나루는 `backBase.png`에서 가져온다. `half.png`와 `closed.png`는 눈을 깜빡일 때 사용한다. 걷기는 `walkFront.png`와 `walkBack.png`에서 꼬리와 루나의 등 부분에 각각 `walkFrontBase.png`와 `walkBackBase.png`의 해당 부분을 덧댄 뒤 꼬리를 합친다.

결과물에서 `00000001`과 `00000121`의 `sprites/idle`과 `sprites/walk`를 `resources/characters/`의 같은 경로에 설치한다. 나루는 `resources/sources/chapter1/characters/00000121/`에도 같은 시트와 `character.json`을 유지한다. 대기 시트의 발 기준점은 `[70, 124]`, 걷기는 `[64, 120]`이다. 눈 영역과 재생 간격은 아래 눈 깜빡임 표를 따른다.

루나의 전투 눈매는 [이전 눈매 B안](../resources/references/luna_crimson/field_eyes_preview.png)을 유지한다. [이전 필드 눈매 제작 기록](../resources/references/luna_crimson/field_eyes_b/installed.imagegen.json)

### 그림별 색상 설정

[색상표](../resources/config/art_palettes.json)는 선택 설정이다. 파일을 생략하면 모든 그림에 원래 색을 쓴다. [채택 시안](../resources/references/luna_crimson/approved.png) · [제작 기록](../resources/references/luna_crimson/luna_crimson.imagegen.json) · [이전 타이틀](../resources/references/luna_crimson/title.png) · [이전 대화](../resources/references/luna_crimson/dialogue.png) · [전투](../resources/references/soft_anime_01/chapter1/creek_opening.png)

- `version`은 1이다. `ramps`에서 `hue`에 원본 색상각의 구간을 0~360도 안에서 지정한다. 경계 안쪽 5도에서는 원래 색과 섞는다. `chroma`는 RGB 최댓값과 최솟값의 차이가 이 수치보다 작은 색에 적용 강도를 낮추는 기준이다. 기본값은 24다.
- `stops`에는 [밝기, 빨강, 초록, 파랑]을 0~255 정수로 넣는다. 밝기는 RGB의 최댓값과 최솟값의 평균을 내림한 값이다. 첫 행은 0, 마지막은 255이며 사이 색은 선형 보간한다. `erase: true`를 쓸 때는 `stops`를 생략한다. 이 경우 선택한 색의 불투명도가 선택 강도에 비례해 줄어든다.
- `textures[].files`에는 게임이 읽는 경로를 `resources/` 기준으로 한 번씩 등록한다. `grid`는 윤곽 좌표의 기준 너비와 높이다. 가로 시트에서 `frameWidth`를 실제 프레임 폭으로 지정하면 칸마다 같은 영역을 반복한다.
- `regions`마다 `ramp`에 색상표 이름을 넣고 `polygon`에 [x1, y1, x2, y2, …] 순으로 꼭짓점을 넣는다. 윤곽을 생략하면 전체가 대상이다. 겹치면 뒤에 지정한 영역을 쓴다. 예를 들어 망토와 리본에는 진홍색을, 그 안의 눈동자와 수정에는 루비색을 쓴다. 배경이나 다른 인물과 색이 겹치는 삽화는 옷과 눈 등의 윤곽을 따로 지정한다. 구도가 바뀌면 윤곽을 검토하고 게임을 재실행한다.
- 선택 항목 `colorLayers`의 키는 원본 시트 경로, 값은 같은 크기의 색상 레이어 경로다. 둘 다 `resources/` 기준이다. 영역별 색상 처리 후 레이어의 불투명도에 따라 RGB를 섞는다. 원본의 투명도와 프레임 위치는 유지한다.
- 타이틀과 눈 깜빡임, 두 사람의 기본 초상화와 표정 시트, 소지품 전신화, 1장 삽화는 원화의 색을 그대로 쓴다. 루나의 전투 시트에는 진홍색과 루비색을 적용한다. 두 사람의 [필드](../resources/references/soft_anime_01/pearl/field.png)와 [전투](../resources/references/soft_anime_01/pearl/battle.png)에서 꼬리에 C안의 색을 입히고 걷기 윤곽선은 같은 인물과 방향의 대기 프레임에서 가져온다.

[나루의 눈과 윤곽](../resources/sources/chapter1/NaruInk.cjs)은 필드 대기·걷기와 전투 소환·대기·이동·시전·피격의 색상 레이어, 사선 베기 제작에 함께 사용한다. 필드 정면의 눈은 전투와 같은 색을 쓰되 얼굴 비율과 걸음별 높이에 맞춰 그린다. 눈을 감거나 반쯤 감은 프레임은 원래 표정을 유지한다. 두 사람의 기본 공격 시트에는 이미 꼬리와 윤곽 색이 적용돼 있으므로 색상 레이어를 덧씌우지 않는다.

시트를 교체하면 프로젝트 루트에서 `node resources/sources/chapter1/BakeFur.cjs 새폴더`로 [색상 레이어](../resources/config/pearl/)를 다시 만든다. FFmpeg 실행 파일 경로는 두 번째 인자로 지정할 수 있다. [생성 코드](../resources/sources/chapter1/BakeFur.cjs)가 만든 `config/pearl/`을 `resources/config/pearl/`에 두고 `colorLayers.json`의 항목을 `art_palettes.json`의 `colorLayers`에 반영한다. [C안 제작 기록](../resources/references/soft_anime_01/pearl/installed.imagegen.json)

[전투 원화](../resources/characters/00000001/sources/ribbon_staff/)와 [제작 기록](../resources/references/luna_hairpins/ribbon_staff.imagegen.json)을 함께 관리한다. [Pack.ps1](../resources/characters/00000001/sources/ribbon_staff/Pack.ps1)의 `-OutputDirectory`에 새 폴더를 지정하면 전투 시트 8장과 미리보기가 만들어진다. 전투용으로 보관한 [이전 필드 시트](../resources/characters/00000001/sources/ribbon_staff/field_reference/)에서 B안의 눈을 가져와 소환·대기·이동·피격 시트를 만든다. 그다음 [BakeStaffStrikes.ps1](../resources/sources/chapter1/BakeStaffStrikes.ps1)을 `-LunaCast`로 실행해 주문 시전을 만들고 위의 양손 내려치기 제작 절차로 근접 공격을 만든다. 정면에서 눈을 뜬 50프레임에만 B안을 적용했다. 눈을 감는 동작과 뒷모습은 유지한다. 전투 이동은 [꼬리 레이어](../resources/characters/00000001/sources/gold_pins/luna_tail_idle_128.png)의 0번과 11번을 번갈아 쓴다. [현재 전투 화면](../resources/references/soft_anime_01/chapter1/creek_opening.png)과 [이전 동작 미리보기](../resources/references/luna_128/ribbon_staff_slow.gif)를 참고한다.

**주민과 몬스터의 윤곽**

[루나·나루와 같은 배율](../resources/references/soft_anime_01/actor_ink/field.png)에서 실루엣과 옷이 겹치는 부분이 읽히도록 가장자리 안쪽 약 1px에 소재별 그림자색을 쓴다. 산늑대는 짙은 보라색, 물슬라임은 청색을 쓰고 위쪽 반사광은 밝게 남긴다. 낚시꾼은 낚싯줄과 찌가 뭉치지 않도록 낚시 동작에만 보정 강도를 0.18로 낮춘다. [실제 게임 전후](../resources/references/soft_anime_01/actor_ink/in-game.png) · [정면](../resources/references/soft_anime_01/actor_ink/comparison.png) · [뒷면](../resources/references/soft_anime_01/actor_ink/back.png) · [이동과 전투](../resources/references/soft_anime_01/actor_ink/movement.png) · [기존 주민과 훈련용 몬스터](../resources/references/soft_anime_01/actor_ink/training.png)

[제작 설정](../resources/sources/chapter1/actor_ink.json)의 `groups`에서 캐릭터 ID와 색상표를 연결한다. `palettes`는 그늘색·햇빛을 받은 색·원래 색의 반영 비율·내부 명암 강도, `strength`는 특정 시트의 보정 강도를 정한다. [제작 도구](../resources/sources/chapter1/BakeActorInk.cjs)는 등록된 인물의 모든 동작과 방향을 읽고, 다리와 숲의 물슬라임처럼 같은 파일을 쓰는 경우 레이어를 한 번만 만든다.

시트나 제작 설정을 바꾼 뒤 Node.js와 `pngjs` 7을 준비하고 프로젝트 루트에서 `node resources/sources/chapter1/BakeActorInk.cjs 새폴더`를 실행한다. 결과의 `config/ink/`를 [게임용 색상 레이어](../resources/config/ink/)에 복사하고 `colorLayers.json` 항목을 [색상표](../resources/config/art_palettes.json)의 `colorLayers`에 병합한다. 다른 레이어는 유지한다. 1장 기준 주민 13종과 몬스터 4종의 시트 76개, 301프레임에서 원본 크기와 투명도, 동작별 기준점이 유지되는지 확인한다.

<details>
<summary>이전 A안 스프라이트 제작 자료</summary>

[복원 직전의 A안](../resources/backup/chapter1-20261225-110208/characters/00000001/)에는 교체한 파일 10개가 있다. A안 전용 [소환 시트](../resources/backup/chapter1-20261225-110834/characters/00000001/sprites/battle_enter/)와 [전투 이동 시트](../resources/backup/chapter1-20261225-110834/characters/00000001/sprites/battle_walk/)는 따로 백업했다.

A안 루나의 기본 장비는 [01번 푸른 수정 지팡이](../resources/references/luna_hairpins/01_crystal_staff.png)다. 짙은 남색 자루에 별도 손잡이나 감은 천을 두지 않는다. 작은 하늘색 수정 아래와 자루 맨 아래만 은색으로 마감한다. [필드와 전투 동작](../resources/references/luna_hairpins/field_summon.gif)처럼 실내와 야외에서는 빈손으로 다닌다. 전투가 시작되면 손에 모인 푸른 빛이 지팡이로 변하고, 루나가 두 손으로 비스듬히 겨눈다. 망토의 별무늬와 금색 마름모 장식은 유지한다. 나루는 기본형에서 손을 비운다.

[나루와 루나의 필드 모습](../resources/references/luna_hairpins/field.png)처럼 루나의 귀와 머리 가장자리에는 옅은 연보라색을 쓰고 망토는 차분한 남색으로 그린다. 검은 윤곽선은 생략한다. 머리끝과 흰 꼬리 사이에 남색 망토가 보이도록 한다. 두 사람의 필드 대기 키는 귀 끝부터 부츠 밑까지 각각 102픽셀이다.

루나의 [게임용 원화](../resources/characters/00000001/sources/gold_pins)에서 필드 대기는 [A안](../resources/references/luna_hairpins/untied_hair.imagegen.json)의 첫 열을 옮긴 `luna_idle_bob_128.png`, 걷기는 `luna_field_bob_128.png`를 쓰고, 눈 깜빡임(`luna_blink_soft_128.png`)과 지팡이 도입 전의 꼬리 동작(`luna_tail_idle_128.png`)을 따로 합성한다. 걷는 동안 꼬리는 0번과 11번을 번갈아 쓴다. 전투 소환(`luna_battle_enter_bob_128.png`), 대기·피격(`luna_battle_bob_128.png`), 이동(`luna_battle_walk_bob_128.png`) 원화에는 꼬리가 포함된다. 나루와 다른 캐릭터·오브젝트·지면의 원화 및 생성 설정은 `sampleImages/world2x/`에 둔다. `danbi_*`는 이전 제작 자료다. [A안 동작 시트](../resources/backup/chapter1-20261225-110208/characters/00000001/previews/luna_128.png)에서 여섯 동작의 앞뒤 크기·색·발 위치와 반전 방향을 확인한다.

[루나 생성 기록](../resources/references/luna_hairpins/c_curl.imagegen.json), [걷기 보정 기록](../resources/references/luna_hairpins/walk.imagegen.json), [나루와의 걷기 비교](../resources/references/luna_hairpins/walk_luna_naru.gif), [동작 시트 생성 스크립트](../resources/characters/00000001/sources/gold_pins/Pack.ps1)를 함께 보관한다. Windows용 PowerShell 7.4 이상에서 스크립트의 `-OutputDirectory` 인수로 새 폴더를 지정하면 설치본을 덮어쓰지 않고 12장과 미리보기를 만든다.

</details>

| 동작 | 프레임과 속도 | 발 앵커와 동작 기준 |
|---|---|---|
| 루나 `idle` | 113장, 14.4fps | (70, 124). 3초 대기 후 2회 왕복한다. 한 왕복은 2.5초다. |
| 나루 `idle` | 113장, 35fps | (70, 124). 2초 대기 후 3회 왕복한다. 한 왕복은 약 1.03초다. |
| `walk` | 4장, 8fps 반복 | (64, 120). 양발을 번갈아 내딛고 반대쪽 팔을 내민다. |
| `battle_summon` | 루나·나루 5장, 6fps 한 번 | (64, 120). 빈손 → 집중 → 불빛 → 지팡이 소환 → 잡기. 루나는 두 손, 나루는 한 손을 쓴다. |
| `battle_walk` (선택) | 4장, 8fps 반복 | (64, 120). 루나는 두 손, 나루는 한 손으로 지팡이를 잡고 걷는다. 전용 동작이 없는 방향에서는 일반 걷기를 쓴다. |
| `battle_idle` | 4장, 4fps 반복 | (64, 120). 발을 고정하고 가볍게 호흡한다. |
| `battle_cast` (선택) | 90장, 30fps 한 번 | (64, 120). 두 사람 모두 양발을 고정한다. 0.30~2.40초 동안 루나는 눈을 감고 처음의 비스듬한 지팡이 자세를 유지한다. 나루는 눈을 뜬 채 지팡이를 들어 올린다. 루나는 장착한 지팡이에 따라 붉은 수정이나 물빛 구슬이, 나루는 초록 보석이 밝아진다. |
| `battle_basic_melee` (선택) | 루나·나루 71장 120fps, 한 번 재생 | 근접 기본 공격과 반격은 두 사람 모두 `frameAnchors`를 따른다. 36번째 장에서 타격한다. 루나는 양손으로 내려치고 나루는 한손으로 사선으로 벤다. |
| `battle_attack` (선택) | 산늑대·물슬라임 14장, 25fps 한 번 | 두 몬스터의 기본 공격과 반격은 8번째 장(0.28초)에서 타격한다. 도약과 착지는 `frameAnchors`를 따르고 전투 칸은 그대로 유지한다. |
| `collapse` | 8장, 10fps 한 번 | (64, 120). [루나](../resources/characters/00000001/sprites/collapse/front.png)와 [나루](../resources/characters/00000121/sprites/collapse/front.png)는 전투에서 HP가 0이 되는 순간부터 쓰러지며 마지막 자세를 유지한다. 앞·뒤 두 방향을 준비한다. |
| `battle_hurt` | 4장, 10fps 한 번 | 기본 (64, 120). 산늑대와 물슬라임은 `frameAnchors`를 따른다. 움찔 → 최대 반동 → 중심 회복 → 대기 복귀를 담는다. 수치·효과·쓰러짐은 넣지 않는다. |

**산늑대와 물슬라임의 전투 동작**

[산늑대](../resources/characters/00000123/character.json)는 몸을 낮춘 뒤 앞발을 뻗으며 물어뜯는다. 맞으면 귀를 눕히고 눈을 감으며 뒤로 물러난다. [물슬라임](../resources/characters/00000124/character.json)은 몸을 압축한 뒤 뛰어올라 부딪힌다. 맞으면 납작해졌다가 물방울을 흩뿌리며 위로 튕긴다. 각 방향의 공격 첫 장과 마지막 장, 피격 마지막 장은 전투 대기 첫 장과 같다. 앞뒤 시트와 좌우 반전으로 네 방향을 표현한다.

[동작 설정](../resources/sources/chapter1/monster_actions.json)의 `channels` 순서대로 각 프레임의 값을 기록한다. [제작 도구](../resources/sources/chapter1/BakeMonsterActions.cjs)는 두 몬스터의 전투 대기 시트에서 부위별로 동작을 만들고 128×128 칸에 배치한다. Node.js와 `pngjs` 7을 준비하고 프로젝트 루트에서 `node resources/sources/chapter1/BakeMonsterActions.cjs 새폴더`를 실행한다. 결과의 `characters/`에서 두 몬스터의 `character.json`, `sprites/battle_attack/`, `sprites/battle_hurt/`를 [1장 원본](../resources/sources/chapter1/characters/)과 [게임용 캐릭터](../resources/characters/)에 같은 구조로 복사한다. 위의 ‘주민과 몬스터의 윤곽’ 절차로 색상 레이어를 다시 만든다.

비교 GIF는 명중 시점을 맞춰 위에 기존 동작, 아래에 전용 동작을 배치했다. [전투](../resources/references/soft_anime_01/monster_actions/duel.gif) · [앞모습](../resources/references/soft_anime_01/monster_actions/attacks.gif) · [앞모습 0.5배속](../resources/references/soft_anime_01/monster_actions/attacks-slow.gif) · [뒷모습](../resources/references/soft_anime_01/monster_actions/rear.gif)

**시전 발동 프레임**  `animations.battle_cast.front`와 `back`에 선택 항목 `releaseFrame`을 지정할 수 있다. 프레임 번호는 0부터 세며 허용값은 1 이상 `frames` 미만의 정수다. 지정한 방향은 `loop: false`와 양수 `fps`를 사용한다. [루나](../resources/characters/00000001/character.json)는 두 방향 모두 42번 프레임에서 발동한다. 파이어볼은 준비 1.10초와 시전 0.30초를 거쳐 1.40초에 발사된다. [나루](../resources/characters/00000121/character.json)는 양방향 모두 45번 프레임에서 발동한다. 치유의 손길은 준비 1.20초와 시전 0.30초를 거쳐 1.50초에 회복량을 반영한다. [시전 시간 계산](code.md#전투)

**전투 진입** — 진입 특성이 없으면 `battle_enter`를 사용한다. 흰여우는 `character.json`에서 `animations.battle_summon`의 `front`와 `back`에 각 방향의 `image`, `frames`, `fps`, `loop: false`를 지정한다. 한 번 재생하는 시간은 기본 속도에서 `frames / fps`초다. 해당 방향의 동작을 생략하면 `battle_idle`로 시작한다. 루나의 소환 동작 첫 장은 전투용으로 보관한 이전 대기 자세의 발을 전투 기준점에 맞춘 것이다.

**필드 대기 모션** — `character.json` 최상위의 선택 항목 `idlePlayback`은 모든 `idle` 방향에 적용한다. 각 방향은 `loop: true`와 양수 `fps`를 쓴다. `waitSeconds`는 대기 시간(초), `waitFrames`는 대기 중 한 번 재생할 구간, `motion`은 이어서 재생할 구간의 배열이다. 구간은 0부터 세어 양 끝을 포함한 `[첫 프레임, 마지막 프레임]`으로 적는다. 모든 구간은 시트 안에 있어야 하며 대기 시간은 `waitFrames`를 재생하기에 충분해야 한다.

**꼬리** — 두 사람 모두 `waitFrames: [0, 0]`으로 쉰다. 10~13번으로 움직이기 시작하고 14~49번과 50~85번으로 한 번씩 왕복한다. 나루는 50~85번을 한 번 더 재생한다. 86~92번으로 돌아온 뒤 다시 대기한다.

[기존 꼬리 시트](../resources/characters/00000001/sources/gold_pins/luna_tail_idle_128.png)의 113장을 대기 시트의 같은 번호에 붙인다. 원본 크기를 유지하고 앞모습은 몸 뒤에, 뒷모습은 허리 위에 그린다. 꼬리 위치는 프레임 왼쪽 위를 기준으로 루나 `(0, 0)`, 나루 `(1, 3)`이다. 걷기는 0번과 11번을 번갈아 쓰며 루나는 `(-6, -3)`과 `(-6, -5)`, 나루는 `(-5, 0)`과 `(-5, -1)`에 놓는다. [C안 대기·걷기](../resources/references/soft_anime_01/pearl/motion.gif) · [고화질 영상](../resources/references/soft_anime_01/pearl/motion.mp4)

**눈 깜빡임** — `animations.idle.front.blink`에서 앞모습의 눈을 지정한다. `rect`는 기준 프레임 안의 불투명한 영역 `[x, y, 너비, 높이]`다. 두 사람 모두 같은 시트의 0번에서 뜬 눈(`open`), 105번에서 반쯤 감은 눈(`half`), 104번에서 감은 눈(`closed`)을 가져온다. 모든 자세에서 눈 위치가 일치해야 한다.

| 인물 | 눈 영역 | 9초 주기 내 시작 시각(`starts`) | 한 번의 길이(`duration`) |
|---|---|---|---|
| 루나 | `[53, 55, 32, 10]` | 1.6초, 4.8초, 7.6초 | 0.20초 |
| 나루 | `[53, 55, 32, 10]` | 0.8초, 2.8초, 5.8초, 8.4초 | 0.16초 |

`periodSeconds`와 `duration`은 양수다. `starts`에는 한 주기 안에서 겹치지 않고 끝나는 시작 시각을 초 단위로 한 개 이상 오름차순으로 넣는다.

[앞 자세](../resources/characters/00000001/sources/danbi_idle_front_keys.png) · [뒤 자세](../resources/characters/00000001/sources/danbi_idle_back_keys.png) · [이전 꼬리 동작 참고](../resources/characters/00000001/previews/danbi_idle.gif)

마을 주민 시안은 128×128px 프레임에 최대 폭 112px, 높이 120px로 배치하고 위 여백을 6px로 둔다. 대기와 보행에서 발 높이가 일치하는지 확인한다.

## 물안개 나루 지역 지도

[2장 대본](../story/chapter2_story.md)의 작은 마물을 발견하는 대목까지 독립적으로 플레이할 수 있다. [실행 파일 바로가기](../resources/sources/chapter2/play.cmd)에서 새 게임을 선택한다. 1장의 기본 시작 설정과 별도로 `gameId=202`와 `saves/202/`를 사용한다. 1장 세이브 이전과 다음 장 자동 진입은 이 체험판의 범위 밖이다.

- [배치 원본](../resources/sources/chapter2/harbor.json)에 야외 크기, 8채의 건물, 동굴 2곳, 지형, 길과 발견 영역이 있다. 72×72 야외와 모래길, 건물 내부 9개 맵, 동굴을 합쳐 맵 13개다. 야외 지점 13곳, 실내 9곳, 동굴 2곳을 개별 기록한다.
- [지형 생성](../resources/sources/chapter2/landscape.py)은 물·길·경사·충돌을 대조하고 각 출입구와 상호작용 지점의 접근을 확인한다. [사건](../resources/sources/chapter2/tide.py), [지형과 소품](../resources/sources/chapter2/sprites.py), [꿈 장면 원본](../resources/sources/chapter2/dream.py)은 별도 관리한다.
- 루트에서 `python -B resources/sources/chapter2/install.py`를 실행한다. [설치기](../resources/sources/chapter2/install.py)는 공용 캐릭터와 1장 실내의 문 판정·계단 높이·가구를 이용해 [설치본](../resources/maps/world/chapter2/)과 프로필, 한영 번역을 만든다. 변경되는 기존 리소스만 백업한다. 실행 중에는 설치본을 읽는다.

나루의 파도 빵집과 꿀벌집은 기존 건물 126과 122를 쓴다. [배치 원본](../resources/sources/chapter2/harbor.json)의 `shopfronts`는 두 건물의 실내 맵, 부지 기준점, 문과 팻말의 클릭 영역, 출구를 지정한다. `roomObjects`에는 배경부터 `[오브젝트 번호, x, y]` 순서로 가구를 나열한다. [1장 상점](#잡화점)을 이전한 뒤에도 나루의 두 건물과 주민 자리는 유지된다.

지도 설정은 [프로필 지도 파일](../resources/ui/profiles/mist-ferry/map.json)을 따른다.

| 항목 | 의미 |
|---|---|
| `character_placements.json → traceFootsteps` | 장별 발자취 기록을 켠다. 기본은 꺼짐이다. |
| `atlases[].chapter`, `size` | 대상 장과 지도 좌표의 너비·높이. 한 장에 하나만 지정한다. |
| `sheets[].map`, `offset` | 야외 맵 좌표와 지역 지도상의 원점. 밟은 칸에만 점을 찍는다. |
| `sites[].map`, `area` | 지점이 속한 맵과 발견 구역 `[[왼쪽 X, 위 Y], [너비, 높이]]`. 왼쪽·위는 포함하고 오른쪽·아래는 제외한다. 구역을 생략하면 해당 맵에 실제로 진입한 순간 발견한다. |
| `sites[].at`, `label`, `indoor` | 종이 지도에서 표식이 놓일 좌표, 번역 키, 실내 표식 여부. 발견 구역과 표시 위치는 따로 지정한다. |
| `style` | `maxSpacing`은 칸 사이 최대 간격, `labelClearance.x`는 지명 최대 폭이다. `road`로 발자취 색과 지름을, `door.color`로 지명 배경을 정한다. |

[사건 파일](../resources/maps/world/chapter2/story.json)의 `scenes[].tiles`는 설정된 맵에서 `when`·`unless` 조건에 따라 원본 타일 ID를 교체할 ID에 대응시킨다. 원본 레이어에서 매번 다시 계산해 화면과 통행에 함께 반영한다. 나루는 꽃밭의 해 질 녘 사건이 끝나면 모래를 물로 교체하고, 같은 조건으로 귀환 경계도 닫는다. [검증 절차](code.md#지역-지도-검증)

## 1장 제작과 확인

**별의 마녀 루나 · 제1장 별을 주우러 가자!** [전체 이야기](../story/story.md) · [장면별 대본](../story/chapter1_story.md)

루나는 돌에서 풀린 금빛 실이 손에 닿은 뒤 불씨를 피울 수 없게 된다. 나루를 지키려는 순간 처음으로 황금색 별을 쏜다. 아래는 설치된 1장의 필수 진행 경로다.

| 사건 | 진행과 확인할 결과 |
|---|---|
| `wish` → `pack` | 샘물 언덕 집에서 루나 혼자 시작한다. 들꽃길 또는 빵집 광장을 지나 강가 나루터의 돌다리를 건넌다. 별바라기 언덕 파란 지붕 집에서 탁자 밑 꼬리를 조사한다. 첫 대사에 나루가 나타나며 합류와 지도 지급은 한 번뿐이다. |
| `pack` → `uphill` | 나루와 함께 별바라기 언덕 동쪽으로 나간다. 첫 오르막 → 연못 공터 → 솔숲 오르막을 지나 소나무 숲에 처음 들어갈 때 `uphill` 대화가 시작된다. |
| `creek` → `pine` → `ridge` | 물슬라임 둘을 물리치면 그을린 솔가지를 얻는다. `pine`이 자동으로 완료되고 소나무를 조사하지 않아도 동쪽 능선으로 갈 수 있다. `stone`에서 황금빛 돌을 조사할 때 대사가 재개된다. |
| `stone` → `wake` → `spark` | 두 사람이 돌을 지켜보는 사이 금빛 실 한 가닥이 루나의 손끝에 닿는다. 나루가 치료한 뒤 무늬가 사라진 돌을 손수건에 싸서 챙긴다. 돌을 챙기자마자 나루가 차를 권한다. 불꽃 주문에 실패한 루나가 입학시험을 걱정하자 나루는 스승께 여쭤보자고 한다. 늑대의 기척이 들리면 마지막 대사(`story.spark.22`)에 맞춰 루나가 나루보다 한 칸 앞으로 나선다. |
| `fall` | `spark`의 마지막 대사 직후 `auto`로 시작한다. 돌을 발견한 자리에서 산늑대 세 마리가 접근하면 같은 세 마리와 전투에 들어간다. 패배 후 재도전은 안내를 확인하면 시작한다. 서쪽 산길은 전투가 끝난 뒤 내려간다. |
| `descent` → `home` → `letter` → `sleep` | 하산 후 빵집 광장 스승의 집에서 등잔을 확인하고 소개장을 받는다. 샘물 언덕에 돌아오면 밤을 보내고 아침이 된다. `wake`와 `sleep`에서 두 사람의 HP·MP를 모두 회복한다. |
| `morning` → `road` | 다음 날 샘물 언덕에서 만나 강가 나루터 남쪽 길로 왕도를 향해 떠난다. 다음 목적지 ‘물안개 나루’를 표시하면 1장이 끝난다. |

- **뒷산으로 가는 길** — [첫 오르막](../resources/references/field/trail_lower.png)(`2_6.map`)은 0단에서 6단까지 올라간다. [연못 공터](../resources/references/field/trail_pond.png)(`2_5.map`)는 6단의 평지다. [솔숲 오르막](../resources/references/field/trail_upper.png)(`2_7.map`)은 6단에서 12단까지 올라 소나무 숲 서쪽으로 이어진다. 두 칸 폭의 흙길은 경계에서도 높이를 유지한다. [지형 원본](../resources/sources/chapter1/village.py)과 [왕복 연결](../resources/sources/chapter1/scenario.py)의 `mountain_links`를 함께 확인한다. 나루가 동행하지 않으면 언덕에서 “나루와 함께 가자…”가 나온다.
- **[하산과 복원](../resources/references/field/trail_descent.png)** — 소나무 숲에 돌아오면 옛 소나무에 들르지 않고 바로 하산한다. 이전 저장에 남은 `tea`는 `trigger: history`로 복원할 때만 읽는다. 새 진행에는 추가되지 않는다. 별바라기 언덕에 도착하면 `home`이 스승 방문 목표를 한 번 설정한다. 산길 세 맵의 [수첩 안내](../resources/sources/chapter1/directions.json)는 등산과 하산을 구별한다. 방향키와 끝 칸 클릭으로 오가는 여덟 경계 이동은 저장 이력에 남지 않는다. 지형과 경사를 처음 설치할 때는 전체 설치 명령을 쓴다.
- **개울 돌다리** — 소나무 숲의 개울은 맵 위아래 끝까지 이어진다. `world.py`의 `CREEK_SPAN`은 폭 한 칸인 돌다리의 두 칸 `[11, 14]`와 `[12, 14]`를 지정한다. 동서로만 열리는 타일 `00000601` 위에 [돌다리](../resources/sources/chapter1/objects/00000160/bridge.png)를 놓는다. [생성 기록](../resources/references/field/creek_bridge.imagegen.json)에 원화와 배율을 남긴다. 첫 칸에서 두 번째 칸을 지키는 [고정 물슬라임](../resources/characters/00000124/bridge.json)과 대사 없이 전투를 시작한다. `creek` 사건의 표시용 캐릭터 `00000137`은 물슬라임의 대기 그림만 공유한다. 전장 `ch1_creek`에서도 다리로만 건널 수 있다. 승리 후 다리를 자유롭게 왕복한다. 승패에 관계없이 전투 전후 대사는 없다.
- **다리 건너 공터** — [숲 배치](../resources/sources/chapter1/world.py)의 `FOREST_SLIMES`는 두 무리의 필드 인스턴스와 위치, 전투 인원수를 지정한다. [설치 스크립트](../resources/sources/chapter1/install.py)는 `--story-only`에서도 [배치 파일](../resources/maps/world/chapter1/character_placements.json)에 두 인스턴스를 갱신한다. `party[].count`에는 필드에 보이는 한 마리도 포함한다. `ch1_creek_bank`는 `[19, 9]`에서 시작하며 전투에 2마리가 나온다. `ch1_creek_grove`는 `[19, 18]`에서 시작하며 3마리가 나온다. [물슬라임 원본](../resources/sources/chapter1/characters/00000124/character.json)의 `move.radius`와 `aggro.radius`는 모두 5다. 배회 속도(`move.speed`)는 초당 1.6칸이다. 플레이어를 발견하면 0.5초간 멈춘 뒤 초당 2.4칸(`aggro.speed`)으로 추격한다. 다리 위에서는 배회 중인 두 마리의 발견 범위에 들어가지 않는다.
- [물슬라임 설정](../resources/characters/00000124/character.json)의 `isEnemy: true`는 접촉 전투를 켜고 `respawnOnMapReentry: true`는 맵 재진입 시 같은 자리에 다시 등장하게 한다. `battleRadius`는 필드 전투 반경을 지정하는 1 이상의 정수다. 물슬라임은 3칸을 사용한다. 생략하면 게임 공통 반경을 따른다.
- **능선 왕복** — 개울 전투와 `pine`이 끝나면 고목 옆 흙길이 숲 동쪽 끝 `[39, 10]`과 `[39, 11]`에서 능선 서쪽 `[0, 10]`과 `[0, 11]`로 이어진다. 위쪽 칸은 `ridge_again`, 아래쪽은 `ridge_again_lower`다. 길을 따라 걸으면 첫 진입 시 `ridge`가 자동으로 완료된다. 이름표와 별표는 표시하지 않는다. 오른쪽 아래로 난 흙길을 따라 갈림길을 지나면 물가의 두 바위 사이 `[26, 13]`에 황금빛 돌이 있다. 돌을 조사하면 `stone`에 이어 `wake`에서 별의 돌을 얻는다.
- **별의 돌 발견** — 능선 입장과 발견 전 재진입 때 소나무 숲의 음악 `trail`(90)을 이어 가고 환경음은 능선의 바람으로 바꾼다. 황금빛 돌을 조사해 `stone` 사건이 시작되면 `star`(62)로 전환한다. 발견 후 능선의 기본곡은 `star`(84)다. `wake`에서 무늬가 사라진 조약돌과 카메라 모두 발견 좌표를 사용한다. 황금빛 돌(`00000130`), 무늬가 사라진 돌(`00000132`), 빈자리(`00000138`)는 [같은 원본](../resources/sources/chapter1/characters/00000130/sprites/front.png)을 쓴다. 크기는 128×128px, 기준점은 [64, 80]이다. [그림별 색상 설정](#그림별-색상-설정)에서 금빛이 사라질 때 중앙의 돌을 회보라색으로 바꾸고 반짝임을 지운다. 돌을 챙기면 중앙만 흙색으로 바뀌고 [둘레 자갈과 흙자국](../resources/references/soft_anime_01/stone_pickup/hollow.png)은 그대로 남는다. 빈자리는 걸어서 지나갈 수 있다.
- 돌아갈 때는 산늑대전 전까지 `ridge_back`, 승리 후에는 `descent_again`을 사용한다. 아래쪽 칸은 각각 `_lower`를 붙인다. 산늑대전 승리 후 처음 숲에 돌아오면 `descent`가 자동으로 완료된다. 반복 이동은 진행 목표와 보상을 바꾸지 않는다.
- **주민과 선택 사건** — 마을 어귀의 버섯꾼과 들꽃길 아주머니는 자유롭게 만날 수 있다. 올라갈 때 연못 공터에는 당근이 없다. 소나무 숲을 지나 늑대전에서 승리한 뒤(`fall`) 별바라기 언덕에 돌아오기 전(`home`)까지 [연못 공터 서쪽](../resources/references/field/trail_carrot.png) `[0, 13]`에서 당근을 한 번 뽑을 수 있다. 먹으면 소모되고 안 먹으면 소지품에 남는다. 두 선택 모두 `carrot` 이력이 생기면 숨은 공터(`1_5.map`)와 맞닿은 서쪽 경계의 통행 가능한 모든 칸이 열린다. `glade_in`과 `glade_out`은 `wholeEdge`로 양방향 연결하고 행 번호를 유지한다. 0~15행 중 3행과 4행은 양쪽 나무 때문에 건널 수 없다. `home` 이후에는 양쪽 통로가 닫힌다. 당근을 지나쳐도 하산할 수 있다. 1장에는 흰토끼 수인이 등장하지 않는다.
- **숨은 공터 첫 입장**　[첫 입장 대화](../resources/references/field/hidden_glade/glade_entry.png) `glade_view`에서 두 사람이 바위를 발견하면 카메라가 돌아오고 자유롭게 움직일 수 있다. 바위를 조사하기 전에 나갔다가 돌아와도 입장 대화는 한 번만 나온다.
- **별의 흔적**　[갈라진 바위 조사](../resources/references/field/hidden_glade/rock_memory.gif) `rock_memory`는 [6, 7]에서 시작된다. 바위틈에서 나온 금빛 실이 [루나의 가슴 중앙](../resources/references/field/hidden_glade/glade_contact.png)으로 스며든다. [staging.json](../resources/sources/chapter1/staging.json)의 `light`에 `targetOffset`을 [-2, -44], `absorb`를 `true`로 지정한다. 필드 화면에서 나루의 대사로 바로 이어진다. 두 사람이 대화를 마치고 [획득 알림](../resources/references/field/hidden_glade/glade_reward.png)을 닫으면 루나가 [별의 보호](#보호막)를 한 번 배운다. 이후에는 이끼만 보이고 스승에게 바위 이야기를 한다. [전투 시전 모습](../resources/references/field/hidden_glade/star_guard.gif)
- **이전 공터 기록**　`glade_first` 이력이 있으면 입장 때 배운 기술을 유지한다. 당시 바위를 조사하지 않았다면 빛이 스며드는 장면을 볼 수 있고 습득 대사와 보상은 건너뛴다. `trace`로 조사를 마친 기록은 이끼만 보인다. `glade_first` 없이 `trace`만 있는 기록은 이미 받은 능력치 1점을 유지한다.
- **밤과 아침**　[화면 연출](../resources/sources/chapter1/visuals.json)의 `night`는 `wake`의 암전 이후부터 적용한다. `afterBlack`은 사건의 조명을 암전까지 보류하며 `artTint`와 `battleTint`는 각각 삽화와 필드 전투에 적용하는 색이다. 실내에서는 `lamplight`를 쓴다. 산늑대전 후 능선을 떠나면 [맵별 음악](../resources/sources/chapter1/audio.json)으로 돌아간다.
- **산늑대전**　`ch1_fall`은 `fieldRadius: 5`로 별의 돌을 발견한 자리 주변 11×11칸을 사용한다. 루나와 나루, 세 마리의 산늑대는 직전 필드에서 서 있던 칸을 유지한다. 흙길과 물가, 나무, 바위, 빈 돌자리도 이어진다. [시나리오](../resources/sources/chapter1/scenario.py)의 `fall.enemyCombat`에서 이 전투의 산늑대만 최대 HP 22, 이동력 4, 방어력 2로 지정한다. 루나의 “파이어볼!” 직후 전장 위에서 바로 별똥별이 날아간다. 첫 주문을 맞은 한 마리도 살아남는다. 일행이 시작 위치를 지키면 첫 턴에 세 마리가 동시에 공격할 수 없다. 승리하면 세 마리의 경험치를 한 번에 지급한다. 기본 산늑대는 최대 HP 30, 이동력 5다.
- **산늑대전 승리 대화**　[대본](../resources/sources/chapter1/dialogue.py)의 `fall_win`에서 루나와 나루는 평소 뒷산에 없던 늑대가 나타난 것을 이상하게 여기고 숲으로 내려간다. 늑대가 나타난 이유는 2장에서 밝힌다.
- **전투 검수** — `fireball`, `meteor`, `touch`, `thorn_vine`의 비용·사거리·이동 제약은 [루나와 나루의 기술](../resources/battles/skills.md#1장-기술과-현재-설정), 개울 보상과 산늑대전 뒤 마음의 공개 시점은 [1장 기준 전투](../resources/battles/balance.md#1장-기준-전투)를 따른다.
- **맵과 집** — 마을 네 구역과 별바라기 언덕은 각각 24×20칸이다. 이끼 지붕 집 아홉 채와 금색 별이 있는 파란 지붕 집 한 채를 구분한다. 실내 맵 좌표와 오브젝트 ID는 저장 호환을 위해 유지한다. 탁자와 흰 꼬리는 클릭 영역을 공유하고 꼬리는 24장·9fps로 반복한다.
- **실내 크기** — 소형은 7×7칸(나루·나무 조각가·약초꾼·빵집), 중형은 8×8칸(루나·직조공·낚시꾼), 대형은 9×9칸(지도 할아버지·잡화점·스승)이다. 13개 실내 배경은 방마다 원화 한 장을 만들어 1288×1016px 투명 캔버스에 맞춘다. 작은 시트에서 방을 잘라 확대하면 가구보다 배경이 흐려진다. 배경을 교체한 뒤에는 출입구와 상자, 계산대, 이야기 진행에 쓰는 탁자의 클릭 영역과 흰색 테두리를 확인한다. 화면과 저장 목록에는 크기·층수를 붙이지 않고 양쪽 층에 같은 집 이름을 쓴다. 잡화점은 나무 마루를 쓰고 나머지 방은 기존 러그를 유지한다. 현관은 매트 없이 나무 계단만 둔다.
- **야외 돌계단** — 루나·낚시꾼·스승·나무 조각가 집 앞은 `yard.png`로 돌계단을 표시한다. 별바라기 언덕의 [파란 지붕 집](../resources/sources/chapter1/objects/00000110/info.json)은 `groundImage`를 생략해 흙길 단차에 돌계단을 그리지 않는다. 문 바로 앞의 작은 발판은 집 그림에 포함된다. 길과 풀은 마을 지형에서 그린다. 실내 원화와 돌계단의 집별 위치는 `sampleImages/world2x/starlight-world/village-detail/`의 원본과 `imagegen.json`에 남긴다.
- **층 이동** — 루나·지도 할아버지·낚시꾼 집의 위층은 각각 `5_3.map`·`5_2.map`·`5_11.map`이다. [houses.py](../resources/sources/chapter1/houses.py)의 `Flight`에 1층 계단 오브젝트와 길이, 발 위치 보정값, 클릭 윤곽과 꼭대기 좌표를 지정한다. `Upstairs.up`은 1층에서 올라가는 칸이자 2층에서 돌아오는 칸이다. 세 집 모두 `[0, 1]`의 계단참에서 계단 아래쪽을 바라본다. `Upstairs.down`은 2층 출입구다. 1층 배경과 계단은 서로 다른 오브젝트로 설치한다.
  - **루나의 집** — [1층](../resources/references/interior_stairs/luna_passage/luna_ground.png) 현관 옆에 파란 커튼 창문이 있다. 계단과 아래 책장은 `00000154`(388×386px, 기준점 `[304, 98]`)에 묶인다. `[0, 5]`에서 `[0, 1]`까지 네 칸 올라가면 2층으로 이동한다. 계단참 뒤에는 짧은 연결 마루를 그려 두고 머리 위 공간을 비운다. [2층](../resources/references/field/common_chests/opening/luna_closed.png) 왼쪽 창가에 [참나무 상자](#아이템-상자)가 있다. [방 제작 기록](../resources/references/interior_stairs/interior_stairs.luna_loft.imagegen.json) · [연결 마루 제작 기록](../resources/references/interior_stairs/interior_stairs.luna_passage.imagegen.json) · [계단 이동](../resources/references/interior_stairs/luna_passage/luna_climb.png)
  - **지도 할아버지의 집** — [1층](../resources/references/interior_stairs/village_arch/map_ground.png)의 왼쪽 [나무 계단](../resources/references/interior_stairs/village_arch/map_climb.png)과 아래 책장은 `00000158`(450×426px, 기준점 `[387, 61]`)에 묶인다. `[0, 6]`에서 `[0, 1]`까지 다섯 칸을 오른다. 벽 지도와 지구본은 배경 장식이다. [2층](../resources/references/interior_stairs/village_arch/map_upstairs.png)의 [세계 지도](../resources/references/interior_stairs/village_arch/world_map.png) 옆에 아치형 입구가 있다.
  - **낚시꾼의 집** — [1층](../resources/references/interior_stairs/village_arch/fisher_ground.png)의 왼쪽 [나무 계단](../resources/references/interior_stairs/village_arch/fisher_climb.png)과 낚시용품 선반은 `00000161`(373×360px, 기준점 `[320, 71]`)에 묶인다. `[0, 5]`에서 `[0, 1]`까지 네 칸을 오른다. [2층](../resources/references/interior_stairs/village_arch/fisher_upstairs.png) 창문 옆에 아치형 입구가 있다. 모형 돛단배는 배경 장식이다. [두 집의 제작 기록](../resources/references/interior_stairs/interior_stairs.village_arch.imagegen.json)
  - **발 위치** — `stairs.baseOffset`과 `stairs.topOffset`은 높이를 반영한 바닥 칸과 꼭대기 칸 중심에서 각각 발 위치까지의 보정값이다. `baseOffset`을 생략하면 `[0, 0]`이다. 루나의 집은 `[-2, -19]`와 `[-42, -39]`, 지도 할아버지의 집은 `[-8, -14]`와 `[-48, -8]`, 낚시꾼의 집은 `[-12, -23]`과 `[-42, -21]`을 쓴다. 보행과 클릭 판정에는 같은 위치를 쓰며 클릭 다각형은 위쪽 디딤판의 발 위치를 기준으로 한다.
  - **2층** — 세 집 모두 오른쪽 벽의 아치를 배경에 포함한다. [houses.py](../resources/sources/chapter1/houses.py)의 `Upstairs.opening`에 아치의 클릭 윤곽을, `Opening.inset`에 오른쪽 끝에서 입구 중앙까지의 칸 수를 지정한다. [루나](../resources/references/interior_stairs/interior_stairs.luna_arch.imagegen.json)는 `ARCHWAY`의 `[6, 0]`, [지도 할아버지](../resources/references/interior_stairs/village_arch/map_entry.png)는 `MAP_ARCH`의 `[7, 0]`, [낚시꾼](../resources/references/interior_stairs/village_arch/fisher_entry.png)은 `FISHER_ARCH`의 `[6, 0]`이 출입 칸이다. 2층에 도착하면 입구 한 칸 앞(Y1)에서 방 안쪽을 바라본다. 아치를 누르거나 방향키로 출입 칸(Y0)에 들어서면 1층 계단참으로 돌아간다(`stepOn: true`). 출입 칸을 옮길 때 아치 그림이 그대로라면 `outline`은 칸 중심의 투영 위치가 바뀐 만큼 반대 방향으로 보정한다.
- **제작 원본** — `resources/sources/chapter1/`에서 `dialogue.py`는 한·영 대사와 효과(`stars/blackout/healing/pickup/threads`), `scenario.py`는 사건·전투·검사 경로, `world.py`·`village.py`·`houses.py`는 지형·연결·출입구, `install.py`는 설치·수치·번역을 맡는다. 당근 획득에는 `pickup`을 쓰고 바위 조사에는 `staging.json`의 `light`를 쓴다. 타이틀 변경을 재설치 후에도 유지하려면 `resources/sources/chapter1/` 원본에도 반영한다.

기존 리소스와 루나 팩이 설치된 프로젝트의 루트에서 다음 명령으로 대사와 표정·말하기 효과음, 사건, 장면 일러스트와 화면 연출, BGM과 환경음을 갱신한다. `--story-only`는 맵·건물·전투 수치를 유지한다. 전체 설치 명령인 `python -B resources/sources/chapter1/install.py`를 실행하면 시작 설정·맵·건물·전투·타이틀도 갱신한다. 두 방식 모두 기존 파일의 내용이 바뀔 때만 변경 전 파일을 `resources/backup/chapter1-날짜-시각/` 아래에 원래 폴더 구조대로 보관한다.

```powershell
python -B resources/sources/chapter1/install.py --story-only
```

[자동 검사](code.md#변경-후-검증)에서 열 채의 현관 출입, 네 상자의 개봉과 재방문, 세 집의 계단 왕복과 층별 저장·복원, 두 전투의 패배와 재도전, 첫 시전 비용·피해와 치유량을 확인한다. 마지막 기록 복원 후 루나는 별똥별, 나루는 치유의 손길을 보유하고 지도·솔가지·별의 돌·소개장은 하나씩 있어야 한다. 당근을 지나치는 경로와 두 선택 경로를 끝까지 확인하고 공터 재방문과 저장 복원 후의 기술 목록, 별똥별 피해 증가도 검사한다.

### 1장 전투 조정과 진행 검수

다음 세 파일은 `resources/sources/chapter1/`에 있다. 원본을 바꾸고 프로젝트 루트에서 설치하면 같은 실행 파일로 확인할 수 있다.

| 파일 | 조정 항목 | 설치 결과 |
|---|---|---|
| [balance.json](../resources/sources/chapter1/balance.json) | `characters` 아래에 캐릭터 ID와 바꿀 수치만 지정한다. 산늑대의 공격력은 `00000123.attack`이다. | [combat.json](../resources/config/combat.json)의 인물별 설정에 병합한다. |
| [directions.json](../resources/sources/chapter1/directions.json) | `journal`에 위치, 사건 조건, 한·영 문구를 적는다. `waitHere`에는 동행을 멈추고 지정 위치에서 기다리는 인물의 사건 ID를 적는다. | [story.json](../resources/maps/world/chapter1/story.json)의 장면과 사건, 두 언어의 `chapter1.json`에 반영한다. |
| [playtest.json](../resources/sources/chapter1/playtest.json) | `balance`는 전투별 허용 범위, `strategies`는 경로별 우선 기술, `checks`는 사건 직후 검증하는 조건이다. | [story_test.json](../resources/maps/world/chapter1/story_test.json)의 검사 단계에 반영한다. |

전투 수치까지 반영할 때는 아래 명령으로 설치하고 [저장 경로 확인과 실행 검사](code.md#변경-후-검증)를 진행한다. `--story-only`만 사용하면 기존 전투 수치를 유지한다. 기술 비용·범위·위력은 [공격 방식과 연출](#공격-방식과-연출)을 따른다.

```powershell
python -B resources/sources/chapter1/install.py --story-only --apply-balance
```

**수첩과 동행**

- 예를 들어 `{"id":"hill","map":[4,2],"when":"wish","unless":"pack","ko":"언덕 위 파란 지붕 집에 들러 나루를 찾아보자.","en":"Look for Naru in the blue-roofed house on the hill."}`은 첫 대화 후부터 나루가 합류하기 전까지 별바라기 언덕에서만 적용된다.
- [여행 수첩](../resources/ui/journal.json)은 현재 위치와 목표를 한 단으로 보여준다. 획득한 단서는 다음 쪽부터 한 건씩 읽는다. 쪽이 여러 개일 때만 하단 이동 버튼과 쪽수를 표시한다.
- 게임은 `scenes[].journal`에 적힌 번역 키로 수첩의 현재 목표 문구를 표시한다. 현재 목표가 있고 맵과 조건이 맞을 때 적용하며 여러 항목이 겹치면 마지막 항목을 쓴다. 조건을 벗어나면 원래 목표로 돌아간다. 저장 데이터에는 사건의 `objective` 키를 유지한다.
- `events[].waitHere`가 참인 사건이 열려 있으면 해당 동료가 다른 맵에서는 따라오지 않는다. 지정한 맵에서는 사건 인물로만 표시하고, 사건이 끝나면 동행을 재개한다. 파티 정보와 전투 수치는 유지된다.

**검수 기준**

- [검사 경로](../resources/sources/chapter1/scenario.py)는 합류·경계·실내와 네 가지 본편 경로를 확인한다. `main`은 두 전투에서 패배 후 재시도하고 당근을 지나친다. `eat`과 `keep`은 하산 중 연못 공터에서 당근을 뽑고 숨은 공터의 바위를 조사한다. `skip_memory`는 능선을 재방문한 뒤 하산하며 당근은 챙기고 바위 조사는 건너뛴다. `eat`과 `keep`에서만 루나가 별의 보호를 배운다. `skip_memory`에서는 공터를 재방문하고 저장을 불러와도 별똥별만 보유한다.
- 범위는 양 끝을 포함하는 `[최솟값, 최댓값]`이다. `guidedOpening`은 첫 주문 지정 여부다. 자유 행동은 0, 지정은 1이다. 첫 주문을 검사할 때 `openingTargets`는 선택 가능 대상 수, `openingDamage`는 대상의 실제 HP 감소량, `openingCost`는 소모 MP, `openingKO`는 대상 처치 여부(0 또는 1)다. `rounds`, `survivors`, `partyHp`는 각각 승리 라운드, 아군 생존 인원, 생존자의 남은 HP 합계다.
- `contacts`가 있는 단계에 `fieldPreviews` 배열을 추가하면 필드 적을 처치한 뒤 각 `at` 좌표에서 `facing` 방향으로 선 모습을 기록한다. `name`은 미리보기 파일명에서 확장자를 뺀 값이다.
- `minLevel`과 `maxLevel`은 승리 보상을 더한 동료들의 최저·최고 레벨이다. [1장 필수 전투](../resources/battles/balance.md#경험치와-강화-비용)에서 개울은 둘 다 1, 산늑대전은 둘 다 2로 검증한다. `expCountMs`는 건너뛰기 전 EXP 집계 연출의 전체 시간(밀리초)이다.
- `preferSkill`에 지정한 기술이 사용 가능하면 기본 공격보다 먼저 선택한다. [개울의 경로별 검사 조건](../resources/battles/balance.md#1장-기준-전투)에 따라 첫 주문 수치 검사를 생략할 수 있다. `preferredCasts`는 이 기술의 사용 횟수, `heals`는 치유 시전 횟수다. 실제로 장착한 기술로만 검사한다. 의도적 패배는 보고서에 별도로 남기고 승리 범위 검사에서 제외한다.
- `loadoutCheck`는 동료 상태창에서 편성·교체를 확인할 테스트 전용 기술 목록이다. 이 목록은 미리보기에서만 읽고 실제 파티에는 추가하지 않는다.
- `available`과 `unavailable`에는 완료 조건에 따라 열리거나 닫혀야 하는 사건 ID 목록을 넣는다. `journal`은 표시할 번역 키다. `captureJournal`을 함께 지정하면 수첩 화면을 저장한다. [실행 결과 확인](code.md#변경-후-검증)

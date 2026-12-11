# 리소스

경로, JSON 규격, 이미지 계약, 에셋 제작, 스토리다. 그 규격을 읽고 화면에 적용하는 구현은 [code.md](code.md)에 있다.

캐릭터별 이미지 프롬프트는 `resources/characters/*/prompts`에 그대로 있다. 예전 스토리 백업은 `prompts/backups`에 그대로 있다.

## 목차

- [메인 스토리](#story)
- [맵 폴더, map_info, 챕터 맵](#map-format)
- [48px 타일 설정값](#tile-settings)
- [바닥 타일과 오브젝트 파일](#ground-object-assets)
- [map_info의 ground와 object](#map-info-objects)
- [오브젝트 occlusion 필드](#occlusion-format)
- [오브젝트 렌더 파트 이미지](#render-parts)
- [대각선 오브젝트 충돌 리소스 계약](#object-collision-contract)
- [타일 폴더와 이동 변](#slope-schema)
- [character_info.json과 character.json](#character-schema)
- [캐릭터 배치 JSON](#character-placement-format)
- [주인공 보행 스프라이트](#walk-sprites)
- [NPC move 필드와 서문지기](#npc-move)
- [캐릭터 생성 프로세스](#character-generation)
- [캐릭터 이미지 생성](#forge-character)
- [전투 스테이지 JSON](#battle-stage)
- [전투 맵 풀과 map.json](#battle-map-pool)
- [전투 타일과 절벽 이미지](#battle-tiles)
- [필드 캐릭터 대각선 방향 파일](#field-direction)
- [고블린 전투 모션](#goblin-motion)
- [타일 다이아몬드 실루엣](#tile-seam-art)
- [Forge 리소스 제작 규칙](#forge-workflow)
- [Forge API 사용](#forge-api)
- [Forge API 파이프라인](#forge-pipeline)
- [Forge 픽셀 아트 생성](#forge-pixel)
- [NPC 대화 리소스](#npc-dialogue)

<a id="story"></a>
## 메인 스토리

### 기본 설정

제국의 황제는 죽음을 두려워해 불멸을 얻으려 한다. 제국은 생명을 연장할 방법을 찾기 위해 인간을 대상으로 비밀 실험을 진행하고, 변방의 마을과 빈민가에서 사람들을 강제로 데려간다. 제국은 이들을 치료나 검진을 위한 대상자라고 속이지만, 실험의 피해자들은 돌아오지 않는다.

주인공은 외딴 마을에서 어머니와 단둘이 살아간다. 어머니가 제국군에게 끌려가는 모습을 눈앞에서 목격한 주인공은 어머니를 찾기 위해 여행을 시작한다. 길에서 만난 동료들과 함께 어머니의 행방을 추적하던 중 제국의 실험과 저항군의 존재를 알게 되고, 마침내 제국의 불멸 계획을 막으려 한다.

### 1장 — 엄마가 끌려간 날

주인공은 제국의 중심지에서 멀리 떨어진 작은 마을에서 어머니와 둘이 살고 있다. 넉넉하지는 않지만, 두 사람은 서로 의지하며 평온한 나날을 보낸다. 제국은 변방 주민들에게 큰 관심을 보이지 않았고, 마을 사람들은 제국의 소식과도 거리를 둔 채 살아왔다.

어느 날 제국군과 의사들이 마을에 들이닥친다. 그들은 주민 건강을 확인하고 치료를 제공하겠다며 사람들을 모은다. 곧 검진은 강압적인 조사로 바뀌고, 제국군은 여러 주민을 수송차에 태운다. 그중에는 주인공의 어머니도 있다.

주인공은 어머니가 끌려가는 모습을 직접 본다. 어머니는 주인공에게 도망치라고 외치고, 주인공은 제국군을 막으려 하지만 제압당한다. 정신을 차렸을 때 수송차는 이미 마을을 떠난 뒤다. 제국군은 사람들을 치료를 위해 데려갔으며 곧 돌려보내겠다고 말하지만, 마을에는 남겨진 주민들을 향한 감시와 침묵의 경고만 남는다.

주인공은 기다리지 않기로 한다. 어머니가 탄 수송차의 흔적을 따라 마을을 떠나고, 어머니를 찾아 집으로 데려오겠다고 결심한다.

### 2장 — 엄마의 흔적을 따라

주인공은 수송차가 향한 길과 마을을 오가는 소문을 좇아 여러 지역을 여행한다. 제국의 검문소와 보급로를 피해 다니고, 납치된 주민을 보았다는 사람들을 찾아다닌다. 여행 도중 주인공은 각자 다른 사연과 목적을 가진 사람들을 만나고, 함께 길을 가는 일행이 생긴다.

처음에는 일행도 제국의 실험이나 저항군에 대해 알지 못한다. 그들은 각자의 목적을 위해 주인공과 동행하고, 주인공 역시 혼자서는 넘기 힘든 위험을 함께 헤쳐 나가며 동료들을 믿기 시작한다.

여행이 길어지면서 주인공은 제국이 사람들을 데려간 뒤 가족에게 아무런 소식도 주지 않았다는 사실을 알게 된다. 검진 대상자 명단과 맞지 않는 수송 기록, 갑자기 폐쇄된 시설, 실종된 주민들의 이름이 적힌 문서도 발견한다. 그러나 기록은 중간중간 사라져 있고, 제국은 질문하는 사람들을 범죄자 취급한다.

주인공은 어머니가 계속 이동되고 있다는 단서를 얻는다. 어머니를 찾는 길은 단순한 추적이 아니라 제국이 감추려는 무언가에 가까워지고 있지만, 주인공에게 가장 중요한 목표는 여전히 어머니와 다시 만나는 것이다.

### 3장 — 저항군과 감춰진 실험

주인공과 일행은 어머니가 옮겨졌다는 시설의 흔적을 쫓다가 제국에 맞서 활동하는 저항군과 마주친다. 저항군은 오랫동안 제국의 인체 실험과 납치 사건을 조사해 온 조직이다. 주인공은 이들을 통해 제국이 불멸을 얻기 위해 인간의 생명과 몸을 실험에 이용하고 있다는 사실을 처음으로 알게 된다.

저항군은 제국의 수송 기록과 내부 정보를 가지고 있지만, 어머니의 현재 위치를 알아내려면 더 많은 증거가 필요하다. 주인공은 저항군의 도움을 받아 실험 시설과 이송 경로를 조사하고, 그 대가로 저항군의 임무에도 참여한다. 이 과정에서 주인공의 목적은 어머니를 찾는 것에서 제국의 실험을 멈추는 일로 넓어진다.

주인공과 일행은 실험 시설에 잠입해 기록을 확보하고, 갇혀 있던 피해자들을 구출한다. 기록에는 어머니가 다른 마을 사람들과 함께 처음 실험 대상으로 이송된 뒤, 특별한 실험을 위해 더 깊은 연구 시설로 옮겨졌다는 내용이 남아 있다. 그러나 마지막 이송 기록은 제국의 핵심 연구 구역에서 끊긴다.

저항군은 제국의 실험을 세상에 알리려 하고, 제국은 흔적을 지우기 위해 군대를 움직인다. 주인공과 일행은 어머니를 찾기 위한 마지막 단서를 따라 저항군과 함께 제국의 중심부로 향한다.

### 4장 — 실험체가 된 엄마

제국의 최종 연구 시설에서 주인공은 마침내 어머니를 찾는다. 그러나 어머니는 오랜 실험으로 몸과 정신이 망가진 채 강력한 키메라로 변해 있다. 제국은 불멸 실험의 성과를 얻기 위해 어머니를 개조했고, 이제 그녀를 통제 가능한 무기처럼 이용하고 있다.

어머니는 주인공을 알아보지 못하고 일행을 공격한다. 주인공은 어머니를 해치고 싶지 않지만, 그녀의 힘은 시설과 그 안의 사람들까지 위협한다. 싸움이 이어지는 동안 어머니는 주인공과 함께 살던 시절의 말이나 습관을 잠깐씩 드러낸다. 주인공은 눈앞의 존재가 자신이 찾아 헤맨 어머니라는 사실과, 실험이 어머니에게서 무엇을 빼앗았는지를 마주한다.

그 사이 황제는 자신에게 실험의 마지막 결과를 적용해 불멸을 완성하려 한다. 주인공과 일행, 저항군은 포로들을 구하고 실험을 중단시키기 위해 최종 연구 시설을 장악해야 한다. 이들의 싸움은 어머니를 되찾으려는 여정인 동시에, 더 많은 사람이 실험의 희생자가 되는 것을 막기 위한 마지막 저항이 된다.

주인공은 황제의 불멸 계획을 무너뜨리고 실험 기록을 세상에 공개한다. 제국이 감춰온 납치와 실험의 진실이 드러나면서 황제의 지배는 흔들리고, 저항군과 각지의 사람들이 제국에 맞서 일어선다.

### 결말의 방향

제국의 실험은 중단되고, 살아남은 피해자들은 연구 시설에서 풀려난다. 주인공은 어머니와 마주했지만, 실험으로 망가진 어머니를 온전히 되돌릴 수 있는지는 아직 알지 못한다. 어머니의 마지막 운명은 이야기의 후반부에서 다룰 핵심 갈등으로 남긴다.

주인공의 여정은 어머니를 찾는 데서 시작해 제국의 불멸 계획을 멈추는 싸움으로 이어진다. 저항군과 함께 제국에 맞선 사람들은 실험 피해자들을 돌보고, 제국이 남긴 통치 체제를 바꾸기 위한 새로운 길을 찾기 시작한다.

<a id="map-format"></a>
## 맵 폴더, map_info, 챕터 맵

이동 규칙과 `self_test.json`은 [code.md](code.md#map-movement)에 있다.

### 폴더

`config/start_config.json`의 `project`로 프로젝트 폴더를 고른다. 값은 폴더 이름 한 단계다. 영문, 숫자, `_`, `-`만 허용한다. 지금은 `"project": "sample"`이라 `projects/sample/`이다.

맵과 타일 경로는 다음과 같다. 타일 필드와 이동 변 표는 [타일 폴더와 이동 변](#slope-schema)에 있다.

```
resources/maps/
  map_info.json
  world/chapter1/y_x.map
  terrain/cliff_strip.png
resources/tiles/<id>/
  info.json
  <image>
```

`resources/maps/images`는 없다. 타일 이미지는 각 타일 폴더에만 둔다.

`MapManger` 생성자는 `maps/`가 있는지 확인하고 `map_info.json`의 `globalConfig`만 읽는다. 타일 정의는 `resources/tiles/<id>/info.json`에서 읽는다. 챕터 맵은 생성자에서 열지 않는다. `Game`이 `loadChapter(n)`을 호출한다.

### map_info.json

경로는 `resources/maps/map_info.json`이다. 최상위 키는 `globalConfig`뿐이다. `tiles` 배열은 알 수 없는 필드로 거부한다.

`globalConfig` 필드는 모두 필수다.

- `viewColumns`, `viewRows`: 화면에 보이는 칸 수. 양의 정수. 지금은 27, 15
- `tileSize`: 타일 한 칸의 픽셀 크기. 양수. 지금은 48
- `marginX`, `marginY`: 창 여백 픽셀. 양수. 지금은 둘 다 20
- `framerate`: 초당 프레임. 양의 정수. 지금은 60
- `windowTitle`: 창 제목. 빈 문자열 금지. 실제 창 제목은 `{windowTitle} - {프로젝트 이름}`
- `backgroundColor`: 창 배경색. `[r, g, b]`, 각 값은 0 이상 255 이하 정수. 지금은 `[18, 24, 22]`
- `emptyTileColor`: 맵 밖이거나 이미지가 없는 칸의 색. 같은 RGB 형식. 지금은 `[24, 28, 27]`

타일 정의는 `resources/tiles/<id>/info.json`이다. 허용 필드는 `id`, `name`, `image`, `canEnter`, `movementEdges`뿐이다.

- `id`는 폴더명과 같아야 한다. 숫자만으로 된 문자열이며 앞의 0을 유지한다.
- `image`는 그 타일 폴더 기준 상대 경로다. 폴더 밖으로 나가면 거부한다.
- `canEnter`가 참이고 `movementEdges`가 없으면 네 방향이 모두 열린다.
- `canEnter`가 참이고 `movementEdges`가 있으면 나열된 `north`, `east`, `south`, `west`만 열린다. 빈 배열, 중복, 알 수 없는 방향은 거부한다.
- `canEnter`가 거짓이면 `movementEdges`를 둘 수 없다.

일반 바닥 타일 이미지는 `64×32` 투명 PNG다. 삼각기둥 경사처럼 한 칸 안에서 위로 솟는 타일은 너비를 `64px`로 유지하고 높이만 `32px` 이상으로 늘릴 수 있다. 이때 이미지를 세로로 눌러 맞추지 않으며, 이미지 아래쪽에서 `16px` 위 지점을 해당 칸의 중심에 맞춘다. 따라서 경사의 낮은 끝은 일반 타일의 아래 꼭짓점과 이어진다.

같은 `id`는 한 번만 있을 수 있다. `MapManger`는 이미지를 그리지 않고 경로만 보관한다. 텍스처는 `Game`이 그릴 때 그 경로를 그대로 연다.

캐릭터 반지름 12와 색 `[214, 176, 132]`는 `map_info.json`에 없다. `Game`이 그린다.

현재 타일 id는 다음과 같다.

- `00000001` 풀, 이동 가능
- `00000002` 길, 이동 가능
- `00000003` 나무, 이동 불가
- `00000004` 바위, 이동 불가
- `00000005` 물, 이동 불가
- `00000006` 집, 이동 불가
- `00000007` 막힘, 이동 불가
- `00000454` 잔디 삼각기둥 경사, 동서 이동만 가능, `64×59`

### 챕터와 *.map

한 챕터의 경로는 `projects/{project}/maps/world/chapter{n}/`이다. `n`은 1 이상의 정수다. 폴더 이름은 `chapter1`처럼 접두사 `chapter` 뒤에 숫자를 붙인다. 없는 번호는 열 수 없다.

`loadChapter(n)`은 그 폴더의 `*.map`을 모두 검사한 뒤, y가 작은 순, 같으면 x가 작은 순으로 정렬해 첫 맵을 현재 맵으로 연다. 맵을 읽는 도중에는 다른 챕터를 열 수 없다.

파일 이름은 `y_x.map`이다.

- 밑줄은 한 번만 있다. `y`와 `x`는 정수다
- 예: `0_0.map`은 y=0, x=0이다. 파일 이름은 y가 먼저다
- 같은 좌표 파일이 둘이면 오류다
- 그 좌표의 파일이 있을 때만 그 맵이 존재한다

지금 `chapter1`은 테스트용으로 다음 네 맵만 유지한다. 모두 40×24다.

- `0_0.map`: 논리 맵 좌표 `(x=0, y=0)`
- `0_1.map`: 논리 맵 좌표 `(x=1, y=0)`
- `1_0.map`: 논리 맵 좌표 `(x=0, y=1)`
- `1_1.map`: 논리 맵 좌표 `(x=1, y=1)`

그 밖의 Chapter 1 맵은 경사와 이동을 새로 설계하는 동안 사용하지 않는다.

인코딩은 UTF-8이다. 맨 앞의 BOM은 무시한다. 헤더 줄의 앞뒤 공백과 탭, CR은 제거한다.

파일은 헤더, 구분 줄, 타일 줄 순서다.

```
kind-world
name-맵 이름
width-44
height-26
-
00000003-00000001-00000002
00000003-00000001-00000001
```

#### 헤더

헤더의 각 줄은 `키-값`이다. 첫 번째 `-`만 키와 값을 나눈다. 값은 그 뒤 전체다.

필수 키는 `kind`, `name`, `width`, `height`다. 각각 한 번만 쓴다.

- `kind`: 값은 `world`만 가능하다. 이것은 폴더 이름이 아니라 맵 종류다
- `name`: 빈 문자열 금지
- `width`, `height`: 양의 정수. 아래 타일 줄의 열 수, 행 수와 같아야 한다

알 수 없는 키, 같은 키의 반복, `-`가 없는 줄은 오류다.

빈 줄, `;`로 시작하는 줄, `#`로 시작하는 줄은 헤더에서 무시한다.

`backgroundColor`와 `emptyTileColor`는 맵 파일이 아니라 `map_info.json`의 `globalConfig`에 있다.

#### 타일 구분

헤더 다음에 `-`만 있는 줄이 온다. 이 줄부터 타일 영역이다.

#### 타일 줄

한 줄이 맵의 한 행이다. 칸은 타일 `id`이고 `-`로 구분한다.

- 각 칸은 숫자만으로 된 id다. 예: `00000001`
- 빈 칸, 글자, 기호는 오류다
- 모든 행의 칸 수는 같아야 한다
- 행이 하나도 없거나 칸이 없는 행은 오류다
- 타일 영역의 빈 줄은 건너뛴다
- 줄 끝의 CR은 제거한다
- 각 id는 `resources/tiles/<id>/info.json`에 있어야 한다. 없는 id가 있으면 그 맵은 열리지 않는다

`width`는 한 행의 id 개수와 같고, `height`는 타일 줄 수와 같다. 헤더 숫자와 실제 칸 수가 다르면 오류다.

좌표는 왼쪽 위가 `(0, 0)`이다. x는 오른쪽, y는 아래다.

<a id="elevation"></a>
#### 계단식 언덕

필드의 높이는 선택 파일 `elevation/{mapY}_{mapX}.elevation`에 둔다. 헤더는 `kind-elevation`이고 크기와 행 순서는 대응하는 `.map`과 같다. 각 칸의 값은 0~255의 정수다. 파일이 없는 맵의 높이는 모두 0이다.

기본 투영에서 한 단은 16px이다. 윗면은 해당 칸의 바닥 타일을 쓰고, 드러난 옆면에는 `resources/maps/terrain/cliff_strip.png`를 그린다. 인접 칸의 높이 차이가 한 단 이내이고 양쪽 이동 변과 충돌 판정을 통과하면 오르내릴 수 있다. 챕터 1 북장터는 두 단, 물가는 세 단이다.

<a id="tile-settings"></a>
## 48px 타일 설정값

캐릭터 반지름 계산은 [code.md](code.md#tile-scale)에 있다.

### 현재 설정

`projects/sample/maps/map_info.json`의 현재값은 다음과 같다.

- `tileSize`: 48
- `viewColumns`: 27
- `viewRows`: 15
- `marginX`, `marginY`: 각각 20
- 맵 표시 영역: 1296 x 720px
- 실제 창 크기: 1336 x 760px

화면 크기, 카메라, 타일 위치 및 스프라이트 배율은 이미 `map_info.json` 설정값을 사용한다. 해당 부분에는 48, 27, 15를 하드코딩하지 않는다.

<a id="ground-object-assets"></a>
## 바닥 타일과 오브젝트 파일

레이어 분리 구현은 [code.md](code.md#ground-layers)에 있다.

### 현재 리소스

#### 바닥 타일 정의

아래 네 ID는 초기 바닥 예시다. 현재 정의와 이미지는 `resources/tiles/<id>/`에 있고, `map_info.json`에는 `tiles` 배열이 없다. 폴더 계약과 이동 변은 [타일 폴더와 이동 변](#slope-schema)에 있다. `renderLayer` 필드는 쓰지 않는다.

현재 바닥 ID:

- `00000001`: 풀
- `00000002`: 길
- `00000005`: 물
- `00000007`: 막힘

#### 오브젝트 정의와 이미지

- `resources/objects/<id>/info.json`
- 그 오브젝트만 쓰는 이미지는 같은 폴더에 둔다.
- `00000005`와 `00000008`이 같이 쓰는 집 이미지는 `resources/objects/shared/medium_house/`에 둔다.
- 오브젝트 정의와 이미지는 `maps` 폴더에 두지 않는다.

한 폴더가 오브젝트 하나다. `info.json` 루트에 `objects` 배열은 없다. 폴더 이름과 `id`가 같아야 한다.

```json
{
  "id": "00000006",
  "name": "6x7 고목",
  "image": "ancient_guardian_tree.png",
  "anchor": [144, 336],
  "size": { "x": 6, "y": 7 },
  "sortAnchor": { "x": 3.5, "y": 6.0 },
  "collision": [
    "000000",
    "000000",
    "000000",
    "111100",
    "111100",
    "111100",
    "111100"
  ],
  "isOcclusion": true
}
```

필드 의미:

- `id`: 오브젝트 정의 ID. 바닥 타일 ID와는 별도 네임스페이스다. 폴더 이름과 같아야 한다.
- `name`: 로그와 오류 메시지에 사용할 이름이다.
- `image`: `info.json`이 있는 오브젝트 폴더 기준 상대 경로다. 해석 결과는 `resources/objects` 안에 있어야 한다. 이미지에는 바닥이 포함되지 않으며 투명 배경이다.
- `anchor`: 이미지를 배치 발에 붙이는 픽셀이다. 이미지 안에 있어야 한다.
- `size.x`, `size.y`: 오브젝트가 차지하는 가로·세로 셀 수다.
- `sortAnchor`: 발자국 안의 배치 발이다. 한 장짜리 오브젝트의 그리기 순서는 이 점이 아니라 충돌 칸의 맨 앞이다. 파트별 정렬점은 [렌더 파트](#render-parts)에 있다.
- `collision`: `size.y`개의 문자열로 구성된 충돌 마스크다. 이동만 결정한다.
- `0`: 해당 로컬 셀을 통과할 수 있다.
- `1`: 해당 로컬 셀을 통과할 수 없다.
- `isOcclusion`: [occlusion 필드](#occlusion-format)다. 없으면 로드가 실패한다.

#### 오브젝트 배치

- `resources/maps/world/chapter{n}/object_placements.json`

형식:

```json
{
  "maps": [
    {
      "map": { "x": 0, "y": 0 },
      "objects": [
        {
          "instanceId": "ch1_0_0_ancient_tree_0045",
          "objectId": "00000006",
          "position": { "x": 17, "y": 9 }
        }
      ]
    }
  ]
}
```

- 챕터는 폴더 이름이다. 파일 안에 `chapter{n}` 키나 `chapters` 래퍼는 없다.
- `position`은 오브젝트 이미지와 충돌 마스크의 왼쪽 위 셀이다.
- `instanceId`는 그 챕터 파일에서 고유해야 한다.
- `objectId`는 `resources/objects/<id>/info.json`에 존재해야 한다.
- `map.x`, `map.y`는 `.map` 파일명의 좌표 규칙과 같아야 한다. 현재 파일명은 `{mapY}_{mapX}.map`이다.

<a id="map-info-objects"></a>
## map_info의 ground와 object

정렬 구현은 [code.md](code.md#y-sort)에 있다.

### map_info.json 변경

각 타일 항목에 필수 문자열 필드 `renderLayer`를 추가한다.

허용 값은 다음 두 개뿐이다.

- `ground`: 항상 캐릭터와 오브젝트보다 먼저 그리는 바닥 타일
- `object`: 캐릭터와 함께 Y축 정렬하는 오브젝트 타일

`canEnter` 값을 이용해 renderLayer를 추론하지 않는다. 물처럼 진입할 수 없지만 바닥으로 그려야 하는 타일이 있기 때문이다.

현재 타일의 권장 분류는 다음과 같다.

#### ground

- `00000001` 풀
- `00000002` 길
- `00000005` 물
- `00000007` 막힘

#### object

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

<a id="occlusion-format"></a>
## 오브젝트 occlusion 필드

반투명 처리 구현은 [code.md](code.md#occlusion)에 있다.

### 리소스 형식

오브젝트의 `isOcclusion`은 불리언이다. `true`면 주인공을 가릴 때 투명화가 허용되고, `false`면 항상 불투명하다. 목표 알파와 속도는 오브젝트에 두지 않고 `resources/config/game_config.json`의 `occlusion`에 둔다.

```json
{
  "id": "00000006",
  "name": "6x7 고목",
  "isOcclusion": true
}
```

```json
"occlusion": { "alpha": 160, "fadeSpeed": 8.0 }
```

- `isOcclusion`: 이 오브젝트, 또는 렌더 파트를 투명화 대상에 넣을지다. 없으면 로드가 실패한다.
- `occlusion.alpha`: 가림이 성립했을 때 원 안이 도달할 알파다. 1부터 254까지인 정수다.
- `occlusion.fadeSpeed`: 그 알파까지 가는 속도다. 0보다 커야 한다.

`mask`와 `coverSprite`는 두지 않는다. 흐려지는 범위와 30% 판정은 파일이 아니라 [code.md](code.md#occlusion)의 공통 규칙이다. `collision`은 이동만 결정한다.

`00000001` 풀과 `00000002` 바위는 `false`다. `00000003`부터 `00000009`까지는 `true`다. 집 세 종류의 지붕과 벽 파트도 `true`다.

<a id="object-collision-contract"></a>
## 대각선 오브젝트 충돌 리소스 계약

충돌·정렬 구현은 [code.md](code.md#object-collision)에 있다.

### 현재 리소스 계약

활성 파일:

```text
resources/objects/<id>/info.json
resources/objects/shared/medium_house/
resources/maps/world/chapter{n}/object_placements.json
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

<a id="slope-schema"></a>
## 타일 폴더와 이동 변

로딩과 이동 판정은 [code.md](code.md#slopes)에 있다. 칸 높이는 [계단식 언덕](#elevation)의 `elevation` 파일이고, 이 절의 이동 변과 별도다.

경사 배치 파일로 변을 만들던 설계는 폐기했다. `lowerEdge`, `slope_info.json`, `slope_placements.json`은 읽지 않는다. 경사와 절벽은 오브젝트가 아니라 `.map`의 타일 ID다. 나무, 집, 바위처럼 지형 위에 따로 두고 충돌·가림·정렬이 필요한 것만 오브젝트다.

### 폴더

타일 루트는 `resources/tiles/`다. 바로 아래 폴더 하나가 타일 하나다.

```text
resources/tiles/<tileId>/
├─ info.json
└─ <image>
```

- 폴더명은 숫자로만 된 타일 ID다. ID는 연속일 필요가 없고, 개수를 고정하지 않는다.
- `resources/tiles/shared` 같은 예외 폴더는 두지 않는다. 타일 루트 바로 아래에는 ID 폴더만 있다.
- `info.json`의 `image`는 그 폴더 기준 상대 경로다. 폴더 밖으로 나가면 안 된다.
- 이전 `resources/maps/images`의 백업은 `resources/backup/tiles_before_folder_migration_20261211/`에 있다. 그 안의 `map_info.json`과 `images/`는 현재 로더가 읽지 않는다.

### info.json

허용 필드는 `id`, `name`, `image`, `canEnter`, `movementEdges`뿐이다.

```json
{
  "id": "00000001",
  "name": "풀",
  "image": "grass.png",
  "canEnter": true
}
```

방향이 제한된 타일만 `movementEdges`를 둔다.

```json
{
  "id": "00000010",
  "name": "북쪽 상승 경사 왼쪽 가운데",
  "image": "vertical_north_10.png",
  "canEnter": true,
  "movementEdges": ["north", "east", "south"]
}
```

방향 이름은 논리 맵 좌표다. 화면의 대각선 방향과 섞지 않는다.

- `north`: `(0, -1)`
- `east`: `(1, 0)`
- `south`: `(0, 1)`
- `west`: `(-1, 0)`

- `id`는 폴더명과 같고, 앞의 0을 유지한다.
- `name`은 비어 있으면 안 된다.
- `canEnter`가 참이고 `movementEdges`가 없으면 네 방향이 모두 열린다.
- `canEnter`가 참이고 `movementEdges`가 있으면 나열된 변만 열린다. 빈 배열, 중복, 알 수 없는 방향, 문자열이 아닌 원소는 거부한다.
- `canEnter`가 거짓이면 `movementEdges`를 둘 수 없다. 그 타일의 변은 모두 닫혀 있다.

### 2칸 폭 경사

진행축은 남북이고, 맞닿은 좌우 변만 경사 안쪽으로 열려 있다. 바깥 옆면은 닫혀 있다.

북쪽 상승 `00000008`~`00000013`:

| ID | 위치 | movementEdges |
|---|---|---|
| `00000008` | 왼쪽 위 | `north, east, south` |
| `00000009` | 오른쪽 위 | `north, west, south` |
| `00000010` | 왼쪽 가운데 | `north, east, south` |
| `00000011` | 오른쪽 가운데 | `north, west, south` |
| `00000012` | 왼쪽 아래 | `north, east, south` |
| `00000013` | 오른쪽 아래 | `north, west, south` |

남쪽 상승 `00000015`~`00000020`도 같은 좌우 규칙이다.

| ID | 위치 | movementEdges |
|---|---|---|
| `00000015` | 왼쪽 위 | `north, east, south` |
| `00000016` | 오른쪽 위 | `north, west, south` |
| `00000017` | 왼쪽 가운데 | `north, east, south` |
| `00000018` | 오른쪽 가운데 | `north, west, south` |
| `00000019` | 왼쪽 아래 | `north, east, south` |
| `00000020` | 오른쪽 아래 | `north, west, south` |

`00000454` 잔디 삼각기둥 경사는 `east, west`만 연다. `00000166` 이후 대형 언덕 조각은 이름만 보고 변을 넣지 않는다. 배치와 그림의 연결을 확인한 뒤 별도 표로 정한다.

<a id="character-schema"></a>
## character_info.json과 character.json

로딩과 렌더링은 [code.md](code.md#character-loading)에 있다.

### 리소스 경로

- 색인: `projects/{project}/characters/character_info.json`
- 캐릭터 정의: 색인의 `definition`이 가리키는 JSON
- 현재 주인공 정의: `projects/sample/characters/00000001/character.json`
- 이미지 경로는 각 `character.json`이 있는 폴더를 기준으로 해석한다.

### character_info.json

최상위 키는 `globalConfig`, `characters`뿐이다.

`globalConfig` 필드:

- `frameWidth`, `frameHeight`: 양의 정수
- `defaultFps`: 0 이상의 정수
- `textureSmooth`: 불리언

`characters` 원소 필드:

- `id`: 숫자로만 된 문자열이며 중복 불가
- `name`: 비어 있지 않은 문자열
- `definition`: characters 폴더 내부의 상대 JSON 경로이며 파일이 존재해야 함

### character.json

필수 필드:

- `id`, `name`: 색인 값과 일치
- `defaultState`, `defaultDirection`: `animations` 안에 실제 조합이 존재해야 함
- `anchor`: 정수 또는 실수 두 개의 배열 `[x, y]`
- `collisionRadius`: 양수
- `animations`: 상태와 방향별 애니메이션 객체

각 애니메이션 필드:

- `image`: 캐릭터 정의 폴더 기준 상대 경로이며 파일이 존재해야 함
- `frames`: 양의 정수
- `fps`: 0 이상의 수
- `loop`: 불리언

스프라이트 시트는 프레임을 가로로 배치한다. 이미지 높이는 `frameHeight`, 너비는 `frameWidth * frames`와 같아야 한다. 단일 정지 이미지는 `frames: 1`, `fps: 0`을 사용한다.

<a id="character-placement-format"></a>
## 캐릭터 배치 JSON

배치 로더는 [code.md](code.md#character-placement)에 있다.

### 현재 리소스 구조

- 프로젝트 리소스 루트: `resources/`
- 배치 파일: `resources/maps/world/chapter{n}/character_placements.json`
- 캐릭터 인덱스: `resources/characters/character_info.json`
- 캐릭터 정의: `resources/characters/{characterId}/character.json`
- 게임 시작 설정: `src/game_config.json`
- 월드맵 파일명은 `y_x.map`이지만 JSON의 좌표는 항상 명시적인 `{ "x": ..., "y": ... }`를 사용한다.

### 배치 JSON 형식

- 파일은 `resources/maps/world/chapter{n}/character_placements.json`이다. 챕터는 폴더 이름이고, 루트에 `chapter{n}` 키는 없다.
- `chapters` 래퍼와 `schemaVersion`은 사용하지 않는다.
- 열 챕터는 `game_config.json`의 `startMap.chapter`다.
- `playerStart`에는 `position`과 `direction`만 있다.
- 주인공 `characterId`는 배치 파일에서 읽지 않고 `src/game_config.json`의 `character.id`를 사용한다.
- 시작 맵 좌표는 `src/game_config.json`의 `startMap.x`, `startMap.y`를 사용한다.
- `maps`의 각 원소는 `map` 좌표와 `actors` 배열을 가진다.
- 각 NPC는 `instanceId`, `characterId`, `position`, `direction`, `state`, `collision`, `enabled`, `interactionId`를 가진다.
- `cell`, `behavior`, `schemaVersion`, `chapters` 필드를 새로 추가하지 않는다.
- `position`은 픽셀이 아니라 해당 맵 내부의 0 기반 타일 좌표다.

### 현재 데이터로 확인할 결과

- Chapter 1 시작 맵: `(0, 0)`
- 주인공 시작 위치: `(2, 8)`
- 주인공 시작 방향: `right`
- NPC 인스턴스: `ch1_west_gate_keeper_0001`
- NPC 캐릭터: `00000002`
- NPC 위치: `(5, 7)`
- NPC 방향 및 상태: `down`, `idle`
- NPC 충돌: 활성화

<a id="walk-sprites"></a>
## 주인공 보행 스프라이트

재생 규칙은 [code.md](code.md#walk-animation)에 있다.

### 현재 리소스

- 정의: `projects/sample/characters/00000001/character.json`
- 프레임 크기: 64 x 64px
- `idle`: `down`, `up`, `left`, `right`, 각 1프레임
- `walk`: `down`, `up`, `left`, `right`, 각 4프레임, 8fps, 반복
- 스프라이트 시트 프레임은 가로로 배치됨

<a id="npc-move"></a>
## NPC move 필드와 서문지기

이동 구현은 [code.md](code.md#npc-movement)에 있다.

### character.json의 move 필드 규격

#### 공통

- `move` 필드가 없으면 해당 캐릭터는 자동 이동하지 않는다.
- 플레이어 액터는 `move` 필드가 있어도 자동 이동하지 않는다.
- `speed`는 필수 양수 실수이며 단위는 초당 타일 수다.
- 이동 간격은 `1.0f / speed`초다.
- `type`, `intervalMs`, `idleChance` 필드는 허용하지 않는다.
- `route`와 `radius` 중 정확히 하나만 있어야 한다.
- 알 수 없는 필드는 기존 JSON 로더와 동일하게 오류로 처리한다.

#### 경로 이동

- 허용 필드: `speed`, `route`, `loop`
- `route`는 `{ "x": int, "y": int }` 객체 배열이다.
- 좌표는 배치 JSON의 최초 `position`을 기준으로 한 상대 타일 좌표다.
- route는 2개 이상의 원소를 가져야 한다.
- 첫 원소는 반드시 `(0, 0)`이어야 한다.
- 연속한 두 원소의 맨해튼 거리는 정확히 1이어야 한다.
- `loop`는 필수 boolean이다.
- `loop == true`이면 마지막 원소와 첫 원소의 맨해튼 거리도 정확히 1이어야 한다.
- `loop == false`이면 마지막 위치에 도착한 후 `idle`로 정지한다.

#### 무작위 이동

- 허용 필드: `speed`, `radius`
- `radius`는 0 이상의 정수이며 최초 배치 위치 기준 최대 맨해튼 거리다.
- 매 이동 시점에 상하좌우 중 하나를 고른다.
- 후보가 radius를 벗어나거나 막혀 있으면 이동하지 않고 다음 이동 시점까지 기다린다.
- `radius == 0`은 유효하지만 실제로 이동하지 않는다.

### 현재 서문지기 검증 데이터

- 캐릭터 ID: `00000002`
- 인스턴스 ID: `ch1_west_gate_keeper_0001`
- 최초 배치 위치: `(5, 7)`
- speed: `0.8` 타일/초
- 실제 경로: `(5,7) -> (6,7) -> (7,7) -> (6,7) -> (5,7) ...`
- 경로는 길을 막지 않는 풀 타일 안에서 반복한다.

<a id="character-generation"></a>
## 캐릭터 생성 프로세스

### 제작 순서

1. 캐릭터의 역할과 외형을 정하고, 기존 주인공·서문지기와 나란히 볼 때의 크기와 픽셀 밀도를 기준으로 삼는다.
2. 로컬 Pixel Party XL Diffusers(7861)에서 정면 후보를 여러 시드로 생성한다. 서버 시작, 설정 파일, dry-run, 실행 명령은 [캐릭터 이미지 생성](#forge-character)를 따른다.
3. 후보를 비교해 사용자에게 정면 시안 한 장을 선택받는다. 선택한 시안으로 정면을 보정하고 후면과 오른쪽 측면을 제작한다. 좌우 비대칭 요소가 없다면 오른쪽을 뒤집어 왼쪽을 만든다.
4. 방향별 idle은 64×64 RGBA, walk는 서로 다른 64×64 프레임 4개를 가로로 배치한 256×64 RGBA(8fps)로 정리한다. 보행 동작은 로컬 편집을 우선하고 필요할 때 내장 이미지 편집을 사용한다.
5. 투명 여백을 제외한 실제 높이 약 60px, 발 기준선, 방향별 축척과 팔레트, 보행 프레임 차이, JSON 경로를 확인한다.
6. 최종 승인 후 등록하거나 교체한다. 승인 및 정리는 [Forge 리소스 제작 규칙](#forge-workflow)을 따른다.

### 공통 스타일

#### 기본 비율

- 기본 캐릭터 프레임: 64 x 64px
- 전체 키: 약 2.2등신
- 머리 높이: 전신 높이의 약 43~46%
- 몸통, 팔, 다리는 짧고 압축된 오버월드형 체형
- 발은 프레임 아래쪽에 맞추고 머리카락 위에는 최소 여백을 남김

#### 시각 스타일

- 고전 일본식 JRPG 오버월드 캐릭터처럼 작은 화면에서도 강한 실루엣을 사용
- 선명한 픽셀 덩어리, 제한된 색상, 단단한 외곽선
- 이미지 스무딩과 흐린 안티앨리어싱을 사용하지 않음
- 대기와 보행, 모든 방향에서 머리 크기와 몸 비율을 동일하게 유지
- 특정 게임의 캐릭터, 의상, 얼굴이나 스프라이트는 복제하지 않음

#### 애니메이션

- 방향: `down`, `up`, `left`, `right`
- 보행: 방향별 가로 4프레임, 8fps, 반복 재생
- 좌우 방향은 가능하면 동일한 원본의 반전을 사용해 크기와 동작을 일치시킴
- 보행 중 팔과 다리는 서로 반대로 움직이고, 통과 자세에서 몸이 가볍게 상하 이동

#### 안전 기준

- 모든 캐릭터는 완전히 착의
- 성적 요소, 노출, 페티시 의상과 선정적인 자세를 사용하지 않음
- 어린 인상과 성적 표현을 결합하지 않음

#### 승인 기준 이미지

- 64 x 64 샘플: `resources/characters/samples/protagonist_mgqp_ratio_sample.png`
- 고해상도 원본: `resources/characters/samples/protagonist_mgqp_ratio_sample_source.png`

### Chapter 1 주민 프롬프트

Chapter 1 대사 리소스에 등록되어 있으나 아직 이미지 후보가 없는 마을 주민 3명의 픽셀 아트 생성용 프롬프트입니다. 외형 세부 설정은 대사의 역할과 프로젝트 캐릭터 스타일 가이드에 맞춘 시안입니다.

#### 공통 아트 방향

- 게임 내 캐릭터 리소스와 같은 부드러운 픽셀 아트, 제한된 색상, 선명한 픽셀 경계
- 한 캐릭터만 정면(아래 방향)으로 서 있는 64×64 프레임
- 캐릭터는 프레임 중앙에 전신이 들어오고, 짧은 팔다리와 큰 머리 비율을 유지
- 숲 마을 주민다운 실용적인 옷과 차분한 자연색 팔레트
- 배경, 바닥 그림자, 소품, 글자, UI 없이 캐릭터만 표현
- 기존 캐릭터 스타일 참고: `resources/characters/00000002/previews/idle_down.png`

#### 1. 마을 여성 주민 01

리소스 ID: `ch1_villager_woman_01`

#### Positive prompt

```text
single full-body female villager character sprite for a cozy forest RPG, front view facing down, friendly but worried expression, adult village woman with chestnut brown hair tied in a simple low bun, modest sage green dress with a cream apron, practical brown shoes, a small folded cloth pouch at her waist, warm natural muted colors, compact chibi proportions with a large head and short limbs, soft detailed pixel art matching a classic Japanese JRPG game sprite, clean hard pixel edges, limited palette, centered on a 64x64 frame, character only, transparent background
```

#### Negative prompt

```text
multiple characters, side view, back view, portrait crop, cut off feet, realistic human, 3D, anime illustration, smooth gradients, antialiasing, blurry pixels, ornate dress, armor, weapon, large props, flowers, text, logo, watermark, scenery, floor, cast shadow, frame border
```

#### 2. 마을 여성 주민 02

리소스 ID: `ch1_villager_woman_02`

#### Positive prompt

```text
single full-body female villager character sprite for a cozy forest RPG, front view facing down, thoughtful and quietly cautious expression, adult village woman with dark auburn shoulder-length hair partly covered by a simple muted blue-gray headscarf, dusty rose blouse, dark olive skirt and a small beige shawl, practical brown shoes, understated clothing of a rural forest village, warm natural muted colors, compact chibi proportions with a large head and short limbs, soft detailed pixel art matching a classic Japanese JRPG game sprite, clean hard pixel edges, limited palette, centered on a 64x64 frame, character only, transparent background
```

#### Negative prompt

```text
multiple characters, side view, back view, portrait crop, cut off feet, realistic human, 3D, anime illustration, smooth gradients, antialiasing, blurry pixels, noble clothing, armor, weapon, large props, flowers, text, logo, watermark, scenery, floor, cast shadow, frame border
```

#### 3. 마을 남성 주민 01

리소스 ID: `ch1_villager_man_01`

#### Positive prompt

```text
single full-body male villager character sprite for a cozy forest RPG, front view facing down, alert and uneasy expression as if he heard something on the forest path, adult village man with short dark brown hair, simple muted blue-gray work shirt, weathered brown vest, olive trousers, leather belt and sturdy brown boots, practical rural clothing with no weapons, warm natural muted colors, compact chibi proportions with a large head and short limbs, soft detailed pixel art matching a classic Japanese JRPG game sprite, clean hard pixel edges, limited palette, centered on a 64x64 frame, character only, transparent background
```

#### Negative prompt

```text
multiple characters, side view, back view, portrait crop, cut off feet, realistic human, 3D, anime illustration, smooth gradients, antialiasing, blurry pixels, guard uniform, armor, weapon, heroic pose, large props, flowers, text, logo, watermark, scenery, floor, cast shadow, frame border
```

#### Forge 실행 메모

`tools/forge/run_job.py`는 img2img 요청을 사용하므로 각 작업 JSON에 `init_image`, prompt, negative prompt, 출력 경로와 크기를 지정해야 합니다. 프로젝트 캐릭터 스타일을 맞출 때는 기존 하향 idle 스프라이트를 입력 이미지로 참고하고, Forge가 반환하는 배경을 실제 투명 PNG로 쓸 수 있는지 결과를 확인합니다.

권장 결과 크기는 캐릭터 한 명당 `64x64`입니다. 우선 후보 이미지를 `tools/forge/out/characters/`에 저장하고, 사용자 확인 전에는 `resources/characters/`의 기존 리소스를 덮어쓰지 않습니다.

<a id="forge-character"></a>
## 캐릭터 이미지 생성

이 문서는 GPT가 `map_tool`의 캐릭터 이미지를 만들 때 따라야 하는 **현재 검증된 절차**를 정리한 인수인계 문서다.
2026-12-07 기준으로 실제 실행해 확인한 내용만 적었다. 확인하지 못한 것은 "미검증"이라고 표시했다.

관련 문서:

- [Forge 리소스 제작 규칙](#forge-workflow): 타일·맵 리소스 작업 규칙 (승인·백업 규칙은 이 문서가 기준)
- [Forge 픽셀 아트 생성](#forge-pixel): 초기 방향 문서. 모델 설정이 이 문서와 다르면 **이 문서가 우선**한다.
- [캐릭터 생성 프로세스](#character-generation): 공통 스타일과 Chapter 1 주민별 프롬프트
- `tools/forge/diffusers_api/README.md`: 서버 설치·모델 파일 안내

---

### 1. 한눈에 보는 구조

```
GPT
 ├─ 작업 JSON 작성        tools/forge/jobs/*.json
 ├─ 스크립트 실행          tools/forge/*.py
 │     │
 │     └─ HTTP ──▶ Diffusers 서버 (127.0.0.1:7861)  ← Pixel Party XL UNet + SDXL base + fp16 VAE
 │                    ▲
 │                    └ Forge WebUI(7860)와는 별개 프로세스. 같은 GPU를 쓰므로 동시에 켜지 않는다.
 ├─ Forge 후보 비교 → 사용자 기본 후보 선택
 ├─ 내장 이미지 편집 → 정면 보정·후면·오른쪽 측면 최종화
 └─ 로컬 후처리 → 왼쪽 반전·64×64 정규화·걷기 시트 → (사용자 승인) → resources/characters/ 등록
```

- 이미지를 만드는 엔진은 **Forge WebUI가 아니라 `tools/forge/diffusers_api/server.py`** 다. Forge/A1111의 `/sdapi/v1/*` 모양만 흉내 낸다.
- 모델: SDXL 1.0 base의 텍스트 인코더·구조 + **Pixel Party XL의 UNet** + fp16 수정 VAE.
- Forge/Diffusers는 콘셉트와 정면 후보 탐색에 사용하고, 승인 후보의 최종 품질과 방향 이미지는 내장 이미지 편집으로 보완한다.
- 안전 규칙: **사용자 승인 전에는 `resources/`를 바꾸지 않는다.** Forge 결과는 `tools/forge/out/`에, 내장 이미지 편집 결과는 기본 생성 폴더 또는 승인 대기 폴더에만 둔다.

---

### 2. 환경

| 항목 | 값 |
|---|---|
| 프로젝트 루트 | `C:\projects\practice\map_tool` |
| GPU | RTX 4060 Laptop, VRAM 8GB (`enable_model_cpu_offload` 사용) |
| Forge 설치 루트 (`forgeRoot`) | `C:\projects\webui_forge_cu121_torch231`. `tools/forge/forge.config`(JSON)에서 읽는다. 우선순위는 환경 변수(`FORGE_ROOT`) > `forge.config` > 기본값 |
| 모델 폴더 (`diffuserDir`) | `<forgeRoot>\diffUser\`. 같은 `forge.config`에서 읽는다. 환경 변수는 `DIFFUSER_DIR` |
| 모델 파일 | `sd_xl_base_1.0.safetensors`(6.9GB), `diffusion_pytorch_model.safetensors`(Pixel Party UNet 5.1GB), `sdxl.vae.safetensors`(335MB). 서버는 UNet 파일을 `diffUser`에서 직접 읽는다. 복사본은 없다 |
| UNet 구조 파일 (`unetConfig`) | `tools/forge/diffusers_api/pixel_party_unet/config.json`. `forge.config`에서 바꿀 수 있다. 가중치에는 구조 정보가 없어서 이 파일이 반드시 있어야 한다 |
| 서버 실행 파이썬 | Forge venv: `<forgeRoot>\webui\venv\Scripts\python.exe` (Python 3.10) |
| 스크립트 실행 파이썬 | 시스템 Python 3.9.0 |
| 시스템 Python에 설치한 패키지 | `pillow`, `rembg`, `onnxruntime` |
| 배경 제거 모델 | `<diffuserDir>\u2net.onnx` (176MB). `pixel_party_postprocess.py`가 `U2NET_HOME`을 `diffUser`로 잡는다. 파일이 없으면 rembg가 이 폴더에 자동으로 받는다 |

주의:

- `tools/`와 `resources/`는 `.gitignore`에 들어 있어 **git으로 동기화되지 않는다.** 다른 PC에서 작업하려면 따로 옮기고, 시스템 Python 패키지도 다시 설치해야 한다.
- 검색 도구(Grep 등)가 `.gitignore`를 따라 `tools/`를 건너뛴다. `tools/` 안을 검색할 때는 셸의 `grep -rn`을 쓴다.
- 모델 파일을 자동으로 내려받거나 교체하지 않는다. 필요하면 이름·크기·라이선스를 사용자에게 알리고 사용자가 설치한다.

#### 2.1 최근 변경 (2026-12-07)

GPT가 알아야 할 변경 사항이다. 이미지 생성 절차(섹션 5)와 API 사용법은 그대로다.

1. **경로 설정 파일:** 이 PC의 경로는 `tools/forge/forge.config`(JSON)에 있다. 키는 `forgeRoot`, `diffuserDir`, `unetConfig`다. 우선순위는 환경 변수 > `forge.config` > 기본값이다. 경로를 하드코딩하지 않는다.
2. **UNet 복사본 제거:** `tools/forge/diffusers_api/pixel_party_unet/local_model/`(약 5GB)은 더 이상 만들지 않는다. 서버는 `diffUser`의 원본을 직접 읽는다. 이 폴더가 없어도 서버는 정상이다.
3. **후처리 배경 제거 모델:** `u2net.onnx`는 `diffUser`에 있다. `pixel_party_postprocess.py`가 `U2NET_HOME`을 이 폴더로 잡는다.
4. **이전 결과물 삭제:** 2026-12-07에 `tools/forge/out/`의 `characters`, `diffusers`, `approval`을 지웠다. 현재 `out/diffusers/`에 보이는 파일은 이후 생성 결과다.
5. **서버 재시작:** 1~4번 중 로더 변경 후 서버를 재시작해 1024px txt2img 테스트가 정상 동작했다. 그 뒤에 `unetConfig` 설정 키를 추가했고, 실행 중인 서버는 이 변경 전 코드다. 기본 경로가 같아 동작은 같지만, 적용하려면 한 번 재시작한다(3.2).

---

### 3. 서버 다루기

#### 3.1 시작

```powershell
# 프로젝트 루트에서. 별도 창으로 띄우면 로그를 볼 수 있다.
Start-Process powershell -WorkingDirectory 'C:\projects\practice\map_tool' `
  -ArgumentList '-NoExit','-ExecutionPolicy','Bypass','-File','.\tools\forge\diffusers_api\run_server.ps1'
```

- 시작할 때 모델 약 12GB를 올린다. 이 PC에서는 몇 분 안에 `ready`가 된다.
- 준비 확인: `curl http://127.0.0.1:7861/health` → `"status":"ready"`, `"cuda":true`
- **Forge WebUI(7860)가 켜져 있으면 먼저 끈다.** 8GB VRAM으로 둘을 같이 쓰지 않는다.

#### 3.2 재시작 (코드를 고쳤을 때 필수)

실행 중인 서버는 옛 코드를 메모리에 들고 있다. `server.py`를 고치면 반드시 재시작한다.

```bash
PID=$(netstat -ano | grep ":7861" | grep LISTENING | awk '{print $5}' | head -1)
taskkill //PID $PID //F
# 이후 3.1의 시작 명령을 다시 실행하고 /health 가 ready 가 될 때까지 기다린다.
```

#### 3.3 엔드포인트

| 메서드 | 경로 | 설명 |
|---|---|---|
| GET | `/health` | 상태 확인 |
| GET | `/sdapi/v1/sd-models` | 현재 모델 한 개 반환 (run_job.py가 연결 확인에 사용) |
| POST | `/sdapi/v1/txt2img` | 텍스트로 생성 |
| POST | `/sdapi/v1/img2img` | 기존 이미지를 바탕으로 변형 (`init_images`, `denoising_strength`) |

공통 제한: 너비·높이는 64~1024이고 8의 배수, `steps` 1~80, `batch_size × n_iter`는 최대 4. img2img의 `denoising_strength`는 0.05~1.0.
서버는 결과를 `tools/forge/out/diffusers/`에도 저장한다(파일명 `pixel_party_*.png`, img2img는 `pixel_party_i2i_*.png`).

---

### 4. 스크립트 역할

모두 `tools/forge/` 아래에 있다.

| 파일 | 역할 |
|---|---|
| `run_job.py` | 작업 JSON 한 개를 서버로 보냄. `mode`가 `txt2img` 또는 `img2img`. `--dry-run` 지원 |
| `pixel_party_candidates.py` | 주민 job들 × 시드들을 txt2img 1024로 생성 → 후처리 → 비교 시트 |
| `pixel_party_postprocess.py` | 1024 결과 → 배경 제거 → 흰 번짐 제거 → 64×64 → 외곽선 |
| `npc_frames.py` | 구형 방향·걷기 img2img 실험 도구. 정면 고착과 배경 생성 문제로 기본 경로에서는 사용하지 않음 |
| `character_candidates.py` | **구버전.** Forge WebUI(7860, Animagine)용. 흰 배경 flood-fill 방식. 새 작업에는 쓰지 않는다 |

작업 JSON 예시는 `tools/forge/jobs/pixel_party_ch1_villager_*.json`을 따른다.

---

### 5. 표준 작업 순서

#### 5.1 후보 만들기 (txt2img)

1. 대상·크기·투명 배경 여부를 정리하고, 스타일 가이드와 기존 스프라이트를 확인한다.
2. 서버가 `ready`인지 확인한다.
3. `tools/forge/jobs/`에 job JSON을 만든다. [캐릭터 생성 프로세스](#character-generation)의 주민별 영문 프롬프트를 참고한다.
4. dry-run으로 확인한다.

   ```bash
   python tools/forge/pixel_party_candidates.py tools/forge/jobs/<job>.json --seeds 1001 1002 --dry-run
   ```

5. 실제 생성. 1024×1024 한 장에 약 35초.

   ```bash
   python tools/forge/pixel_party_candidates.py tools/forge/jobs/<job>.json --seeds 1001 1002
   ```

6. 비교 시트(`tools/forge/out/characters/pixel_party/comparison.png`)를 보고 후보를 평가한다. 모든 원본을 대화에 올리지 말고 시트 한 장만 본다.
7. 쓸 만한 후보를 `tools/forge/out/characters/approval/`에 복사하고, 사용자에게 승인을 요청한다.

#### 5.2 승인 후보 최종 보정과 방향 이미지

1. 사용자가 Forge 정면 후보 한 장을 선택한다.
2. 내장 이미지 편집으로 정면의 검은 얼룩, 배경, 윤곽과 팔레트를 한 번 보정한다.
3. 보정된 정면을 정체성 참고 이미지로 사용해 후면과 오른쪽 측면을 각각 한 번 생성한다.
4. 왼쪽은 오른쪽 이미지를 좌우 반전해 만든다.
5. 네 방향 모두 최대 56×60 안에 맞추고, 발 위치를 62행으로 통일한 64×64 RGBA 이미지로 정규화한다.
6. 방향별 걷기 시트는 256×64로 만들며, 우선 로컬 픽셀 변형을 사용한다. 고품질 동작 생성이 꼭 필요한 경우에만 추가 이미지 편집을 사용한다.
7. 내부 순수 검은 픽셀, 반투명 테두리, 방향별 축척 차이와 의상 불일치를 검사한다.

`npc_frames.py`의 방향 전환 img2img는 정면 고착과 배경 생성 문제가 확인되어 기본 경로로 사용하지 않는다.

#### 5.3 승인과 등록

1. 사용자가 후보를 고르고 **명시적으로 승인**한다.
2. 등록 방법은 7절을 따른다. 등록 전에 `character_info.json`을 백업한다.
3. 최종 검증 후 Forge 후보, 비교 프리뷰, 내장 편집 중간 원본과 승인용 복사본을 삭제하고 실제 사용 이미지와 필요한 JSON만 남긴다.
4. 결과를 보고한다: Forge 후보 설정, 내장 편집 사용 횟수, 파일 경로, 검증 결과와 남은 문제.

---

### 6. 이미지 규격과 후처리 값

| 항목 | 값 | 근거 |
|---|---|---|
| 프레임 | 64×64 | `character_info.json`의 `frameWidth/Height` |
| 캐릭터 높이 | 60px | 기존 스프라이트 점유 영역 (위 3px ~ 아래 63px) |
| 발 위치 | 아래에서 62번째 줄 (`BOTTOM_ROW = 62`) | 기존 스프라이트와 동일 |
| 최대 너비 | 56px | |
| 걷기 시트 | 가로 4프레임, 256×64 | `frames: 4`, `fps: 8` |
| 생성 해상도 | **1024×1024** | 7절 교훈 참고 |
| 배경 | 흰색으로 생성 후 rembg로 제거 | 7절 교훈 참고 |
| 축소 방식 | BOX 평균 후 알파를 128 기준으로 이진화 | 부드러운 가장자리를 없애기 위함 |
| 흰 번짐 제거 | 투명 영역에서 30px 이내의 흰색 계열 픽셀을 지움 (`HALO_REACH`) | 눈 흰자는 지워지지 않음을 확인 |
| 외곽선 | 1px, 색 `(40, 26, 28)` | 기존 서문지기 스프라이트가 짙은 외곽선을 가짐 |

기존 `00000002` 스프라이트는 부드러운 축소를 썼지만, 새 후처리는 BOX + 알파 이진화 + 외곽선을 쓴다. 두 방식이 섞인 상태이므로 같은 화면에 놓고 비교할 때 질감 차이가 보일 수 있다.

---

### 7. 검증된 교훈

#### 지켜야 할 것

1. **128×128로 생성하지 않는다.** 이 모델은 128px에서 색 얼룩 노이즈만 나온다. 512는 사람은 나오지만 장면 전체를 그린다. **1024가 기준**이다.
2. **프롬프트의 `transparent background`는 `plain solid white background`로 바꾼다.** Stable Diffusion은 투명 배경을 만들지 못한다. `pixel_party_candidates.py`가 자동으로 바꾼다.
3. 흰 배경을 요청해도 **모델이 따르지 않을 때가 있다.** 이를 대비해 배경 제거는 flood-fill이 아니라 rembg를 쓴다.
4. 후보는 **시드 여러 개**를 만든다. 같은 프롬프트에서도 성공률이 절반 정도였다(6장 중 3장 사용 가능).
5. 같은 시드·같은 프롬프트면 같은 결과가 나온다. 괜찮은 후보는 시드를 기록해 둔다.
6. 서버 코드를 고치면 재시작한다(3.2).

#### 실패한 방식 (반복하지 말 것)

| 시도 | 결과 | 비고 |
|---|---|---|
| 1024에서 캐릭터만 요청 | 선반·장식장 같은 **장면이 생성되는 경우** 있음 (6장 중 2장) | 부정 프롬프트에 `room, furniture, shelves, cabinet, scene, background objects`를 넣으면 줄어들 것으로 보이나 **미검증** |
| img2img로 정면 → 뒷모습·옆모습 | 모델이 정면을 유지하고 배경에 선반을 그림. 배경 제거가 몸을 같이 잘라내 **머리만 남음** | strength 0.6에서 실패. 방향 전환은 현재 파이프라인으로 불가 |
| img2img strength 0.3으로 걷기 프레임 | 정면은 거의 정지 상태, 다리가 가늘게 나오는 경우도 있음 | 포즈 제어(ControlNet 등)가 없어서 동작 차이를 보장할 수 없음 |
| Animagine XL로 픽셀 스프라이트 | 색이 탁하고 윤곽이 약함 | 픽셀 작업의 기본 모델로 쓰지 않는다 |
| 로드된 UNet 파일만 체크포인트 폴더에 넣기 | 텍스트 인코더·VAE가 없어 사용 불가 | 서버가 base 체크포인트와 조합해서 해결 |

#### 후처리에서 확인된 것

- 외곽선과 흰 번짐 제거를 넣자 기존 스프라이트와 비슷한 외곽선 느낌이 나왔다.
- 캐릭터 폭은 기존 서문지기(약 37px)보다 좁게(등록된 두 주민은 19~23px, 테스트 후보는 26px) 나온다. 체형 비율은 모델이 정하므로 후처리로 맞추지 않는다.

---

### 8. 현재 상태 (2026-12-07)

- 2026-12-07에 `tools/forge/out/`의 `characters/`, `diffusers/`, `approval/`, `diagnostic_img2img.png`를 모두 삭제했다. 이전 후보와 승인본은 더 이상 없다. `tools/forge/out/guides/`는 이번 작업과 무관해 남겼다.
- 아래 표는 `resources/characters/`에 이미 등록된 상태다. 등록 데이터는 그대로 두었다.
- 이미지는 처음부터 다시 생성한다. 기존 등록(`00000003`, `00000004`)을 새 결과로 덮어쓰기 전에는 반드시 사용자 승인을 받는다.

| 캐릭터 | ID | 상태 |
|---|---|---|
| 마을 여성 주민 01 | `00000003` | 등록 완료. 정면 idle + 정면 walk. 걷기는 치마가 빠지고 다리가 가늘게 나와 품질 낮음 |
| 마을 여성 주민 02 | `00000004` | 등록 완료. 정면 idle + 정면 walk. 걷기는 프레임 차이가 거의 없음 |
| 마을 남성 주민 01 | 미등록 | 승인 후보 없음. 6장 중 한 장은 장면, 한 장은 여성처럼 보임. 재생성 필요 |

남은 일:

1. 남성 주민 재생성 (부정 프롬프트에 장면 요소 추가, 시드 추가)
2. 뒷모습·옆모습 프레임 확보 (현재 파이프라인으로 불가. 수작업 보완이나 다른 방식 필요)
3. 걷기 품질 개선
4. 맵 배치 (`resources/maps/world/chapter{n}/character_placements.json`)와 대사 연결 (`dialogueSetId`)
5. 게임 실행으로 로딩 확인 (아직 C++ 빌드·실행으로 확인하지 않음)

---

### 9. 리소스 등록 방법

#### 9.1 구조

```
resources/characters/
  character_info.json          ← 색인 (여기에 항목 추가)
  <8자리 숫자 ID>/
    character.json             ← 정의
    sprites/idle/<방향>.png    ← 64×64
    sprites/walk/<방향>.png    ← 256×64 (4프레임)
```

- ID는 **숫자만으로 된 8자리 문자열**이어야 하고 중복되면 안 된다. 다음 빈 번호를 쓴다(현재 `00000005`부터 사용 가능).
- 프롬프트 문서의 `ch1_villager_woman_01` 같은 이름은 작업 이름이며 캐릭터 ID가 아니다.

#### 9.2 `character.json`

`00000002/character.json`을 그대로 본뜬다. 필드: `id`, `name`, `defaultState`(`idle`), `defaultDirection`(`down`), `anchor [32, 60]`, `collisionRadius 14.4`, `move {speed 1, radius 5}`, `animations`.

애니메이션 항목:

- idle: `frames 1`, `fps 0`, `loop true`
- walk: `frames 4`, `fps 8`, `loop true`
- 이미지 크기는 `64 × frames`, `64`와 같아야 한다.

#### 9.3 방향 이미지가 없을 때 (중요)

게임은 `Character::animation(pose, facing)`에서 해당 조합이 없으면 **오류를 내고 멈춘다.** 대화 중 NPC가 주인공을 향하는 기능이 방향을 요청하기 때문에, 방향이 비어 있으면 위험하다.

그래서 임시로 `up`, `left`, `right` 항목이 **정면(`down`) 이미지 파일을 가리키게** 한다. 오류는 피하지만 NPC가 방향을 바꾸지 않는다. 실제 방향 이미지가 생기면 해당 항목의 `image`만 바꾸면 된다.

#### 9.4 등록 절차

1. `resources/characters/backups/<작업이름>_<날짜>/`에 `character_info.json`을 복사해 백업한다.
2. 새 ID 폴더와 `character.json`, 스프라이트를 만든다.
3. `character_info.json`의 `characters` 배열 끝에 `{id, name, definition}`을 추가한다.
4. 검증한다: JSON 문법, `definition` 경로, 모든 `image` 파일 존재, 이미지 크기가 `64 × frames`와 같은지, 기존 캐릭터가 그대로인지.
5. C++ 코드는 사용자가 따로 허용하기 전에는 바꾸지 않는다.

---

### 10. 문제 해결

| 증상 | 원인 / 해결 |
|---|---|
| `Cannot reach Forge API` | 서버가 꺼져 있다. 3.1로 시작하고 `/health`를 확인한다. |
| 서버가 시작 중 멈춤 (`FileNotFoundError`) | 모델 파일 경로 확인. `diffUser` 폴더에 3개 파일이 있어야 한다. VAE가 없으면 `server.py`가 안내 메시지를 낸다. |
| 결과가 색 얼룩 노이즈 | 해상도가 너무 작다. 1024로 올린다. |
| 캐릭터 대신 선반·방이 나옴 | 시드를 바꾸고 부정 프롬프트에 장면 요소를 추가한다. |
| 배경 제거 후 몸 일부가 사라짐 | 배경에 물체가 있어서 rembg가 몸과 같이 잘랐다. 원본에서 배경이 깨끗한지 먼저 본다. |
| 머리 주변에 흰 테두리가 남음 | `pixel_party_postprocess.py`의 `HALO_REACH`를 조정한다(현재 30). |
| `HTTP 400 ... width/height` | 64~1024, 8의 배수인지 확인한다. |
| 서버 출력이 `tools\tools\...`에 저장됨 | 옛 버그(`ROOT`가 `parents[2]`). 수정했으므로 서버를 재시작한다. |
| 생성이 너무 느림 | 1024 한 장이 약 35~45초다. 정상이다. 한 번에 한 장씩 보낸다. |

---

### 11. 보고 형식

작업이 끝나면 아래만 간단히 보고한다.

- 사용 모델과 해상도, 시드
- 결과 파일 경로와 비교 시트 경로
- 후보별 한 줄 평가 (사용 가능 / 약함 / 실패와 이유)
- `resources/`를 건드렸는지 여부
- 남은 문제와 사용자에게 필요한 결정

<a id="battle-stage"></a>
## 전투 스테이지 JSON

전투 규칙은 [code.md](code.md#battle-system)에 있다.

### 12. 전투 스테이지 데이터

권장 경로:

```text
resources/battles/
  battle_info.json
  stages/ch1_first_battle.json
  units/unit_info.json
  skills/skill_info.json
```

스테이지 예시:

```json
{
  "id": "ch1_first_battle",
  "chapter": 1,
  "map": { "x": 0, "y": 1 },
  "playerDeployArea": [[2, 7], [3, 7], [2, 8], [3, 8]],
  "units": [
    {
      "instanceId": "enemy_bandit_01",
      "combatId": "bandit_lv1",
      "actorId": "00000005",
      "team": "enemy",
      "position": [12, 6],
      "direction": "left"
    }
  ],
  "victory": { "type": "eliminateTeam", "team": "enemy" },
  "defeat": { "type": "unitDefeated", "instanceId": "player_leader" },
  "rewards": { "exp": 100, "gold": 50 }
}
```

로더는 알 수 없는 필드, 중복 ID, 맵 밖 좌표, 진입 불가 배치, 중복 점유, 존재하지 않는 참조를 즉시 거부한다. 현재 프로젝트의 JSON 로더가 사용하는 엄격한 검증 방식을 그대로 따른다.

<a id="battle-map-pool"></a>
## 전투 맵 풀과 map.json

선택 규칙과 로더는 [code.md](code.md#battle-map-pool-behavior), [code.md](code.md#battle-map-pool-code)에 있다.

### 리소스 배치

```text
resources/battles/
  map_pool.json                 # 풀·태그·후보 목록
  maps/
    plain_01/
      map.json                  # 보드·스폰·타일 참조
      (선택) preview.png
    forest_01/
      map.json
    corridor_01/
      map.json
```

타일 이미지는 필드와 동일한 `resources/maps` 타일 ID를 재사용해도 되고, 전투 전용 타일 세트를 둬도 된다. 어느 쪽이든 `map.json`이 참조를 명시한다.

### map_pool.json

```json
{
  "version": 1,
  "defaultPool": "field_encounter",
  "pools": {
    "field_encounter": {
      "maps": ["plain_01", "forest_01", "corridor_01"]
    },
    "forest_only": {
      "maps": ["forest_01"]
    }
  },
  "maps": {
    "plain_01": {
      "path": "maps/plain_01/map.json",
      "tags": ["open", "default"]
    },
    "forest_01": {
      "path": "maps/forest_01/map.json",
      "tags": ["forest", "default"]
    },
    "corridor_01": {
      "path": "maps/corridor_01/map.json",
      "tags": ["corridor"]
    }
  }
}
```

검증:

- `version`은 현재 `1`만 허용한다.
- `pools.*.maps`의 모든 id가 `maps`에 있어야 한다.
- `defaultPool`이 `pools`에 있어야 한다.
- `maps.*.path` 파일이 존재해야 한다.
- 빈 풀은 거부한다.
- 한 풀 안의 중복 map id와 한 맵의 중복 태그는 거부한다.
- `path`는 canonical 경로로 확인하며 `resources/battles/` 밖으로 나갈 수 없다.
- 알 수 없는 키 거부.

### 전투 맵 JSON (`map.json`)

```json
{
  "version": 1,
  "id": "plain_01",
  "size": [8, 8],
  "tileCatalog": "field",
  "defaultMoveCost": 1,
  "tiles": [
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"],
    ["00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059", "00000059"]
  ],
  "blocked": [
    [1, 1],
    [3, 4]
  ],
  "moveCosts": [
    { "cell": [2, 2], "cost": 2 }
  ],
  "playerSpawns": [
    [1, 6],
    [2, 6]
  ],
  "enemySpawns": [
    [6, 1],
    [5, 1]
  ],
  "requireSpawnConnectivity": true
}
```

규격:

- `version`은 현재 `1`만 허용한다.
- `id`는 폴더/풀 항목과 일치.
- `size`는 `[width, height]`, 둘 다 양수. 권장 초기 범위 6~12.
- `tileCatalog`는 타일 id를 해석할 카탈로그다. 초기에는 `field`만 허용하고 `resources/maps/map_info.json`의 타일 id를 재사용한다. 향후 전투 전용 카탈로그를 추가할 수 있다.
- `tiles`는 `height`행 × `width`열. 각 원소는 카탈로그에 존재하는 타일 id 문자열이어야 하며 `null`과 빈 문자열은 거부한다. 렌더용이다.
- `blocked`는 진입 불가 셀 목록. `BattleBoard::setEnterable(cell, false)`.
- `defaultMoveCost`와 `moveCosts.*.cost`는 1 이상의 정수다. `moveCosts`는 선택이며 없으면 `defaultMoveCost`를 사용한다.
- `blocked`와 `moveCosts` 안의 좌표 중복은 거부한다. blocked 셀에 moveCost를 지정하는 것도 거부한다.
- `playerSpawns` / `enemySpawns`는 각각 1개 이상. 셀은 맵 안·진입 가능·서로 겹치지 않음.
- `requireSpawnConnectivity`는 선택이며 기본값은 true다. true이면 첫 아군 스폰과 첫 적 스폰이 같은 진입 가능 연결 성분에 있어야 한다.
- 1v1 접촉 전투는 각 스폰 목록의 첫 칸을 사용한다. 다수 유닛은 목록 순서대로 배치하며 런타임에 `spawn 수 >= 참전 유닛 수`를 검증한다.

`tiles`와 `blocked`가 모순되면(막힌 칸에 스폰 등) 로드 실패.

### 샘플 맵 제작 가이드

- 크기 8×8 전후, 중앙에 소량 장애물.
- 아군 스폰은 한쪽 변, 적 스폰은 반대쪽 변.
- `open`: 장애물 적음. `corridor`: 통로형. `forest`: 이동비 2 칸 섞기.
- 필드 타일 id를 재사용할 경우, 없는 id는 로드 실패로 드러나게 한다.

<a id="battle-tiles"></a>
## 전투 타일과 절벽 이미지

전투 쿼터뷰 구현은 [code.md](code.md#isometric-battle)에 있다.

### 6. 타일과 절벽 리소스 계약

대각선 바닥 타일은 기본적으로 `64×32` 투명 PNG를 사용한다.

```text
resources/battles/
  tile_catalog.json
  tiles/
    grass_top.png
    dirt_top.png
    stone_top.png
    water_top.png
    cliff_front_left.png
    cliff_front_right.png
    slope_front_left.png
    slope_back_left.png
```

실제 활성 경로 이름은 기존 `resources/battles`를 유지해도 되지만 전환 중에는 별도 경로에서 검증한 뒤 교체한다.

절벽 측면은 높이 한 단에 해당하는 조각으로 만들고 높이 차이만큼 반복 렌더링한다. 모든 높이 조합을 별도 이미지로 만들지 않는다.

화면에서 보이는 앞쪽 두 면만 기본 렌더링한다.

- 논리 `+x` 쪽 경계: 화면 우하단 측면
- 논리 `+y` 쪽 경계: 화면 좌하단 측면

타일 카탈로그는 바닥 이미지와 절벽/경사 보조 이미지를 구분해 로드한다. 누락된 보조 이미지에 대해 조용히 정사각형 타일로 폴백하지 않는다.

리소스 제작 전 코드 테스트를 위해 procedural diamond `sf::ConvexShape`를 사용할 수 있지만, 디버그 전용 경로로 제한하고 최종 리소스 누락을 숨기지 않는다.

<a id="field-direction"></a>
## 필드 캐릭터 대각선 방향 파일

필드 쿼터뷰 구현은 [code.md](code.md#isometric-world)에 있다.

### 7. 필드 캐릭터 리소스와 방향 매핑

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

### 필드 캐릭터 보행 기준점

등록된 필드 캐릭터 6종은 `character.json`의 `idle`과 `walk`에 방향별 `frameAnchors`를 둔다. 각 항목은 64×64 프레임 안에서 몸통 중심의 가로 좌표와 지면을 딛는 발바닥의 세로 좌표를 담은 `[x, y]`다. 앞·뒤 원본과 좌우 반전 모두 이 점을 타일의 발 위치에 맞춘다.

시트를 교체할 때는 대기에서 첫걸음으로 넘어가는 순간과 마지막 걸음에서 첫 프레임으로 돌아가는 순간을 함께 확인한다. `frameAnchors`의 항목 수는 `frames`와 같아야 하며, 생략한 애니메이션은 캐릭터 기본 `anchor`를 사용한다.

<a id="goblin-motion"></a>
## 고블린 전투 모션

### 목적

기존 고블린 캐릭터의 외형을 유지하면서 전투용 `battle_attack`, `battle_hurt` 애니메이션을 제작하고 프로젝트 캐릭터 리소스에 등록한다.

이 문서는 고블린 1번(`00000005`) 제작 결과를 기준으로 작성한 재사용 가능한 이미지 생성·후처리 지시서다.

### 최종 리소스 계약

```text
resources/characters/<characterId>/sprites/
  battle_idle/
    down.png
    up.png
    left.png
    right.png
  battle_attack/
    down.png
    up.png
    left.png
    right.png
  battle_hurt/
    down.png
    up.png
    left.png
    right.png
```

- 방향: `down`, `up`, `left`, `right`
- 최종 시트 크기: 방향별 `256×64` RGBA PNG
- 프레임: 가로 4개, 프레임당 `64×64`
- 배경: 완전 투명
- 앵커: 캐릭터 JSON의 기존 `[32, 60]` 유지
- 공격: `8fps`, `loop: false`
- 피격: `10fps`, `loop: false`
- 좌우는 가능한 한 같은 동작의 반전 관계를 유지한다.

### 참조 이미지 선택

이미지 생성 시 최대한 다음 순서로 참조한다.

1. 해당 캐릭터의 `battle_idle` 네 방향
2. 승인된 전투 공격 이미지가 있다면 무기·전투 자세 보조 참조로 한 장
3. 참조 입력 수가 제한되면 필드 `idle`보다 `battle_idle`을 우선한다.

참조 이미지는 캐릭터의 정체성, 의상, 무기, 팔레트, 체형과 방향을 고정하는 용도다. 참조 시트의 애니메이션 상태를 직접 변경하거나 공유 객체로 사용하지 않는다.

### 공통 생성 형식

한 번에 다음 구조의 마스터 시트를 생성한다.

```text
4열 × 4행 정사각형 마스터

열: 프레임 1, 2, 3, 4
행: down, up, left, right
```

각 셀에는 캐릭터 한 명만 있어야 한다. 셀 구분선, 여백용 프레임, 설명 문자, 숫자를 넣지 않는다.

생성 모델이 정확한 64×64를 만들도록 요구하기보다 고해상도 4×4 마스터를 만든 뒤 로컬에서 결정론적으로 분리·축소한다.

### 고블린 공격 모션 생성 프롬프트

```text
Use case: stylized-concept
Asset type: production pixel-art RPG battle attack sprite-sheet master

Create one exact 4-column by 4-row attack sprite sheet for the same
club-equipped green goblin shown in the reference images.

Rows from top to bottom:
down/front, up/back, left, right.

Columns:
1. ready stance and anticipation
2. pull the wooden club back or raise it overhead
3. strong impact swing
4. partial recovery while pulling the club back toward battle idle

Preserve exactly the same goblin identity, bright green skin,
enormous pointed ears, long nose, brown sleeveless tunic and trousers,
boots, compact chibi proportions, pixel density and limited palette.
Keep exactly one wooden club in hand through all frames.

All four frames must be visibly different and form one smooth
non-looping attack. The fourth frame must be a recovery pose,
not a duplicate of the first frame.
Left and right rows must be mirrored equivalents.

Use crisp classic Japanese JRPG pixel art with hard pixel clusters.
Use a fully transparent background.
Keep character scale and feet baseline consistent in all cells.

Do not add blood, a target, damage effects, stars, sparkles,
impact flashes, motion lines, dust, shadows, text, numbers,
borders, separators, watermarks, extra weapons or extra objects.
Do not crop ears, club or feet.
```

#### 공격 프레임 의미

```text
1. 준비
2. 백스윙 또는 머리 위로 들어 올림
3. 타격 순간
4. 대기 자세로 돌아가는 중간 회복
```

공격 판정과 타격 이펙트는 캐릭터 시트에 넣지 않는다. 실제 타격 시점은 전투 이벤트/연출 계층이 3번 프레임에 맞춰 처리한다.

### 고블린 피격 모션 생성 프롬프트

```text
Use case: stylized-concept
Asset type: production pixel-art RPG battle hurt sprite-sheet master

Create one exact 4-column by 4-row sprite sheet showing the same
club-equipped green goblin taking non-graphic battle damage.

Rows from top to bottom:
down/front, up/back, left, right.

Columns:
1. immediate impact flinch, already visibly reacting
2. head and torso recoil backward while the arms loosen
3. maximum recoil and crouched loss of balance
4. partial recovery while regaining balance, not yet back to idle

Preserve exactly the same goblin identity, bright green skin,
enormous pointed ears, long nose, brown sleeveless tunic and trousers,
boots, compact chibi proportions, pixel density and limited palette.
Keep exactly one wooden club in the goblin's hand through every frame.

The first frame must react immediately; do not use an unchanged idle
pose as frame one. All four frames must be visibly different and form
one smooth non-looping hurt animation. Keep the facing direction of
each row. Left and right rows must be mirrored equivalents.

Use crisp classic Japanese JRPG pixel art with hard pixel clusters.
Use a fully transparent background.
Keep character scale and feet baseline consistent in all cells.

Do not add an attacker, blood, wounds, stars, sparkles, explosions,
impact flashes, smoke, motion lines, dust, numbers, text, shadows,
borders, separators, watermarks or extra objects.
Do not crop ears, club or feet.
```

#### 피격 프레임 의미

```text
1. 즉시 움찔
2. 충격으로 뒤로 밀림
3. 최대 경직·균형 상실
4. 자세를 되찾기 시작하는 회복
```

피격 시트에 공격자나 타격 효과를 합성하지 않는다. 점멸, 흔들림, 대미지 숫자와 파티클은 전투 Renderer/Presentation에서 별도로 처리한다.

### 효과·잔여 픽셀 정리 프롬프트

생성 모델이 마스터 시트 사이에 폭발, 연기, 반짝임이나 잔여 픽셀을 추가했다면 캐릭터를 다시 생성하지 말고 다음 정밀 편집을 한 번 수행한다.

```text
Preserve all 16 character sprites, their poses, positions, scale,
costumes, faces, weapons and the exact 4-column by 4-row arrangement.

Remove every non-character visual effect and artifact from the entire
canvas: all explosion clouds, smoke, impact bursts, dust, glow,
sparkles, scribbles, debris and stray pixels between or around cells.

Replace every removed effect and artifact with genuine full transparency.
Keep only the 16 complete character sprites.
Do not redraw, move, resize, crop, recolor or restyle any character.
Do not add shadows, borders, separators, text or new objects.
```

정밀 편집이 캐릭터 픽셀까지 크게 바꾸면 편집본 전체를 사용하지 않는다. 원본에서 분리된 효과만 로컬 후처리하거나 마스터를 다시 생성한다.

### 로컬 변환 규칙

1. 정사각형 마스터를 동일 크기의 4행 × 4열 셀로 나눈다.
2. 각 셀을 최근접 보간으로 `64×64`로 축소한다.
3. 같은 행의 네 셀을 왼쪽부터 연결해 `256×64`로 만든다.
4. 행 순서대로 `down.png`, `up.png`, `left.png`, `right.png`에 저장한다.
5. 스무딩, 선형 보간, 흐린 안티앨리어싱을 사용하지 않는다.
6. 최종 프레임의 발 기준선은 가능한 한 `y=59~60`에 맞춘다.
7. 무기와 귀가 셀 경계에서 잘리지 않았는지 확인한다.

### JSON 등록 예시

```json
"battle_attack": {
  "down": { "image": "sprites/battle_attack/down.png", "frames": 4, "fps": 8, "loop": false },
  "up": { "image": "sprites/battle_attack/up.png", "frames": 4, "fps": 8, "loop": false },
  "left": { "image": "sprites/battle_attack/left.png", "frames": 4, "fps": 8, "loop": false },
  "right": { "image": "sprites/battle_attack/right.png", "frames": 4, "fps": 8, "loop": false }
},
"battle_hurt": {
  "down": { "image": "sprites/battle_hurt/down.png", "frames": 4, "fps": 10, "loop": false },
  "up": { "image": "sprites/battle_hurt/up.png", "frames": 4, "fps": 10, "loop": false },
  "left": { "image": "sprites/battle_hurt/left.png", "frames": 4, "fps": 10, "loop": false },
  "right": { "image": "sprites/battle_hurt/right.png", "frames": 4, "fps": 10, "loop": false }
}
```

상태 이름은 프로젝트 전체에서 `battle_attack`, `battle_hurt`로 통일한다. 공격이나 피격 종료 후 `BattlePresentation`이 `battle_idle`로 복귀시킨다.

### 검증 체크리스트

- 네 방향 파일이 모두 존재한다.
- 모든 파일이 정확히 `256×64` RGBA PNG다.
- 방향별 네 프레임이 서로 다른 이미지다.
- 공격과 피격은 `loop: false`다.
- 첫 피격 프레임부터 반응이 보인다.
- 공격 4번과 피격 4번은 완전 대기가 아닌 중간 회복 자세다.
- 모든 프레임에서 몽둥이는 한 개만 존재하고 손에서 사라지지 않는다.
- 방향별 얼굴, 귀, 코, 의상과 체형이 유지된다.
- 발 위치와 캐릭터 축척이 프레임마다 과도하게 흔들리지 않는다.
- 배경, 워터마크, 폭발, 연기, 별, 글자와 프레임 구분선이 없다.
- `character.json`이 정상 파싱되고 이미지 크기가 `frameWidth * frames`와 일치한다.

### 고블린 1번 적용 결과

```text
resources/characters/00000005/sprites/battle_attack/*.png
resources/characters/00000005/sprites/battle_hurt/*.png
resources/characters/00000005/character.json
```

- `battle_attack`: 4방향 × 4프레임, 8fps, 비반복
- `battle_hurt`: 4방향 × 4프레임, 10fps, 비반복
- 기존 `battle_idle`: 4방향 × 4프레임, 4fps, 반복 설정 유지

<a id="tile-seam-art"></a>
## 타일 다이아몬드 실루엣

렌더 overlap과 줌 수정은 [code.md](code.md#tile-seam)에 있다.

#### 전략 A — 리소스 실루엣 보정 (권장 1순위)

- 활성 `resources/maps/images/*.png`의 다이아몬드 경계가 인접 타일의 경계와 맞닿도록 보정한다.
- 우선 다이아몬드 내부 방향으로 `1px alpha dilation/edge bleed`를 적용한다.
- 네 꼭짓점을 무조건 불투명하게 찍는 방식은 뾰족한 돌출 픽셀을 만들 수 있으므로 금지한다. 꼭짓점 하나의 alpha가 아니라 네 변 전체의 연속성과 인접 타일 합성 결과를 검사한다.
- 색상 bleed는 가장 가까운 내부 불투명 픽셀의 색을 사용하고 검은색·배경색을 새로 채우지 않는다.
- 변환 전 원본은 `resources/backup/` 아래 날짜 폴더에 복사한다.
- 보정 후 최소 grass/path/water/blocked와 특수 경사·절벽 샘플에서 경계 alpha 및 인접 합성 결과를 검증한다.

<a id="forge-workflow"></a>
## Forge 리소스 제작 규칙

이 문서는 `map_tool`의 이미지 리소스를 Forge로 저비용 초안 제작하고, 품질이 중요한 승인 후보만 내장 이미지 편집으로 최종화해 프로젝트에 적용하는 표준 절차를 정의한다.

### 역할 분담

- 사용자: `webui-user.bat`을 실행해 Forge API 서버를 켠다.
- GPT: 기존 리소스를 분석하고 Forge job JSON 작성, 후보 평가, 최종 이미지 편집과 프로젝트 적용을 담당한다.
- Forge: 로컬 GPU로 여러 콘셉트·시드 후보를 저비용으로 생성한다.
- 내장 이미지 편집: 사용자가 고른 후보 한 장의 품질 보정, 방향 변형과 일관성 유지를 담당한다.
- `tools/forge/run_job.py`: Forge API 호출, 결과 저장 및 타일 분할을 담당한다.

사용자가 별도로 허용하지 않는 한 C++ 소스코드는 수정하지 않는다.

### Forge 실행 조건

- Forge 경로: `C:\projects\webui_forge_cu121_torch231\webui`
- 실행 파일: `webui-user.bat`
- API 주소: `http://127.0.0.1:7860`
- Forge 실행 옵션에 `--api`가 포함되어 있어야 한다.
- API가 실행 중이 아니면 이미지 생성을 시도하지 않고 사용자에게 Forge 실행을 요청한다.

### 기본 혼합 작업 절차

1. Forge API가 실행 중인지 확인한다.
2. 기존 `resources` 이미지, JSON 구조, 타일 크기와 배치를 확인한다.
3. 재사용할 job 템플릿과 기존 스타일 참고 이미지를 선택한다.
4. `tools/forge/jobs/`에 작업별 job JSON을 작성하거나 수정한다.
5. 다음 명령으로 경로와 설정을 먼저 검사한다.

   ```text
   python tools/forge/run_job.py <job.json> --dry-run
   ```

6. 이상이 없으면 실제 생성을 실행한다.

   ```text
   python tools/forge/run_job.py <job.json>
   ```

7. Forge에서는 콘셉트와 실루엣을 판단할 수 있는 후보만 만들고, 방향별 이미지나 전체 애니메이션을 반복 생성하지 않는다.
8. 결과와 분할 타일은 사용자 승인 전까지 `tools/forge/out/`에만 저장한다.
9. 후보가 여러 개면 축소된 비교 프리뷰 한 장을 만들어 사용자에게 보여준다.
10. 사용자가 정면 또는 기본 후보 한 장을 선택하면 그 후보만 내장 이미지 편집으로 최종 보정한다.
11. 내장 이미지 편집은 검은 얼룩·배경·윤곽 보정과 필요한 후면·오른쪽 측면 제작에만 사용한다.
12. 왼쪽 측면은 오른쪽 이미지를 좌우 반전하고, 64×64 정규화·팔레트 정리·타일 분할은 로컬 스크립트로 처리한다.
13. 사용자가 최종 결과에 `OK` 또는 적용 승인을 해야 프로젝트 반영 단계로 이동한다.

### 비용 절감 원칙

- Forge를 대량 후보 생성과 시드·색상·의상 탐색에 우선 사용한다.
- 내장 이미지 편집 호출은 캐릭터 기준으로 정면 보정 1회, 후면 1회, 오른쪽 측면 1회를 기본 상한으로 삼는다.
- 왼쪽 방향은 오른쪽 반전으로 만들고 동일 이미지를 다시 생성하지 않는다.
- 걷기 프레임은 가능한 한 로컬 픽셀 편집과 규칙 기반 변형으로 제작한다.
- Forge 실패 후보를 내장 도구로 반복 구조하지 않고, Forge에서 먼저 새로운 시드를 탐색한다.
- 타일처럼 반복 구조와 정확한 격자가 중요한 리소스는 기존처럼 Forge와 로컬 후처리를 우선한다.

### 사용자 승인 전 규칙

- `resources/`의 실제 리소스를 덮어쓰지 않는다.
- 맵 파일, 오브젝트 배치와 실제 사용 JSON을 변경하지 않는다.
- 생성 결과는 `tools/forge/out/`에서만 관리한다.
- 긴 실행 로그를 대화에 그대로 출력하지 않고 결과 경로와 핵심 오류만 보고한다.
- 사용자가 결과를 비교할 수 있도록 생성 설정과 프리뷰를 함께 제공한다.

### 사용자 승인 후 적용 절차

사용자가 결과를 확인하고 `OK`라고 하면 GPT가 다음 작업을 수행한다. 사용자가 직접 파일을 옮길 필요는 없다.

1. 교체 대상 리소스와 JSON을 날짜가 포함된 폴더에 백업한다.
2. 승인된 Forge 결과 또는 내장 이미지 편집 최종본을 적절한 `resources/` 경로로 복사한다.
3. 필요한 경우 48×48 단위로 타일을 분할한다.
4. `map_info.json`, `object_info.json`, 배치 JSON 등에 이미지 경로와 타일 ID를 연결한다.
5. 요청된 맵에 타일과 오브젝트를 적용한다.
6. 이미지 크기, 투명도, JSON 문법, 참조 경로, 타일 연결과 충돌을 검사한다.
7. 전체 맵 프리뷰를 생성하고 최종 적용 결과를 보고한다.
8. 최종 승인과 검증이 완료되면 프리뷰·비교 이미지, 백업용 이미지와 미사용 생성 후보를 삭제한다.
9. 프로젝트에는 실제로 사용할 최종 이미지만 남기고, JSON과 맵에는 해당 최종 이미지 경로만 연결한다.

이미지 정리 규칙은 생성 이미지에 적용한다. 원본 리소스와 JSON·맵 파일의 백업은 별도 지시가 없는 한 보존한다.

### 기본 생성 규격

- 기본 타일: 48×48
- 절벽 8타일 스트립: 384×48
- 세로 경사: 96×144, 2×3 타일
- 좌우 경사: 144×96, 3×2 타일
- Steps: 24
- CFG Scale: 6
- Denoising Strength: 0.35~0.45
- Sampler: `Euler a`
- 기존 형태를 유지해야 할 때는 img2img를 우선한다.

### 스타일 원칙

- `resources/maps/images/cozy_forest/`의 팔레트와 픽셀 밀도를 기준으로 한다.
- 기존 리소스 경로를 job의 `init_image` 또는 `controlnet` 참고 이미지로 명시한다.
- 48×48 격자와 타일 경계를 정확히 유지한다.
- 흐림, 안티앨리어싱, 부드러운 그라데이션과 사실적인 질감을 피한다.
- 기존 타일보다 지나치게 밝거나 상세한 결과를 피한다.
- 연결 타일 사이에 경계선, 색상 단절과 잘못된 이음새가 없어야 한다.

### 토큰 절약 원칙

- 검증된 job 템플릿과 공통 프롬프트를 재사용한다.
- 작업마다 달라지는 값과 출력 경로만 수정한다.
- 반복 생성과 변형은 Forge에서 일괄 처리한다.
- 대화에는 긴 로그나 모든 원본을 올리지 않고 비교 프리뷰와 요약만 제공한다.
- 승인된 결과만 프로젝트에 적용해 재작업을 줄인다.

### 현재 작업

이 섹션은 새로운 리소스 작업을 시작하거나 요구사항이 변경될 때마다 계속 업데이트한다.

- 작업 대상: 마을 여성 주민 01 배치·무작위 순회·일상 대화
- 상태: **`0_1.map` 배치 및 대화 연결 완료 (2026-12-07)**
- 수정 내용:
  - 후속 첨부 게임 화면을 기준으로 주민 표시 높이를 주인공과 같은 60px로 확대하고 발 기준선을 62행으로 통일했다.
  - `down`, `up`, `right` 방향에 실제 팔·다리 동작이 다른 4프레임 보행 시트를 만들고 `left`는 `right`를 반전해 적용했다.
  - 방향별 idle은 각 보행 시트의 중립 프레임과 동일한 축척으로 교체했다.
  - 네 방향 walk는 모두 256×64, idle은 64×64이며 방향별 4프레임이 서로 다르고 순수 검은 픽셀은 0개다.
  - 캐릭터 `00000003`을 `0_1.map`의 `(15,8)` 길 타일에 `ch1_villager_woman_01_0001`로 배치했다.
  - 기존 `move { speed: 1, radius: 5 }` 설정을 사용해 시작점 주변을 무작위로 순회한다.
  - 반경 5 안의 61개 맨해튼 셀이 통행 가능하게 연결되어 있고 시작 셀에 타일·오브젝트 충돌이 없음을 확인했다.
  - `dialogueSetId`와 `interactionId`를 `ch1_villager_woman_01`로 연결했다.
  - 일상적인 안부 대사 3개를 각각 한 번의 상호작용으로 순환하도록 변경했다.
  - 백업: `resources/maps/world/backups/before_place_villager_woman_01_20261207/`
  - 이미지와 C++ 코드는 변경하지 않았다.

- 작업 대상: 큰 나무를 절벽이 아닌 언덕 내부 평지에 배치
- 상태: **큰 나무 2개 언덕 내부 평지 재배치 및 검증 완료 (2026-12-07)**
- 수정 내용:
  - 배치 기준을 “언덕 전체 금지”가 아니라 “통행 불가 절벽 경계만 금지”로 확정했다.
  - `ch1_1_0_big_tree_0012`를 언덕 내부 `(30,3)`에 배치했다.
  - `ch1_1_0_big_tree_0021`을 언덕 내부 `(30,5)`에 배치했다.
  - 두 나무의 2×2 범위는 모두 언덕 ID `00000166~00000309`에 속하면서 `canEnter=true`인 내부 평지다.
  - 절벽 경계 겹침 0건, 오브젝트 충돌 중복 0건, 맵 밖 배치 0건을 확인했다.
  - 백업: `resources/maps/world/chapter1/backups/before_move_trees_inside_hill_20261207/object_placements.json`
  - 이미지, `object_info.json`과 C++ 코드는 변경하지 않았다.

- 작업 대상: 절벽 위 큰 나무 오브젝트 제거
- 상태: **이전 임시 배치 — 언덕 내부 평지 재배치로 대체됨 (2026-12-07)**
- 수정 내용:
  - `0_1.map`의 `ch1_1_0_big_tree_0012`를 `(30,1)`에서 일반 풀 지형 `(26,1)`로 이동했다.
  - `0_1.map`의 `ch1_1_0_big_tree_0021`을 `(28,6)`에서 일반 풀 지형 `(26,3)`로 이동했다.
  - 두 나무의 2×2 시각 범위와 아래쪽 충돌 행은 모두 통행 가능한 풀 타일 위에 있다.
  - chapter1 전체에서 큰 나무의 절벽 겹침 0건, 충돌 셀의 절벽 겹침 0건, 오브젝트 충돌 중복 0건, 맵 밖 배치 0건을 확인했다.
  - 백업: `resources/maps/world/chapter1/backups/before_move_cliff_trees_20261207/object_placements.json`
  - 이미지, `object_info.json`과 C++ 코드는 변경하지 않았다.

- 작업 대상: 큰 집 지붕 아래 길 노출 제거 및 위쪽 통행 복원
- 상태: **큰 농가 지붕 알파 보정·통행 복원·전체 배치 검증 완료 (2026-12-07)**
- 수정 내용:
  - `large_farmhouse.png`의 초록 지붕 내부 알파가 `19~167`까지 낮아 아래 길 타일이 비치는 것이 원인이었다.
  - 런타임 페이드나 투명도 변경 기능은 추가하지 않고, 지붕 내부만 불투명하게 보정한 `large_farmhouse_opaque_roof.png`를 생성했다.
  - 오브젝트 `00000009`의 이미지 경로를 보정 이미지로 변경했다.
  - 큰 집 `00000007`, `00000008`, `00000009`의 첫 충돌 행을 각각 `00`, `000`, `0000`으로 복원해 집 위쪽 통행을 다시 허용했다.
  - chapter1 10개 맵의 오브젝트 이미지 경로, 충돌 마스크 크기와 배치를 검사했으며 오류 0건, 충돌 중복 0건, 맵 밖 충돌 셀 0건이다.
  - 백업: `resources/objects/backups/before_house_roof_alpha_20261207/`, `resources/objects/backups/before_house_roof_passability_restore_20261207/`
  - C++ 코드는 변경하지 않았다.

- 작업 대상: 큰 집 뒤 캐릭터 노출 방지
- 상태: **대각선 집 그림·충돌 마스크·시작 검사 정합화 완료 (2026-12-11)**
- 수정 내용:
  - 대각선 이미지의 실제 측면 벽과 출입구가 지붕 쪽 첫 행까지 차지하므로 시작 검사를 새 이미지 계약에 맞게 갱신했다.
  - 충돌 마스크는 3×3 집 `00000005`, `00000008`이 `111/111/111`, 2×2 오두막 `00000007`이 `11/11`, 4×3 농가 `00000009`가 `1111/1111/1111`이다.
  - 1×1 작은 집 `00000003`은 기존 `1`을 유지한다.
  - 시작 검사는 3×3 집의 `(1, 0)`, `(1, 2)`와 4×3 농가의 `(1, 0)`, `(2, 0)`, `(1, 2)`가 모두 막혔는지 확인한다.
  - 큰 집 3종의 국소 가림 목표 알파는 기본값 `160`을 사용한다. 그림과 충돌 지점을 맞췄으므로 알파로 겹침을 숨기지 않는다.
  - 큰 집 충돌 격자는 이미지보다 화면 우하단으로 한 칸 어긋나 있었으므로 `00000005`, `00000008`, `00000009`의 `sortAnchor.x`를 각각 `2.0`, `2.0`, `2.5`로 변경하고 배치 `position.x`를 1 줄였다. 두 값이 상쇄되어 이미지는 같은 화면 위치에 남고 충돌만 아이소메트릭 x 음의 방향, 즉 화면 좌상단으로 한 칸 이동한다.
  - `ch1_0_0_big_tree_0036`은 이동한 집 충돌과 한 칸 겹치므로 `x=10`에서 `x=9`로 옮겼다.
  - 백업: `resources/backup/before_house_collision_alignment_20261211/`
  - 백업: `resources/backup/houses_before_collision_footprint_fix_20261211/object_info.json`, `resources/backup/houses_before_corner_occlusion_fix_20261211/object_info.json`
  - chapter1 10개 맵의 모든 오브젝트 배치를 검사했으며 충돌 셀 중복 0건, 맵 밖 충돌 셀 0건이다.
  - 백업: `resources/backup/houses_before_collision_footprint_fix_20261211/object_info.json`
  - 이미지와 C++ 코드는 변경하지 않았다.

- 작업 대상: 6×7 고목 중앙 줄기·뿌리 통과 방지
- 상태: **고목 이미지·충돌 격자 정렬 및 뿌리 마스크 보강 완료 (2026-12-11)**
- 수정 내용:
  - 충돌 격자가 이미지보다 화면 우하단으로 한 칸 어긋나 있었으므로 `sortAnchor.x`를 `2.5`에서 `3.5`로 변경하고 `ch1_0_0_ancient_tree_0027`의 `position.x`를 `17`에서 `16`으로 줄였다. 두 값이 상쇄되어 이미지 화면 위치는 유지되고 충돌 격자만 화면 좌상단으로 한 칸 이동한다.
  - 실행 로그에서 고목 배치 `(16,9)`에 대해 주인공이 실제로 들어간 월드 셀 `(17,11)`, `(18,11)`을 확인했다. 이는 로컬 `(1,2)`, `(2,2)`이므로 세 번째 행을 `011000`으로 막았다.
  - 이미지 추정으로 잘못 추가했던 `(4,4)`, `(4,5)`은 다시 열었다.
  - 최종 마스크는 `000000/000000/011000/111100/111100/111100/111100`이다.
  - 이미지와 렌더 코드는 변경하지 않았다.
  - 이전 구조 백업: `resources/backup/before_ancient_tree_collision_expand_20261211/object_info.json`
  - 현재 구조 백업: `resources/objects/backups/before_ancient_tree_lower_left_collision_20261211/info.json`
  - 격자 정렬 전 백업: `resources/objects/backups/before_ancient_tree_grid_alignment_20261211/`
  - 오른쪽 두 칸 보강 전 백업: `resources/objects/backups/before_ancient_tree_right_two_cells_20261211/info.json`
  - 로그 좌표 확인 전 백업: `resources/objects/backups/before_ancient_tree_log_verified_cells_20261211/info.json`

- 작업 대상: 최종 단일 진입 경사·절벽 언덕만 유지
- 상태: **단일 정상·2칸 절벽 높이·긴 경사로의 상하·좌우 008 후보 생성, 사용자 승인 대기 (2026-12-04)**
- 높이 2 단일 언덕 008 후보:
  - `tools/imagegen/out/cliff_ramp_height2_single_vertical_south_008.png` — 남쪽 단일 진입 상하형
  - `tools/imagegen/out/cliff_ramp_height2_single_horizontal_left_008.png` — 왼쪽 단일 진입 좌우형
  - 정상과 외곽 경계는 각각 하나이며 절벽 면 자체가 2타일 높이로 길다.
  - 하나의 평평한 풀 경사로가 지면에서 정상까지 이어지고 높이 1 경사보다 약 2배 길다.
  - 중간 단, 내부 언덕, 두 번째 경계와 테라스는 사용하지 않았다.
  - 두 후보 모두 1254×1254이며 승인 전이므로 맵, JSON과 현재 006 리소스는 변경하지 않았다.
- 높이 2 언덕 007 후보:
  - `tools/imagegen/out/cliff_ramp_height2_vertical_south_007.png` — 남쪽 단일 진입 상하형
  - `tools/imagegen/out/cliff_ramp_height2_horizontal_left_007.png` — 왼쪽 단일 진입 좌우형
  - 바깥쪽 낮은 언덕과 안쪽 높은 언덕으로 정확히 두 개의 1칸 절벽 단을 구성했다.
  - 하나의 평평한 풀 경사로가 두 경계를 연속으로 통과하며 높이 1 경사보다 약 2배 길게 보이도록 두 상승 지점을 떨어뜨렸다.
  - 각 상승 지점의 절벽 끝은 진입 방향 바깥쪽으로 낮아지며 경사로에서 사라진다.
  - 현재 승인된 006의 풀 타일, 어두운 경계색, 흙·돌 절벽 스타일을 참고했다.
  - 두 후보 모두 1254×1254이며 승인 전이므로 맵, JSON과 현재 006 리소스는 변경하지 않았다.
  - 사용자 요구를 2단 언덕으로 잘못 해석한 폐기 후보이며 파일은 삭제했다.
- 경계 추가 톤 조정 006 적용:
  - 리소스: `resources/maps/images/cozy_forest/toned_boundary_hills_006/`
  - 005의 녹색 외곽 림에 주변 `grass_0.png` 색상을 추가로 28% 혼합했다.
  - 언덕 형태, 내부·주변 기본 풀 패턴, 흙·돌 절벽, 단일 진입구와 통행 설정은 유지했다.
  - 상하형 ID `00000166~00000309`, 좌우형 ID `00000310~00000453`과 기존 맵 위치를 유지했다.
  - 총 288타일: 통행 가능 215타일, 외곽 경계·절벽 통행 불가 73타일
  - 이전 `toned_boundary_hills_005/` 리소스는 백업 후 삭제했다.
  - 백업: `resources/maps/world/chapter1/backups/before_toned_boundary_hills_006_20261204/`
  - 미리보기: `0_1_toned_boundary_vertical_006*.png`, `1_0_toned_boundary_horizontal_006*.png`
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로와 중복 ID를 검증했다.
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 경계 톤 조정 005 적용:
  - 리소스: `resources/maps/images/cozy_forest/toned_boundary_hills_005/`
  - 004의 언덕 형태, 내부·주변 기본 풀 패턴, 흙·돌 절벽과 단일 진입구는 유지했다.
  - 녹색 외곽 림만 주변 `grass_0.png` 색상과 42% 혼합해 과도한 밝기와 채도를 낮췄다.
  - 상하형 ID `00000166~00000309`, 좌우형 ID `00000310~00000453`과 기존 맵 위치를 유지했다.
  - 총 288타일: 통행 가능 215타일, 외곽 경계·절벽 통행 불가 73타일
  - 이전 `grass_match_hills_004/` 리소스는 백업 후 삭제했다.
  - 백업: `resources/maps/world/chapter1/backups/before_toned_boundary_hills_005_20261204/`
  - 미리보기: `0_1_toned_boundary_vertical_005*.png`, `1_0_toned_boundary_horizontal_005*.png`
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로와 중복 ID를 검증했다.
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 풀 색상 통일 004 적용:
  - 리소스: `resources/maps/images/cozy_forest/grass_match_hills_004/`
  - 003의 언덕 형태, 외곽 림, 흙·돌 절벽과 단일 진입구는 그대로 유지했다.
  - 언덕 내부와 주변 배경의 생성 풀·풀 장식을 모두 프로젝트 `grass_0.png` 반복 패턴으로 교체했다.
  - 연결된 외곽 경계 성분만 보존해 사각 패치와 내부 색상 차이를 제거했다.
  - 상하형 ID `00000166~00000309`: `0_1.map`의 `x28~39`, `y0~11`
  - 좌우형 ID `00000310~00000453`: `1_0.map`의 `x28~39`, `y0~11`
  - 총 288타일: 통행 가능 215타일, 외곽 경계·절벽 통행 불가 73타일
  - 이전 `boundary_hills_003/` 리소스는 백업 후 삭제했다.
  - 백업: `resources/maps/world/chapter1/backups/before_grass_match_hills_004_20261204/`
  - 미리보기: `0_1_grass_match_vertical_004*.png`, `1_0_grass_match_horizontal_004*.png`
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로와 중복 ID를 검증했다.
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 외곽 경계 보강 003 후보:
  - `tools/imagegen/out/cliff_ramp_boundary_vertical_south_003.png` — 남쪽 단일 진입 상하형
  - `tools/imagegen/out/cliff_ramp_boundary_horizontal_left_003.png` — 왼쪽 단일 진입 좌우형
  - 진입구를 제외한 언덕 외곽 전체에 밝은 풀 림과 얇은 녹색 음영 경계를 연속 배치했다.
  - 뒤쪽과 옆쪽도 평지에 묻히지 않고 언덕 실루엣을 확인할 수 있으며, 앞쪽은 기존의 낮은 흙·돌 절벽을 유지했다.
  - 두 후보 모두 1254×1254이며 사용자 승인 후 프로젝트에 적용했다.
- 외곽 경계 보강 003 적용:
  - 리소스: `resources/maps/images/cozy_forest/boundary_hills_003/`
  - 상하형 ID `00000166~00000309`: `0_1.map`의 `x28~39`, `y0~11`, 남쪽 단일 진입구
  - 좌우형 ID `00000310~00000453`: `1_0.map`의 `x28~39`, `y0~11`, 왼쪽 단일 진입구
  - 총 288타일: 통행 가능 215타일, 외곽 경계·절벽 통행 불가 73타일
  - 생성 원본의 녹색 언덕 림은 보존하고 평평한 풀 영역만 프로젝트 기본 풀 타일로 치환했다.
  - 통행 판정은 풀 장식을 제외하고 방향별 외곽 경계 타일에만 적용했다.
  - 이전 `style_match_hills_002/` 리소스와 002 후보는 백업 후 삭제했다.
  - 백업: `resources/maps/world/chapter1/backups/before_boundary_hills_003_20261204/`
  - 미리보기: `0_1_boundary_vertical_003*.png`, `1_0_boundary_horizontal_003*.png`
  - 기존 ID와 맵 배치를 재사용해 오브젝트 배치와 이동된 집을 보존했다.
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로, 중복 ID와 통행 설정을 검증했다.
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 스타일 통일 002 후보:
  - `tools/imagegen/out/cliff_ramp_style_match_vertical_south_002.png` — 사용자가 지정한 상하형 이미지를 그대로 보존한 후보
  - `tools/imagegen/out/cliff_ramp_style_match_horizontal_left_002.png` — 동일한 낮은 절벽 두께, 흙·돌 비율, 풀 테두리와 그림자로 생성한 좌우형 후보
  - 상하형은 남쪽, 좌우형은 왼쪽에 단일 진입구가 있으며 절벽 끝은 진입 방향 바깥쪽으로 낮아져 사라진다.
  - 두 후보 모두 1254×1254이며 사용자 승인 후 프로젝트에 적용했다.
- 스타일 통일 002 적용:
  - 리소스: `resources/maps/images/cozy_forest/style_match_hills_002/`
  - 상하형 ID `00000166~00000309`: `0_1.map`의 `x28~39`, `y0~11`, 남쪽 단일 진입구
  - 좌우형 ID `00000310~00000453`: `1_0.map`의 `x28~39`, `y0~11`, 왼쪽 단일 진입구
  - 총 288타일: 통행 가능 257타일, 절벽 통행 불가 31타일
  - 이전 `one_tier_hills_001/` 리소스와 001 원본 후보는 백업 후 삭제했다.
  - 백업: `resources/maps/world/chapter1/backups/before_style_match_hills_002_20261204/`
  - 미리보기: `0_1_style_match_vertical_002*.png`, `1_0_style_match_horizontal_002*.png`
  - 기존 ID와 맵 배치를 재사용해 오브젝트 배치와 이동된 집을 그대로 보존했다.
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로, 중복 ID와 통행 설정을 검증했다.
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 신규 1단 언덕 적용:
  - 승인 원본: `tools/imagegen/out/cliff_ramp_one_tier_vertical_south_001.png`, `tools/imagegen/out/cliff_ramp_one_tier_horizontal_left_001.png`
  - 리소스: `resources/maps/images/cozy_forest/one_tier_hills_001/`
  - 상하형 ID `00000166~00000309`: `0_1.map`의 기존 `x28~39`, `y0~11` 배치에 남쪽 단일 진입형으로 교체했다.
  - 좌우형 ID `00000310~00000453`: `1_0.map`의 기존 `x28~39`, `y0~11` 배치에 왼쪽 단일 진입형으로 교체했다.
  - 기존 ID와 맵 배치를 재사용해 `1_0.map`의 평지로 이동한 집을 포함한 오브젝트 상태를 보존했다.
  - 총 288타일: 통행 가능 261타일, 절벽 통행 불가 27타일이다.
  - 이전 `generated_hills_001/` 리소스와 관련 후보 5장은 백업 후 삭제했고 `map_info.json`의 이전 경로 참조는 0건이다.
  - 백업: `resources/maps/world/chapter1/backups/before_one_tier_hills_001_20261204/`
  - 미리보기: `0_1_one_tier_vertical_001*.png`, `1_0_one_tier_horizontal_001*.png`
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로, 중복 ID와 통행 설정을 검증했다.
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 첨부 이미지 스타일의 2단 언덕:
  - `tools/imagegen/out/cliff_ramp_height1_reference_001.png`
  - 파일명에는 `height1`이 포함되어 있지만 이미지 구성은 바깥 언덕과 중앙 언덕이 중첩된 2단 언덕이다.
  - 신규 1단 언덕 승인 후 기존 언덕으로 분류되어 프로젝트 후보 폴더에서는 삭제했으며 백업에만 보존한다.
- 1단 언덕 후보:
  - `tools/imagegen/out/cliff_ramp_one_tier_vertical_south_001.png` — 상하형, 남쪽 단일 진입구
  - `tools/imagegen/out/cliff_ramp_one_tier_horizontal_left_001.png` — 좌우형, 왼쪽 단일 진입구
  - 두 후보 모두 한 겹의 언덕 경계만 사용하며 진입구 쪽 절벽 끝이 짧고 얇아지다가 평평한 풀 통로에서 사라진다.
  - 절벽은 밝은 풀 테두리, 짧은 흙·돌 측면, 바로 바깥쪽의 작은 그림자로 1칸 높이를 표현했다.
  - 두 승인 원본은 1254×1254이며 576×576으로 정규화한 뒤 각각 12×12, 48×48 타일로 분할해 적용했다.
- 높이 2 후보:
  - `tools/imagegen/out/vertical_ramp_hill_south_entry_height2_001.png` — 남쪽 단일 진입구, 절벽 측면 2단
  - `tools/imagegen/out/horizontal_ramp_hill_outward_left_height2_001.png` — 왼쪽 단일 진입구, 바깥 방향 절벽 끝과 절벽 측면 2단
  - 현재 승인된 높이 1 언덕의 형태와 진입 방향을 유지하면서 절벽 높이만 2단으로 확장했다.
  - 두 후보 모두 1254×1254 원본이며 아직 48×48 타일 분할, JSON 등록, 맵 배치를 하지 않았다.
  - 사용자가 승인하지 않았으며 프로젝트에 적용하지 않는다.
  - 기존 높이 1 리소스와 `0_1.map`, `1_0.map`은 변경하지 않았다.
- 정리 결과:
  - 최종 ID `00000166~00000453` 288타일만 유지했다.
  - 이전 실험 ID `00000094~00000165` 72타일을 `map_info.json`에서 제거했다.
  - `0_0.map`을 실험 경사 적용 전 기준본으로 복원했다.
  - 미사용 slope 정의 `00000003`, `00000004`를 제거하고 기존 게임용 `00000001`, `00000002`는 유지했다.
  - `cliff_gap_ramps/`, `tapered_vertical_cliffs/`와 이전 후보·비교 이미지·미리보기를 삭제했다.
  - 이전 Forge 전용 job·설치·가이드 스크립트 21개를 제거하고 공용 실행기와 현재 ImageGen 도구만 유지했다.
  - 삭제 자료는 `resources/maps/world/chapter1/backups/before_remove_old_slope_cliff_cases_20261204/`에 보존했다.
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로와 slope 배치를 검증했다.
- 방향별 적용 시트:
  - `tools/imagegen/out/vertical_ramp_hill_south_entry_003.png` — 남쪽 진입구 하나만 있는 언덕
  - `tools/imagegen/out/horizontal_ramp_hill_outward_left_003.png` — 왼쪽 진입구의 절벽 끝이 바깥을 향하는 언덕
  - 각 시트를 576×576, 12×12 타일로 정규화했다.
  - 초록 지면은 프로젝트 `grass_0.png`로 팔레트를 맞추고 생성된 절벽·돌 형태는 유지했다.
- 프로젝트 적용:
  - 리소스: `resources/maps/images/cozy_forest/generated_hills_001/`
  - 세로 언덕 ID: `00000166~00000309`, `0_1.map`의 `x28~39`, `y0~11`
  - 가로 언덕 ID: `00000310~00000453`, `1_0.map`의 `x28~39`, `y0~11`
  - 총 288타일: 통행 가능 214, 절벽 통행 불가 74
  - `0_1.map`은 남쪽 진입구만 통행 가능하며 북쪽 경계는 연속 절벽으로 닫았다.
  - `1_0.map`은 왼쪽 진입구만 통행 가능하며, 위·아래 절벽 끝이 왼쪽 바깥을 향해 낮아진다.
  - `1_0.map` 언덕 위의 `ch1_0_1_large_house_0006`을 `(35,2)`에서 평지 `(6,14)`로 이동했다.
  - 이동한 4×3 집은 다른 오브젝트와 겹치지 않고 모든 바닥 타일이 통행 가능하다.
  - 이전 실험 배치는 `before_forge003_hills_20261203` 기준 맵으로 복원 후 교체했다.
  - 백업: `resources/maps/world/chapter1/backups/before_generated_hills_001_20261203/`
  - 미리보기: `0_1_generated_vertical_hill_003*.png`, `1_0_generated_horizontal_hill_003*.png`
  - 40×24 맵 구조, ID, 이미지 경로, 통행 설정 검증 완료
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 이전 Forge 002 적용 상태:
- 참고 이미지 해석:
  - 언덕 외곽 전체에 1타일 높이 절벽 경계가 연속된다.
  - 경사 입구에서만 절벽 경계가 끊기고 평평한 통로로 연결된다.
  - 좌우 경사에는 가로 절벽을 반복하지 않고 서쪽/동쪽 방향 세로 절벽을 사용한다.
- Forge 후보:
  - `tools/forge/out/tapered_vertical_cliff_west_002.png` — 서쪽 외곽, 중앙 입구에서 벽이 낮아져 사라짐
  - `tools/forge/out/tapered_vertical_cliff_east_002.png` — 동쪽 외곽, 중앙 입구에서 벽이 낮아져 사라짐
  - `tools/forge/out/forge_tapered_vertical_cliff_comparison_002.png` — 002 비교 이미지
  - 이전 `vertical_cliff_*_001.png` 일정 높이 후보는 요구사항 불일치로 적용하지 않는다.
- 생성 조건:
  - 모델 `animagine-xl-4.0-opt`, img2img, 384×768 생성 후 48×384 축소
  - ControlNet 미사용, denoising `0.12`, Steps `16`, CFG `4`
  - 상·하 절벽은 이미지 끝까지 이어지고 중앙 2타일 경사 입구 직전에서만 점차 좁아지도록 구성했다.
  - 최종 이미지는 직접 제작하지 않고 Forge 출력에서 생성했다.
  - 승인 전 규칙에 따라 후보와 가이드는 `tools/forge/out`에만 저장했다.
- 적용 결과:
  - 리소스: `resources/maps/images/cozy_forest/tapered_vertical_cliffs/`
  - `map_info.json`: `00000150~00000165` 16타일 등록
  - 통행 가능 4타일(중앙 입구), 통행 불가 12타일(절벽)
  - `1_0.map`: `x18`의 세로 절벽 경계를 맵 상단부터 하단까지 연결
  - `y16`과 `y19`에서 절벽이 점차 낮아지고 `y17~18`의 3×2 좌우 경사로 이어짐
  - 좌우 경사: `x17~19`, `y17~18`, ID `00000100~00000105`
  - 미리보기: `previews/1_0_tapered_vertical_cliff_002.png`, `previews/1_0_tapered_vertical_cliff_002_region.png`
  - 백업: `resources/maps/world/chapter1/backups/before_tapered_vertical_cliffs_002_20261203/`
  - 맵 40×24, 신규 ID/이미지/통행 설정 검증 완료
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않음
- 이전 적용 상태:
- `0_1.map` 상하 경사 언덕:
  - 우측 상단 `y8`, `x22~39`에 1타일 절벽 경계를 배치했다.
  - `x29~30`, `y7~9`에 2×3 북쪽 상승 풀 경사 `00000106~00000111`을 배치했다.
  - 미리보기: `previews/0_1_forge003_vertical_hill.png`, `previews/0_1_forge003_vertical_hill_region.png`
- `1_0.map` 좌우 경사 언덕:
  - 좌측 하단 `y17`, `x0~18`에 1타일 절벽 경계를 배치했다.
  - `x8~10`, `y16~17`에 3×2 풀 좌우 경사 `00000100~00000105`를 배치했다.
  - 미리보기: `previews/1_0_forge003_horizontal_hill.png`, `previews/1_0_forge003_horizontal_hill_region.png`
- 절벽은 `00000023~00000030`의 1타일 높이 스트립만 사용했다.
- 경사 타일은 모두 통행 가능, 절벽 타일은 모두 통행 불가다.
- 기존 길과 수변을 피한 위치에 배치했으며 `slope_info.json`, `slope_placements.json`은 변경하지 않았다.
- 백업: `resources/maps/world/chapter1/backups/before_forge003_hills_20261203/`
- 재현 도구: `tools/forge/apply_forge003_hills.ps1`
- 이전 `0_0.map` cliff-gap 연장 배치는 유지되며, 독립된 두 기둥처럼 보이는 시각 문제는 별도 보완 대상으로 남아 있다.

### 관련 문서

- [Forge API 파이프라인](#forge-pipeline)
- `tools/forge/run_job.py`
- `tools/forge/jobs/`

### NPC 대화 리소스

- 작업 상태: **첫 NPC 대화 3개 및 순환 흐름 추가 (2026-12-07)**
- 대상 NPC: `ch1_west_gate_keeper_0001` (interactionId: `ch1_west_gate_keeper`)
- 리소스 폴더: `resources/dialogues/korean/ch1_west_gate_keeper/`
- 대화 파일: `00001.txt`~`00003.txt` (상호작용할 때 순환)
- 흐름 정의: `flow.json`의 `start`와 `nodes.*.next`로 순서를 지정하고 마지막에서 처음으로 돌아가도록 연결
- 맵 배치: `resources/maps/world/chapter{n}/character_placements.json`에 `dialogueSetId`를 등록
- 선택지: 아직 추가하지 않음. 향후 노드별 `choices` 항목을 확장할 수 있도록 `flow.json`을 사용
- 작업 프롬프트: [NPC 대화 리소스](#npc-dialogue)
- 백업: `resources/maps/world/backups/before_npc_dialogues_20261207/character_placements.json`
- 검증: 배치 JSON 및 `flow.json` 문법, 5자리 파일명, 참조 대화 파일 존재 여부, 순환 연결을 확인


- 작업 상태: **메인 스토리 4개 챕터 구조로 개편 (2026-12-07)**
- 주요 설정: 주인공은 외딴 마을에서 어머니와 단둘이 살며, 제국군이 어머니를 데려가는 장면을 목격한 뒤 어머니를 찾으러 떠남.
- 전개: 여행 도중 동료들을 만나고, 3장에서 저항군과 제국의 불멸 인체 실험을 알게 됨.
- 최종장: 주인공은 실험으로 망가져 강력한 키메라가 된 어머니와 재회하고, 제국의 불멸 계획을 저지함.
- 스토리 파일: [메인 스토리](#story)
- 이전 버전 백업: `prompts/backups/before_main_story_rewrite_20261207/story.md`

- 작업 상태: **마을 주민 여성 2명·남성 1명 추가 준비 (2026-12-07)**
- 대사: `resources/dialogues/korean/ch1_villager_woman_01/`, `ch1_villager_woman_02/`, `ch1_villager_man_01/`에 각 3개 대사와 순환 `flow.json` 준비
- 대사 시점: 주인공이 엄마의 납치를 목격한 직후. 납치 목격, 제국의 검진 위장, 수송차 이동 단서를 전달하며 저항군은 언급하지 않음
- 이미지: Forge API `http://127.0.0.1:7860` 미기동으로 생성 대기. 사용자 요청대로 가이드 이미지는 만들지 않음
- 캐릭터 등록·맵 배치: 이미지 후보 확인 후 진행

<a id="forge-api"></a>
## Forge API 사용

`map_tool`의 이미지 리소스를 Stable Diffusion WebUI Forge API로 만들기 위한 사용 안내다.
Forge와 통신하는 스크립트는 `tools/forge/run_job.py` 하나이며, 작업 내용은 JSON 파일로 넘긴다.
전체 제작 절차와 규칙은 [Forge 리소스 제작 규칙](#forge-workflow)을, 파이프라인 설계는 [Forge API 파이프라인](#forge-pipeline)을 따른다.

### 1. 구성 요소

| 항목 | 값 |
|---|---|
| Forge 경로 | `C:\projects\webui_forge_cu121_torch231\webui` |
| 실행 파일 | `webui-user.bat` |
| API 주소 | `http://127.0.0.1:7860` |
| 필수 실행 옵션 | `COMMANDLINE_ARGS`에 `--api` |
| 통신 스크립트 | `tools/forge/run_job.py` |
| 작업 파일 폴더 | `tools/forge/jobs/*.json` |
| 기본 출력 폴더 | `tools/forge/out/` |

### 2. Forge 켜기

1. `webui-user.bat`을 편집해 `set COMMANDLINE_ARGS=--api`가 들어 있는지 확인한다.
2. `webui-user.bat`을 실행한다.
3. 콘솔에 주소가 뜨고 `http://127.0.0.1:7860`이 열리면 준비가 끝난다.

### 3. 연결 확인

```bash
curl -s -o /dev/null -w "HTTP %{http_code}\n" http://127.0.0.1:7860/sdapi/v1/sd-models
```

- `HTTP 200`이면 API가 켜져 있는 것이다.
- 연결이 안 되면 Forge가 꺼져 있거나 `--api` 옵션이 빠진 것이다.
- `run_job.py`도 실행 때 같은 주소(`/sdapi/v1/sd-models`)를 먼저 호출해 API가 닫혀 있으면 바로 중단한다.

### 4. 실행 방법

```bash
# 요청 내용만 확인한다. Forge를 호출하지 않는다.
python tools/forge/run_job.py tools/forge/jobs/<작업이름>.json --dry-run

# 실제 생성
python tools/forge/run_job.py tools/forge/jobs/<작업이름>.json
```

- 경로는 저장소 루트(`map_tool/`) 기준이다. 절대 경로도 쓸 수 있다.
- `--dry-run`은 호출 주소, 입력·출력 경로, 프롬프트, 주요 값을 출력한다. 입력 이미지와 ControlNet 이미지 파일은 읽으므로 파일이 없으면 이 단계에서 오류가 난다.
- 실제 실행은 `POST /sdapi/v1/img2img`를 호출하고, 결과 이미지 중 **첫 번째 한 장**만 저장한다.
- 타일 분할(`slice`)을 쓰면 Pillow가 필요하다: `pip install pillow`

### 5. 작업 파일(JSON) 형식

#### 5.1 최소 예시

```json
{
  "init_image": "resources/maps/images/cozy_forest/grass_0.png",
  "output_image": "tools/forge/out/result.png",
  "prompt": "top-down pixel art grass tile, muted sage green, hard pixel edges",
  "negative_prompt": "black image, blur, text, watermark"
}
```

#### 5.2 필드와 기본값

필수 항목은 `init_image`, `prompt` 두 개뿐이다.

| 필드 | 기본값 | 설명 |
|---|---|---|
| `init_image` | (필수) | img2img 입력 이미지 |
| `prompt` | (필수) | 프롬프트 |
| `negative_prompt` | `""` | 네거티브 프롬프트 |
| `output_image` | `tools/forge/out/result.png` | 결과 저장 경로 |
| `base_url` | `http://127.0.0.1:7860` | Forge API 주소 |
| `timeout_sec` | `300` | 생성 요청 대기 시간(초) |
| `steps` | `24` | 샘플링 단계 |
| `cfg_scale` | `6` | 프롬프트 반영 강도 |
| `denoising_strength` | `0.4` | 원본 변형 정도. 낮을수록 원본에 가깝다 |
| `width` | `384` | 출력 너비 |
| `height` | `48` | 출력 높이 |
| `sampler_name` | `Euler a` | 샘플러 |
| `resize_mode` | `0` | 크기 맞춤 방식 |
| `batch_size` | `1` | 한 번에 만드는 장수 |
| `n_iter` | `1` | 반복 횟수 |
| `seed` | `-1` | `-1`이면 무작위 |

#### 5.3 ControlNet (`controlnet` 배열)

배열의 각 항목이 ControlNet 한 개다. `image`만 필수다.

| 필드 | 기본값 |
|---|---|
| `image` | (필수) |
| `enabled` | `true` |
| `module` | `ip-adapter_clip_sd15` |
| `model` | `ip-adapter_sd15 [6a87a3a3]` |
| `weight` | `0.6` |
| `resize_mode` | `Crop and Resize` |
| `low_vram` | `false` |
| `processor_res` | `512` |
| `threshold_a`, `threshold_b` | `64`, `64` |
| `guidance_start`, `guidance_end` | `0.0`, `1.0` |
| `control_mode` | `Balanced` |
| `pixel_perfect` | `true` |

- Forge에 ControlNet 확장과 `model`에 적은 모델이 설치되어 있어야 한다.
- 설치된 모델 이름은 Forge 웹 UI의 ControlNet 항목이나 `GET /controlnet/model_list`로 확인한다.

```json
"controlnet": [
  {
    "image": "resources/maps/images/cozy_forest/grass_0.png",
    "weight": 0.6
  }
]
```

#### 5.4 타일 분할 (`slice`)

결과 이미지를 가로로 잘라 타일 파일로 저장한다.

| 필드 | 기본값 | 설명 |
|---|---|---|
| `tile` | `48` | 타일 한 변의 픽셀 수 |
| `out_dir` | (필수) | 타일 저장 폴더 |
| `name_pattern` | `tile_{index:02d}.png` | 파일 이름 형식 |

- 결과 이미지의 **너비는 `tile`의 배수, 높이는 `tile`과 같아야 한다.** 아니면 오류가 난다.
- 예: `width` 384, `height` 48이면 48px 타일 8개가 나온다.

```json
"slice": {
  "tile": 48,
  "out_dir": "tools/forge/out/tiles",
  "name_pattern": "tile_{index:02d}.png"
}
```

### 6. 현재 있는 작업 파일

`tools/forge/jobs/` 안에 있는 파일이다.

- `diagnostic_img2img.json`: 연결과 생성이 되는지 확인하는 진단용
- `vertical_cliff_east_001.json`, `vertical_cliff_west_001.json`
- `tapered_vertical_cliff_east_002.json`, `tapered_vertical_cliff_west_002.json`

처음 연결을 확인할 때는 `diagnostic_img2img.json`을 `--dry-run`으로 먼저 보고, 문제가 없으면 실제로 실행한다.

### 7. 오류 대응

| 메시지 | 원인과 해결 |
|---|---|
| `Cannot reach Forge API ... Is Forge running with --api?` | Forge가 꺼져 있거나 `--api`가 빠졌다. `webui-user.bat`을 다시 실행하고 3번으로 확인한다. |
| `HTTP 4xx/5xx from ...` | Forge가 요청을 거절했다. 메시지의 본문을 읽는다. ControlNet 모델 이름 불일치가 흔한 원인이다. |
| `Forge returned no images` | 생성 결과가 없다. Forge 콘솔의 오류를 확인한다. |
| `Tile slicing needs Pillow` | `pip install pillow`를 실행한다. |
| `Expected width multiple of 48 and height 48` | `width`, `height`, `slice.tile` 값을 맞춘다. |
| `FileNotFoundError` | `init_image`나 ControlNet `image` 경로가 틀렸다. |
| 시간 초과 | `timeout_sec`를 늘린다. |

### 8. 작업 원칙

- Forge API가 꺼져 있으면 생성을 시도하지 말고 사용자에게 Forge 실행을 요청한다.
- 생성 전에는 항상 `--dry-run`으로 입력 경로와 값을 확인한다.
- 긴 실행 로그는 그대로 붙이지 말고 결과 경로와 핵심 오류만 보고한다.
- 작업 JSON은 `tools/forge/jobs/`에 두고, 결과는 `tools/forge/out/`에 저장한다.

### 9. 확인 기록

2026-12-07에 이 PC에서 확인한 상태다. 환경이 바뀌면 달라질 수 있다.

- `http://127.0.0.1:7860/sdapi/v1/sd-models`가 HTTP 200으로 응답했다.
- `webui-user.bat`의 `COMMANDLINE_ARGS`는 `--api`였다.
- 로드된 모델은 `animagine-xl-4.0-opt.safetensors` 한 개였다.
- ControlNet 모듈 목록 API는 응답했지만, 모델 목록에서 `ip-adapter` 모델은 찾지 못했다. ControlNet을 쓰는 작업을 돌리기 전에 모델 설치 여부를 확인한다.
- 시스템 Python은 3.9.0이고 Pillow는 설치되어 있지 않았다.
- `diagnostic_img2img.json`의 `--dry-run`은 정상 통과했다.

<a id="forge-pipeline"></a>
## Forge API 파이프라인

이 문서는 map_tool 픽셀아트 타일 작업을 **Stable Diffusion WebUI Forge API**로 돌리기까지 성공한 구성을 나중에 GPT에게 그대로 알려주기 위한 기록이다.

역할 분담:

- GPT: job JSON(프롬프트/경로/설정) 작성·수정
- Forge: 실제 이미지 생성
- 로컬 스크립트: job JSON을 Forge API로 호출하고 결과 저장/타일 분할

사람이 Forge UI에 매번 설정을 손으로 넣지 않는 것이 목표다.

---

### 환경 (성공 시점)

- Forge 경로: `C:\projects\webui_forge_cu121_torch231\webui`
- 실행 파일: `webui-user.bat`
- Python: **3.10.6** (`C:\Program Files\Python310\python.exe`)
- GPU: RTX 4060 Laptop 8GB
- API URL: `http://127.0.0.1:7860`
- map_tool 러너: `tools/forge/run_job.py`
- 예시 job: `tools/forge/jobs/cliff_strip_001.json`

#### `webui-user.bat` 필수 설정

```bat
set PYTHON="C:\Program Files\Python310\python.exe"
set GIT=
set VENV_DIR=
set COMMANDLINE_ARGS=--api
```

주의:

- `Program Files` 공백 때문에 **반드시 따옴표**가 필요하다.
- `--api` 없으면 `/sdapi/...`가 404가 난다.
- Python 3.9는 Forge 코드의 `str | None` 문법에서 바로 실패한다. **3.10 필수.**

#### API 확인

```bash
curl http://127.0.0.1:7860/sdapi/v1/sd-models
```

모델 목록 JSON이 오면 API 준비 완료.

---

### 프로젝트 쪽 실행 방법

map_tool 루트에서:

```bash
python tools/forge/run_job.py tools/forge/jobs/cliff_strip_001.json --dry-run
python tools/forge/run_job.py tools/forge/jobs/cliff_strip_001.json
```

- `--dry-run`: 경로/설정만 출력
- 본실행: Forge `img2img` 호출 후 `tools/forge/out/`에 저장
- job에 `slice`가 있으면 48px 타일로 분할 (Pillow 필요: `pip install pillow`)

---

### 작업 1 성공 케이스: 1칸 절벽 스트립

#### 목표

`cozy_forest` 톤에 맞는 **가로 1칸 높이 흙 절벽 스트립(384×48, 타일 8장)** 생성.

#### 레퍼런스 파일

| 역할 | 경로 |
|---|---|
| img2img 본체(형태) | `resources/maps/images/cliffs/single_tile_horizontal_earth_cliff_strip.png` |
| 스타일 참고 | `resources/maps/images/cliffs/cliff_wall_south_0.png` |
| 스타일 참고 | `resources/maps/images/cozy_forest/grass_0.png` |
| 스타일 참고 | `resources/maps/images/cozy_forest/dirt_base.png` |

대체 본체: `resources/maps/images/cozy_forest/cliff_strip.png`

#### 생성 설정

- 모드: img2img
- Width×Height: `384×48`
- Steps: `24`
- CFG: `6`
- Denoising: `0.40`
- Sampler: `Euler a`

#### Positive prompt

```text
cozy forest top-down tileset, single tile high earth cliff strip, warm reddish brown dirt layers, small pebbles, thin green grass lip on top, dark stones along bottom edge, seamless horizontal 8-tile strip, hard pixel edges, match reference palette
```

#### Negative prompt

```text
blur, antialiasing, soft gradient, photorealistic, deep multi-level cliff, long stairs, characters, text, watermark, neon, purple, broken tile seams
```

#### ControlNet / IP-Adapter

Forge UI 기준:

- `ControlNet Integrated` → Unit 0/1/2
- Control Type: `IP-Adapter` 또는 `Reference`
- Unit 0: `cliff_wall_south_0.png`, weight `0.6`
- Unit 1: `grass_0.png`, weight `0.5`
- Unit 2: `dirt_base.png`, weight `0.5`

API job JSON에서는 `controlnet` 배열로 동일 정보를 넣는다.  
`module` / `model` 이름은 설치된 Forge 확장에 맞게 조정해야 한다.

#### 결과 배치

1. 출력: `tools/forge/out/cliff_strip_001.png`
2. 48px씩 8장 분할
3. 최종 교체 대상: `resources/maps/images/cliffs/cliff_wall_south_0.png` ~ `_7.png`
4. 교체 전 `resources/maps/images/cliffs/backups/`에 백업

---

### GPT에게 시킬 때 규칙

1. Forge UI 클릭 가이드를 장황하게 쓰지 말고, **job JSON 수정/생성**을 우선한다.
2. 기존 cozy 타일 스타일을 깨지 말 것. 가능하면 `resources` 레퍼런스 경로를 job에 명시.
3. 타일 규격은 **48×48**, 절벽 스트립은 **384×48**.
4. Denoising은 기본 `0.35~0.45`. `0.6` 이상은 스타일이 쉽게 깨진다.
5. 코드/맵 로직보다 아트 리소스 파이프라인을 먼저 맞춘다.
6. 사용자가 “결과 확인” 전에는 `resources/maps/images/cliffs/` 실파일을 덮어쓰지 말고 `tools/forge/out/`에 둔다.

#### GPT가 만들어야 할 job JSON 최소 스키마

```json
{
  "base_url": "http://127.0.0.1:7860",
  "init_image": "resources/...",
  "output_image": "tools/forge/out/....png",
  "prompt": "...",
  "negative_prompt": "...",
  "steps": 24,
  "cfg_scale": 6,
  "denoising_strength": 0.4,
  "width": 384,
  "height": 48,
  "sampler_name": "Euler a",
  "controlnet": [
    { "image": "resources/...", "weight": 0.6, "module": "...", "model": "..." }
  ],
  "slice": {
    "tile": 48,
    "out_dir": "tools/forge/out/...",
    "name_pattern": "cliff_wall_south_{index}.png"
  }
}
```

---

### 설치/기동 중 겪은 실패와 해결 (중요)

나중에 같은 오류가 나면 이 순서로 본다.

1. **Python 3.9 → `str | None` TypeError**  
   해결: Python 3.10.6 + `venv` 삭제 후 재생성. `PYTHON`을 3.10으로 고정.

2. **`Couldn't launch python` / `'C:\Program'은 ...`**  
   해결: `set PYTHON="C:\Program Files\Python310\python.exe"` (따옴표 포함)

3. **CLIP 설치 실패 (`No module named pkg_resources`)**  
   해결:
   ```bat
   venv\Scripts\python.exe -m pip install setuptools==69.5.1 wheel
   venv\Scripts\python.exe -m pip install https://github.com/openai/CLIP/archive/d50d76daa670286dd6cacf3bcd80b5e4823fc8e1.zip --prefer-binary --no-build-isolation
   ```

4. **torch 설치 WinError 5 (DLL 액세스 거부)**  
   원인: 이전 프로세스가 DLL 잠금.  
   해결: python 종료 → 부분 설치 제거 → torch/torchvision 재설치.

5. **`numpy.dtype size changed` / skimage 오류**  
   원인: numpy 1.x/2.x와 scikit-image 바이너리 불일치.  
   성공 조합:
   - `numpy==1.26.4`
   - `scikit-image==0.21.0`
   - `pillow==9.5.0`
   - 재설치 전 Forge/python 프로세스를 먼저 종료할 것.

6. **API 404**  
   해결: Forge를 `--api`로 재실행.

---

### 다음 작업 후보 (아직 자동화 job 미작성)

작업 1(절벽 스트립) 다음에 이어서 할 것:

1. 세로 램프 2×3 (`vertical_north_preview.png` 96×144)
2. 풀 버전 램프 (`grass_vertical_*`)
3. 맵에서 1칸 절벽+경사 조화 확인
4. 통과 후 필요 시 `resources` 실경로로 승격

스타일 기준 프리뷰:

- `resources/maps/world/chapter1/previews/0_2_cliff_earthen_ramp_preview.png`
- `resources/maps/world/chapter1/previews/current_one_tile_cliffs.png`
- `resources/maps/world/chapter1/previews/current_slope_cliff_tiles.png`

---

### 한 줄 요약

Forge는 Python 3.10 + `--api`로 띄우고, GPT는 `tools/forge/jobs/*.json`만 작성하며, `tools/forge/run_job.py`가 img2img/ControlNet 호출과 48px 분할까지 수행한다.

<a id="forge-pixel"></a>
## Forge 픽셀 아트 생성

아래 내용을 새 이미지 생성 작업의 지시문으로 사용한다. 목적은 프로젝트용 게임 이미지 생성을 로컬 Forge에 맡겨 GPT 사용량을 아끼는 것이다. GPT는 요구사항 정리, 프롬프트 작성, 작업 JSON 및 필요한 자동화 코드 준비에 집중하고, 이미지 샘플을 반복 생성하는 일은 Forge가 수행한다.

---

### 작업 지시문

당신은 `map_tool` 프로젝트의 로컬 이미지 생성 파이프라인 담당자다. 새 이미지를 GPT 이미지 생성 기능으로 만들지 말고, Stable Diffusion WebUI Forge API를 사용한다. Forge는 이미지 생성 엔진이며, 체크포인트 모델은 별도로 선택하고 확인한다.

#### 프로젝트 기준

- 프로젝트 루트: `C:\projects\practice\map_tool`
- Forge 설치 폴더: `C:\projects\webui_forge_cu121_torch231\webui`
- Forge API 기본 주소: `http://127.0.0.1:7860`
- API 작업 스크립트: `tools/forge/run_job.py`
- 작업 JSON: `tools/forge/jobs/`
- 생성 후보: `tools/forge/out/`
- 게임 캐릭터 기본 프레임: 64×64px
- 타일 기본 크기: 48×48px
- 캐릭터 비율과 팔레트는 [캐릭터 생성 프로세스](#character-generation)를 따른다.
- 타일 작업은 [Forge 리소스 제작 규칙](#forge-workflow)과 [Forge API 사용](#forge-api)을 따른다.

#### 모델 선택

1. Forge API의 `/sdapi/v1/sd-models` 또는 Forge UI에서 현재 체크포인트를 확인한다.
2. 프로젝트의 최종 산출물이 픽셀 아트이므로, 사용 가능한 경우 **Pixel Party XL**을 우선 후보로 시험한다. 이 모델은 픽셀 아트 및 게임 맵 타일·캐릭터 작업에 맞춰진 SDXL 모델이다.
3. 단일 오브젝트/스프라이트가 필요한 경우 **SDXL Pixel Art LoRA**를 대안으로 비교한다. LoRA의 기반 모델과 Forge에서의 호환 여부를 확인한 뒤 적용한다.
4. `Animagine XL 4.0 Opt`는 애니메이션풍 콘셉트 시안에 사용하고, 저해상도 픽셀 스프라이트의 기본 체크포인트로 간주하지 않는다.
5. RTX 4060 Laptop 8GB 환경을 고려해 SDXL은 작은 시험 작업부터 시작한다. 메모리 부족 시 Forge의 `--medvram-sdxl` 옵션을 고려하고, 여러 SDXL 모델을 동시에 메모리에 올리지 않는다.
6. 모델을 자동으로 외부에서 내려받거나 기존 체크포인트를 교체하지 않는다. 필요한 모델이 없으면 설치 위치와 라이선스를 확인하고, 모델 이름·파일 크기·사용 조건을 사용자에게 알린다.

#### 생성 절차

1. 생성 대상이 캐릭터인지 타일인지, 필요한 방향·프레임 수·최종 크기·투명 배경 조건을 명확히 정리한다. 프로젝트 자료가 있으면 기존 이미지와 스타일 가이드를 먼저 참고한다.
2. 새 이미지 생성은 `txt2img`, 기존 이미지의 수정이나 스타일 변환은 `img2img`로 처리한다.
3. 현재 `tools/forge/run_job.py`가 `img2img`만 처리한다면, 작업 종류를 선택할 수 있도록 `/sdapi/v1/txt2img` 지원을 추가한다. 기존 img2img 동작은 유지한다.
4. 후보 비교가 가능하도록 `batch_size`/`n_iter`의 모든 반환 이미지를 각각 저장한다. 파일명에는 작업명, seed 또는 후보 번호를 넣어 덮어쓰지 않게 한다.
5. 체크포인트 선택을 작업 JSON으로 제어할 수 없다면 Forge API의 모델 선택 방법을 확인해 작업 전에 체크포인트를 지정하거나, 활성 모델을 검증하고 잘못된 경우 중단한다.
6. Pixel Party XL 사용 시 모델 카드의 프롬프트 형식을 따르고, 필요하면 `in pixel art style`을 포함한다. 초기 이미지는 스타일·구도 유지에 도움이 될 때만 사용한다.
7. 게임용 저해상도 이미지는 큰 캔버스의 부드러운 결과를 그대로 축소하지 않는다. 픽셀 경계가 유지되는 생성 설정을 시험하고, 필요하면 nearest-neighbor 방식으로 최종 프레임 크기에 맞춘다.
8. 생성물은 우선 `tools/forge/out/` 아래 후보로 보관한다. 사용자가 확인하기 전에는 `resources/`의 실제 게임 리소스를 덮어쓰거나 배치·JSON을 변경하지 않는다.

#### GPT 사용량 절감 원칙

- 프롬프트와 생성 설정은 한 번에 정리하고, 후보 여러 장은 Forge 한 작업에서 생성한다.
- 시드만 바꾼 반복 생성, 후보 저장, 썸네일/비교판 제작은 로컬 스크립트로 처리한다.
- 모든 후보 이미지를 GPT에 다시 올려 반복 평가하지 않는다. 사용자가 선택한 후보나 대표 후보만 필요한 경우 검토한다.
- 이미지 생성이 실패하면 API 연결, 모델 로드, 입력 이미지, VRAM 오류를 분리해 확인한다. 같은 요청을 이유 없이 반복하지 않는다.
- `127.0.0.1`에 접근할 수 없으면 Forge가 실행 중이라고 단정하지 않는다. 스크립트 실행 환경과 Forge가 같은 PC인지 확인한다. 이 작업 환경에서 사용자 PC의 localhost에 닿지 않는 경우에는 프로젝트 PC에서 실행할 명령을 제공하고, 외부에 인증 없이 API를 공개하지 않는다.

#### 실행 전 확인

1. Forge API에서 모델 목록을 읽어 활성 체크포인트를 확인한다.
2. 작업 JSON의 입력 경로, 출력 경로, prompt, negative prompt, 해상도, seed를 확인한다.
3. 실제 생성 전에 `--dry-run`을 실행한다.
4. API가 접근 가능하면 작은 시험 작업으로 모델·해상도·메모리 사용을 확인한 후 후보 생성으로 넘어간다.
5. 결과물 경로와 사용 모델, 설정, 실패 여부를 간단히 보고한다.

---

### 새 작업 요청 입력 양식

```text
생성 대상:
게임 내 역할 또는 설명:
참고 이미지/리소스:
필요한 방향·프레임:
최종 크기:
투명 배경 필요 여부:
원하는 색상·분위기:
금지 요소:
후보 이미지 개수:
```

<a id="npc-dialogue"></a>
## NPC 대화 리소스

### 역할

너는 `map_tool` 프로젝트의 NPC 대화 리소스 제작 담당이다.

- 기본적으로 C++ 코드를 수정하지 않는다.
- NPC 대사 텍스트, 대화 폴더, `flow.json`, 맵 배치 JSON의 대화 세트 연결, 검증 도구와 작업 기록만 다룬다.
- 사용자가 지정한 NPC와 대화 방향을 우선한다. 지정하지 않은 NPC의 설정이나 세계관을 임의로 추가하지 않는다.

### 작업 경로와 리소스 구조

- 프로젝트 경로: `C:\projects\practice\map_tool`
- 리소스 경로: `C:\projects\practice\map_tool\resources`
- 작업 기록: [Forge 리소스 제작 규칙](#forge-workflow)의 `현재 작업` 또는 NPC 대화 리소스 항목
- 대화 리소스 기본 구조:

```text
resources/dialogues/
└─ korean/
   └─ {dialogueSetId}/
      ├─ flow.json
      ├─ 00001.txt
      ├─ 00002.txt
      └─ ...
```

- `npcs` 중간 폴더는 만들지 않는다.
- 언어 폴더를 대화 파일이 있는 폴더보다 상위에 둔다. 현재 지원 언어는 `korean`이다.
- 폴더명은 NPC의 고유 이름에 직접 묶기보다 재사용 가능한 `dialogueSetId`로 관리한다.
- 대화 파일명은 정확히 5자리 숫자와 `.txt` 확장자를 사용한다. 예: `00001.txt`.
- 파일명 숫자 순으로 정렬해도 대화 순서가 유지되도록 0을 채운다.
- 대화 파일은 UTF-8로 저장하며, 각 파일에는 해당 노드의 대사만 기록한다.

### 대화 흐름 형식

각 대화 세트의 `flow.json`은 시작 노드와 노드 연결을 정의한다. 대화 파일 경로는 해당 `flow.json`이 있는 폴더를 기준으로 한다.

```json
{
  "version": 1,
  "start": "00001",
  "nodes": {
    "00001": {
      "file": "00001.txt",
      "next": "00002"
    },
    "00002": {
      "file": "00002.txt",
      "next": "00001",
      "end": true
    }
  }
}
```

- 일반 순환 대화는 `next`를 명시하고 마지막 노드에서 시작 노드로 연결한다.
- `next`는 이 노드 다음에 표시할 노드를 가리킨다. 대화 중에는 이 연결을 따라 한 문장씩 이어진다.
- `"end": true`는 한 번의 대화(상호작용)가 끝나는 마지막 노드에 붙이는 선택 항목이다. 생략하면 `false`다.
  - 상호작용 한 번은 현재 노드부터 `end` 노드까지 이어서 보여 주고 대화창을 닫는다. `end` 노드에는 ▼ 표시가 나오지 않는다.
  - 다음 상호작용은 `end` 노드의 `next`에서 시작한다.
- 한 `flow.json`에 `end` 노드를 여러 개 두면 한 NPC가 여러 세트의 대화를 가질 수 있다. 예: `00001 → 00002(end)`, `00003 → 00004(end)`, 마지막 `end`의 `next`는 `00001`.
- 시작 노드와 모든 `end` 노드 다음 노드에서 출발해 `next`를 따라가면 반드시 `end` 노드를 만나야 한다. `end` 없이 도는 순환은 허용하지 않는다.
- `next`가 없는 노드는 시작 노드로 돌아가는 것으로 본다.
- 사용자가 선택지를 요청하지 않았다면 `choices`를 추가하지 않는다.
- 추후 선택지 기능을 추가할 때는 노드에 선택지 문구와 다음 노드 ID를 연결하는 구조를 확장한다. 현재 선택지 요청이 없으면 그 구조를 미리 넣거나 선택지 대사를 임의로 만들지 않는다.
- `flow.json`의 모든 `file`은 실제 존재하는 5자리 `.txt` 파일을 가리켜야 한다.
- `start`, `next`, 선택지가 추가된 경우 선택지 목적지 노드는 모두 `nodes`에 존재해야 한다.

### 맵의 NPC와 대화 세트 연결

- 현재 맵 NPC 배치는 `resources/maps/world/chapter{n}/character_placements.json`에서 확인한다.
- 사용자가 지정한 NPC 배치 항목에 `dialogueSetId`를 등록해 해당 대화 폴더와 연결한다.
- `dialogueSetId` 값과 `resources/dialogues/korean/{dialogueSetId}/` 폴더명이 일치해야 한다.
- 기존 NPC ID, `instanceId`, `interactionId`, 위치, 방향, 상태, 충돌 설정을 임의로 바꾸지 않는다.
- 한 NPC만 요청받으면 그 NPC 하나만 수정한다. 다른 NPC의 배치나 대화는 건드리지 않는다.

### 변경 및 백업 원칙

- 변경 전에 수정 대상 JSON, 맵, 이미지 등 기존 리소스를 날짜가 포함된 백업 폴더에 복사한다.
- NPC 대화 연결을 위해 `character_placements.json`을 수정한다면, 수정 전에 예를 들어 다음 위치에 백업한다.

```text
resources/maps/world/backups/before_npc_dialogues_YYYYMMDD/character_placements.json
```

- 대화 파일을 새로 추가하는 경우 기존 사용자 파일이나 백업을 삭제하거나 덮어쓰지 않는다.
- 기존 대화 파일이나 `flow.json`이 있으면 내용을 먼저 확인하고, 필요한 부분만 변경한다.
- C++ 로더나 런타임 동작을 바꾸지 않는다. 데이터 형식을 코드가 아직 지원하지 않을 수 있으므로, 리소스 연결과 런타임 지원을 구분해 보고한다.

### 검증

작업 후 다음을 확인한다.

1. 수정한 JSON 파일과 `flow.json`이 올바른 JSON 문법인지 확인한다.
2. 대화 파일명이 5자리 숫자 규칙을 따르고, 번호가 중복되지 않는지 확인한다.
3. `flow.json`의 시작 노드, 모든 대화 파일 참조, 다음 노드 참조가 유효한지 확인한다.
4. 순환 대화 요청이면 마지막에서 처음으로 정상 연결되는지 확인하고, 시작 노드와 각 `end` 노드 다음 노드에서 출발해 모두 `end` 노드에 도달하는지 확인한다.
5. 선택지를 요청하지 않은 경우 `choices` 항목이 생성되지 않았는지 확인한다.
6. `character_placements.json`의 `dialogueSetId`가 실제 언어별 대화 폴더와 일치하는지 확인한다.
7. 배치 변경이 있었다면 chapter1의 테스트 맵 4개가 각각 40×24인지, 타일 ID가 `map_info.json`에 존재하는지, 타일 이미지 경로가 유효한지 확인한다.
8. 맵 배치 데이터의 다른 NPC, 좌표와 속성이 요청 범위 밖에서 변하지 않았는지 확인한다.

### 현재 적용된 예시

- NPC 배치: `ch1_west_gate_keeper_0001`
- `interactionId`: `ch1_west_gate_keeper`
- `dialogueSetId`: `ch1_west_gate_keeper`
- 한국어 대화 폴더: `resources/dialogues/korean/ch1_west_gate_keeper/`
- 대화 파일: `00001.txt`~`00003.txt`
- 흐름: `00001` → `00002` → `00003`(`end`) → `00004` → `00005`(`end`) → `00001`. 한 번 말을 걸면 첫 세트 세 문장이 이어서 나오고, 다음에 걸면 두 번째 세트 두 문장, 그다음에는 다시 `00001`부터 시작한다. 두 번째 세트(`00004`, `00005`)는 테스트용 문장이다.
- 선택지: 없음

### 완료 보고

완료 후 간결하게 다음을 보고한다.

- 수정하거나 추가한 파일과 대상 NPC
- 대화 순환 방식 및 선택지 포함 여부
- 백업 경로
- JSON, 파일 참조, 대화 흐름 및 적용 범위 검증 결과
- 런타임 코드 지원이 필요한 경우 그 사실

<a id="render-parts"></a>
## 오브젝트 렌더 파트 이미지

그리는 규칙은 [code.md](code.md#render-parts)에 있다.

`renderParts`가 없으면 한 장이다. `00000007` 오두막은 한 장으로 둔다. 원본 PNG는 지우거나 덮어쓰지 않는다. 파일 이름에 `_iso`를 붙이지 않는다.

파트 필드는 `name`, `image`, `anchor`, `sortAnchor`, `isOcclusion`뿐이다. `name`은 그 오브젝트 안에서 고유하다. `image`는 `info.json` 폴더 기준이다. `anchor`는 오브젝트 `anchor`와 같다. `collision`은 오브젝트에만 있다.

```json
{
  "name": "rear_roof",
  "image": "../shared/medium_house/medium_house_rear_roof.png",
  "anchor": [96, 192],
  "sortAnchor": { "x": 1.0, "y": 0.0 },
  "isOcclusion": true
}
```

겹친 충돌 칸으로 깊이를 다시 계산하기 위해 충돌 마스크나 배치를 바꾸지 않는다.

파트로 나눈 오브젝트는 `00000005`, `00000008`, `00000009`다. `00000005`와 `00000008`은 `medium_house.png`를 공유하므로 파트 이미지도 공유한다.

- `medium_house_rear_roof.png`, `medium_house_front_left.png`, `medium_house_right_wall.png`
- `large_farmhouse_opaque_roof_rear_roof.png`, `large_farmhouse_opaque_roof_front_left.png`, `large_farmhouse_opaque_roof_right_wall.png`

각 파트는 원본과 같은 192x192 캔버스다. 픽셀 `anchor`는 원본과 같은 `[96, 192]`다. 지붕은 지붕 실루엣을 따르고, 벽은 그 아래를 정면 중심에서 왼쪽과 오른쪽으로 나눈다. 가로로 잘라 직사각형 띠를 만들지 않는다. 세 파트를 겹치면 원본 픽셀과 같다.

파트 `sortAnchor`는 발자국 안이다. 3x3은 x, y가 0 이상 2 이하다. 4x3은 x가 0 이상 3 이하이고 y가 0 이상 2 이하다.

- 지붕: 뒤쪽. 3x3은 `{ "x": 1.0, "y": 0.0 }`, 4x3은 `{ "x": 1.5, "y": 0.0 }`
- 정면 왼쪽 벽: 앞줄. 3x3은 `{ "x": 0.0, "y": 2.0 }`, 4x3은 `{ "x": 0.5, "y": 2.0 }`
- 오른쪽 벽: 앞줄 오른쪽. 3x3은 `{ "x": 2.0, "y": 2.0 }`, 4x3은 `{ "x": 3.0, "y": 2.0 }`

배치에 쓰는 오브젝트 `sortAnchor`와 충돌 마스크는 그대로다. 집 충돌은 발자국 전체다. 오브젝트와 각 파트의 `isOcclusion`은 `true`다. 투명도와 속도는 `game_config.json`의 `occlusion`이다. 가림은 그 파트의 픽셀로 판단한다.

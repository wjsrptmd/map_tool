# 캐릭터 생성 프로세스

## 제작 순서

1. 캐릭터의 역할과 외형을 정하고, 기존 주인공·서문지기와 나란히 볼 때의 크기와 픽셀 밀도를 기준으로 삼는다.
2. 로컬 Pixel Party XL Diffusers(7861)에서 정면 후보를 여러 시드로 생성한다. 서버 시작, 설정 파일, dry-run, 실행 명령은 [Forge 캐릭터 생성 절차](forge_character_generation_process.md)를 따른다.
3. 후보를 비교해 사용자에게 정면 시안 한 장을 선택받는다. 선택한 시안으로 정면을 보정하고 후면과 오른쪽 측면을 제작한다. 좌우 비대칭 요소가 없다면 오른쪽을 뒤집어 왼쪽을 만든다.
4. 방향별 idle은 64×64 RGBA, walk는 서로 다른 64×64 프레임 4개를 가로로 배치한 256×64 RGBA(8fps)로 정리한다. 보행 동작은 로컬 편집을 우선하고 필요할 때 내장 이미지 편집을 사용한다.
5. 투명 여백을 제외한 실제 높이 약 60px, 발 기준선, 방향별 축척과 팔레트, 보행 프레임 차이, JSON 경로를 확인한다.
6. 최종 승인 후 등록하거나 교체한다. 승인 및 정리는 [리소스 작업 규칙](forge_asset_workflow.md)을 따른다.

## 공통 스타일

### 기본 비율

- 기본 캐릭터 프레임: 64 x 64px
- 전체 키: 약 2.2등신
- 머리 높이: 전신 높이의 약 43~46%
- 몸통, 팔, 다리는 짧고 압축된 오버월드형 체형
- 발은 프레임 아래쪽에 맞추고 머리카락 위에는 최소 여백을 남김

### 시각 스타일

- 고전 일본식 JRPG 오버월드 캐릭터처럼 작은 화면에서도 강한 실루엣을 사용
- 선명한 픽셀 덩어리, 제한된 색상, 단단한 외곽선
- 이미지 스무딩과 흐린 안티앨리어싱을 사용하지 않음
- 대기와 보행, 모든 방향에서 머리 크기와 몸 비율을 동일하게 유지
- 특정 게임의 캐릭터, 의상, 얼굴이나 스프라이트는 복제하지 않음

### 애니메이션

- 방향: `down`, `up`, `left`, `right`
- 보행: 방향별 가로 4프레임, 8fps, 반복 재생
- 좌우 방향은 가능하면 동일한 원본의 반전을 사용해 크기와 동작을 일치시킴
- 보행 중 팔과 다리는 서로 반대로 움직이고, 통과 자세에서 몸이 가볍게 상하 이동

### 안전 기준

- 모든 캐릭터는 완전히 착의
- 성적 요소, 노출, 페티시 의상과 선정적인 자세를 사용하지 않음
- 어린 인상과 성적 표현을 결합하지 않음

### 승인 기준 이미지

- 64 x 64 샘플: `resources/characters/samples/protagonist_mgqp_ratio_sample.png`
- 고해상도 원본: `resources/characters/samples/protagonist_mgqp_ratio_sample_source.png`

## Chapter 1 주민 프롬프트

Chapter 1 대사 리소스에 등록되어 있으나 아직 이미지 후보가 없는 마을 주민 3명의 픽셀 아트 생성용 프롬프트입니다. 외형 세부 설정은 대사의 역할과 프로젝트 캐릭터 스타일 가이드에 맞춘 시안입니다.

### 공통 아트 방향

- 게임 내 캐릭터 리소스와 같은 부드러운 픽셀 아트, 제한된 색상, 선명한 픽셀 경계
- 한 캐릭터만 정면(아래 방향)으로 서 있는 64×64 프레임
- 캐릭터는 프레임 중앙에 전신이 들어오고, 짧은 팔다리와 큰 머리 비율을 유지
- 숲 마을 주민다운 실용적인 옷과 차분한 자연색 팔레트
- 배경, 바닥 그림자, 소품, 글자, UI 없이 캐릭터만 표현
- 기존 캐릭터 스타일 참고: `resources/characters/00000002/previews/idle_down.png`

### 1. 마을 여성 주민 01

리소스 ID: `ch1_villager_woman_01`

### Positive prompt

```text
single full-body female villager character sprite for a cozy forest RPG, front view facing down, friendly but worried expression, adult village woman with chestnut brown hair tied in a simple low bun, modest sage green dress with a cream apron, practical brown shoes, a small folded cloth pouch at her waist, warm natural muted colors, compact chibi proportions with a large head and short limbs, soft detailed pixel art matching a classic Japanese JRPG game sprite, clean hard pixel edges, limited palette, centered on a 64x64 frame, character only, transparent background
```

### Negative prompt

```text
multiple characters, side view, back view, portrait crop, cut off feet, realistic human, 3D, anime illustration, smooth gradients, antialiasing, blurry pixels, ornate dress, armor, weapon, large props, flowers, text, logo, watermark, scenery, floor, cast shadow, frame border
```

### 2. 마을 여성 주민 02

리소스 ID: `ch1_villager_woman_02`

### Positive prompt

```text
single full-body female villager character sprite for a cozy forest RPG, front view facing down, thoughtful and quietly cautious expression, adult village woman with dark auburn shoulder-length hair partly covered by a simple muted blue-gray headscarf, dusty rose blouse, dark olive skirt and a small beige shawl, practical brown shoes, understated clothing of a rural forest village, warm natural muted colors, compact chibi proportions with a large head and short limbs, soft detailed pixel art matching a classic Japanese JRPG game sprite, clean hard pixel edges, limited palette, centered on a 64x64 frame, character only, transparent background
```

### Negative prompt

```text
multiple characters, side view, back view, portrait crop, cut off feet, realistic human, 3D, anime illustration, smooth gradients, antialiasing, blurry pixels, noble clothing, armor, weapon, large props, flowers, text, logo, watermark, scenery, floor, cast shadow, frame border
```

### 3. 마을 남성 주민 01

리소스 ID: `ch1_villager_man_01`

### Positive prompt

```text
single full-body male villager character sprite for a cozy forest RPG, front view facing down, alert and uneasy expression as if he heard something on the forest path, adult village man with short dark brown hair, simple muted blue-gray work shirt, weathered brown vest, olive trousers, leather belt and sturdy brown boots, practical rural clothing with no weapons, warm natural muted colors, compact chibi proportions with a large head and short limbs, soft detailed pixel art matching a classic Japanese JRPG game sprite, clean hard pixel edges, limited palette, centered on a 64x64 frame, character only, transparent background
```

### Negative prompt

```text
multiple characters, side view, back view, portrait crop, cut off feet, realistic human, 3D, anime illustration, smooth gradients, antialiasing, blurry pixels, guard uniform, armor, weapon, heroic pose, large props, flowers, text, logo, watermark, scenery, floor, cast shadow, frame border
```

### Forge 실행 메모

`tools/forge/run_job.py`는 img2img 요청을 사용하므로 각 작업 JSON에 `init_image`, prompt, negative prompt, 출력 경로와 크기를 지정해야 합니다. 프로젝트 캐릭터 스타일을 맞출 때는 기존 하향 idle 스프라이트를 입력 이미지로 참고하고, Forge가 반환하는 배경을 실제 투명 PNG로 쓸 수 있는지 결과를 확인합니다.

권장 결과 크기는 캐릭터 한 명당 `64x64`입니다. 우선 후보 이미지를 `tools/forge/out/characters/`에 저장하고, 사용자 확인 전에는 `resources/characters/`의 기존 리소스를 덮어쓰지 않습니다.


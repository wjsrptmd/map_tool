# Forge 캐릭터 생성 프롬프트: Chapter 1 마을 주민

Chapter 1 대사 리소스에 등록되어 있으나 아직 이미지 후보가 없는 마을 주민 3명의 픽셀 아트 생성용 프롬프트입니다. 외형 세부 설정은 대사의 역할과 프로젝트 캐릭터 스타일 가이드에 맞춘 시안입니다.

## 공통 아트 방향

- 게임 내 캐릭터 리소스와 같은 부드러운 픽셀 아트, 제한된 색상, 선명한 픽셀 경계
- 한 캐릭터만 정면(아래 방향)으로 서 있는 64×64 프레임
- 캐릭터는 프레임 중앙에 전신이 들어오고, 짧은 팔다리와 큰 머리 비율을 유지
- 숲 마을 주민다운 실용적인 옷과 차분한 자연색 팔레트
- 배경, 바닥 그림자, 소품, 글자, UI 없이 캐릭터만 표현
- 기존 캐릭터 스타일 참고: `resources/characters/00000002/previews/idle_down.png`

## 1. 마을 여성 주민 01

리소스 ID: `ch1_villager_woman_01`

### Positive prompt

```text
single full-body female villager character sprite for a cozy forest RPG, front view facing down, friendly but worried expression, adult village woman with chestnut brown hair tied in a simple low bun, modest sage green dress with a cream apron, practical brown shoes, a small folded cloth pouch at her waist, warm natural muted colors, compact chibi proportions with a large head and short limbs, soft detailed pixel art matching a classic Japanese JRPG game sprite, clean hard pixel edges, limited palette, centered on a 64x64 frame, character only, transparent background
```

### Negative prompt

```text
multiple characters, side view, back view, portrait crop, cut off feet, realistic human, 3D, anime illustration, smooth gradients, antialiasing, blurry pixels, ornate dress, armor, weapon, large props, flowers, text, logo, watermark, scenery, floor, cast shadow, frame border
```

## 2. 마을 여성 주민 02

리소스 ID: `ch1_villager_woman_02`

### Positive prompt

```text
single full-body female villager character sprite for a cozy forest RPG, front view facing down, thoughtful and quietly cautious expression, adult village woman with dark auburn shoulder-length hair partly covered by a simple muted blue-gray headscarf, dusty rose blouse, dark olive skirt and a small beige shawl, practical brown shoes, understated clothing of a rural forest village, warm natural muted colors, compact chibi proportions with a large head and short limbs, soft detailed pixel art matching a classic Japanese JRPG game sprite, clean hard pixel edges, limited palette, centered on a 64x64 frame, character only, transparent background
```

### Negative prompt

```text
multiple characters, side view, back view, portrait crop, cut off feet, realistic human, 3D, anime illustration, smooth gradients, antialiasing, blurry pixels, noble clothing, armor, weapon, large props, flowers, text, logo, watermark, scenery, floor, cast shadow, frame border
```

## 3. 마을 남성 주민 01

리소스 ID: `ch1_villager_man_01`

### Positive prompt

```text
single full-body male villager character sprite for a cozy forest RPG, front view facing down, alert and uneasy expression as if he heard something on the forest path, adult village man with short dark brown hair, simple muted blue-gray work shirt, weathered brown vest, olive trousers, leather belt and sturdy brown boots, practical rural clothing with no weapons, warm natural muted colors, compact chibi proportions with a large head and short limbs, soft detailed pixel art matching a classic Japanese JRPG game sprite, clean hard pixel edges, limited palette, centered on a 64x64 frame, character only, transparent background
```

### Negative prompt

```text
multiple characters, side view, back view, portrait crop, cut off feet, realistic human, 3D, anime illustration, smooth gradients, antialiasing, blurry pixels, guard uniform, armor, weapon, heroic pose, large props, flowers, text, logo, watermark, scenery, floor, cast shadow, frame border
```

## Forge 실행 메모

`tools/forge/run_job.py`는 img2img 요청을 사용하므로 각 작업 JSON에 `init_image`, prompt, negative prompt, 출력 경로와 크기를 지정해야 합니다. 프로젝트 캐릭터 스타일을 맞출 때는 기존 하향 idle 스프라이트를 입력 이미지로 참고하고, Forge가 반환하는 배경을 실제 투명 PNG로 쓸 수 있는지 결과를 확인합니다.

권장 결과 크기는 캐릭터 한 명당 `64x64`입니다. 우선 후보 이미지를 `tools/forge/out/characters/`에 저장하고, 사용자 확인 전에는 `resources/characters/`의 기존 리소스를 덮어쓰지 않습니다.

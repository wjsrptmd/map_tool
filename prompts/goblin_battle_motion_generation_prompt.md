# 고블린 전투 공격·피격 모션 생성 프롬프트

## 목적

기존 고블린 캐릭터의 외형을 유지하면서 전투용 `battle_attack`, `battle_hurt` 애니메이션을 제작하고 프로젝트 캐릭터 리소스에 등록한다.

이 문서는 고블린 1번(`00000005`) 제작 결과를 기준으로 작성한 재사용 가능한 이미지 생성·후처리 지시서다.

## 최종 리소스 계약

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

## 참조 이미지 선택

이미지 생성 시 최대한 다음 순서로 참조한다.

1. 해당 캐릭터의 `battle_idle` 네 방향
2. 승인된 전투 공격 이미지가 있다면 무기·전투 자세 보조 참조로 한 장
3. 참조 입력 수가 제한되면 필드 `idle`보다 `battle_idle`을 우선한다.

참조 이미지는 캐릭터의 정체성, 의상, 무기, 팔레트, 체형과 방향을 고정하는 용도다. 참조 시트의 애니메이션 상태를 직접 변경하거나 공유 객체로 사용하지 않는다.

## 공통 생성 형식

한 번에 다음 구조의 마스터 시트를 생성한다.

```text
4열 × 4행 정사각형 마스터

열: 프레임 1, 2, 3, 4
행: down, up, left, right
```

각 셀에는 캐릭터 한 명만 있어야 한다. 셀 구분선, 여백용 프레임, 설명 문자, 숫자를 넣지 않는다.

생성 모델이 정확한 64×64를 만들도록 요구하기보다 고해상도 4×4 마스터를 만든 뒤 로컬에서 결정론적으로 분리·축소한다.

## 고블린 공격 모션 생성 프롬프트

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

### 공격 프레임 의미

```text
1. 준비
2. 백스윙 또는 머리 위로 들어 올림
3. 타격 순간
4. 대기 자세로 돌아가는 중간 회복
```

공격 판정과 타격 이펙트는 캐릭터 시트에 넣지 않는다. 실제 타격 시점은 전투 이벤트/연출 계층이 3번 프레임에 맞춰 처리한다.

## 고블린 피격 모션 생성 프롬프트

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

### 피격 프레임 의미

```text
1. 즉시 움찔
2. 충격으로 뒤로 밀림
3. 최대 경직·균형 상실
4. 자세를 되찾기 시작하는 회복
```

피격 시트에 공격자나 타격 효과를 합성하지 않는다. 점멸, 흔들림, 대미지 숫자와 파티클은 전투 Renderer/Presentation에서 별도로 처리한다.

## 효과·잔여 픽셀 정리 프롬프트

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

## 로컬 변환 규칙

1. 정사각형 마스터를 동일 크기의 4행 × 4열 셀로 나눈다.
2. 각 셀을 최근접 보간으로 `64×64`로 축소한다.
3. 같은 행의 네 셀을 왼쪽부터 연결해 `256×64`로 만든다.
4. 행 순서대로 `down.png`, `up.png`, `left.png`, `right.png`에 저장한다.
5. 스무딩, 선형 보간, 흐린 안티앨리어싱을 사용하지 않는다.
6. 최종 프레임의 발 기준선은 가능한 한 `y=59~60`에 맞춘다.
7. 무기와 귀가 셀 경계에서 잘리지 않았는지 확인한다.

## JSON 등록 예시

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

## 검증 체크리스트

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

## 고블린 1번 적용 결과

```text
resources/characters/00000005/sprites/battle_attack/*.png
resources/characters/00000005/sprites/battle_hurt/*.png
resources/characters/00000005/character.json
```

- `battle_attack`: 4방향 × 4프레임, 8fps, 비반복
- `battle_hurt`: 4방향 × 4프레임, 10fps, 비반복
- 기존 `battle_idle`: 4방향 × 4프레임, 4fps, 반복 설정 유지
